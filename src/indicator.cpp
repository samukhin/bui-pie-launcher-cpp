#include "indicator.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <utility>

#include "pie_ui.hpp"
#include "text_util.hpp"
#include "wayland_compat.hpp"

namespace bui_pie {

std::string indicator_format_output(const std::string& raw)
{
  std::string normalized;
  normalized.reserve(raw.size());
  bool started = false;
  bool pending_space = false;
  for (unsigned char c : raw) {
    if (c == '\n' || c == '\r' || c == '\t' || c == ' ') {
      if (started) {
        pending_space = true;
      }
      continue;
    }
    if (c < 0x20 || c == 0x7f) {
      continue;
    }
    if (pending_space) {
      normalized.push_back(' ');
      pending_space = false;
    }
    normalized.push_back(static_cast<char>(c));
    started = true;
  }
  return pie_display_text(normalized, kMaxDisplayCodepoints);
}

namespace {

pid_t spawn_shell_capture(const std::string& command, int* read_fd)
{
  if (!read_fd) {
    return -1;
  }
  *read_fd = -1;
  int fds[2] = {-1, -1};
  if (::pipe(fds) != 0) {
    return -1;
  }
  std::fflush(nullptr);
  const pid_t pid = ::fork();
  if (pid < 0) {
    ::close(fds[0]);
    ::close(fds[1]);
    return -1;
  }
  if (pid == 0) {
    ::setsid();
    ::close(fds[0]);
    const int devnull_r = ::open("/dev/null", O_RDONLY);
    if (devnull_r >= 0) {
      ::dup2(devnull_r, STDIN_FILENO);
      if (devnull_r > STDERR_FILENO) {
        ::close(devnull_r);
      }
    }
    const int devnull_w = ::open("/dev/null", O_WRONLY);
    if (devnull_w >= 0) {
      ::dup2(devnull_w, STDERR_FILENO);
      if (devnull_w > STDERR_FILENO) {
        ::close(devnull_w);
      }
    }
    ::dup2(fds[1], STDOUT_FILENO);
    if (fds[1] > STDERR_FILENO) {
      ::close(fds[1]);
    }
    const long max_fd = ::sysconf(_SC_OPEN_MAX);
    const int limit = max_fd > 0 && max_fd < 65536 ? static_cast<int>(max_fd) : 65536;
    for (int fd = STDERR_FILENO + 1; fd < limit; ++fd) {
      ::close(fd);
    }
    ::execl("/bin/sh", "sh", "-c", command.c_str(), static_cast<char*>(nullptr));
    ::_exit(127);
  }
  ::close(fds[1]);
  const int flags = ::fcntl(fds[0], F_GETFL, 0);
  if (flags >= 0) {
    ::fcntl(fds[0], F_SETFL, flags | O_NONBLOCK);
  }
  *read_fd = fds[0];
  return pid;
}

}

bool run_shell_command_capture(const std::string& command,
                               std::string* output,
                               int timeout_ms)
{
  if (!output) {
    return false;
  }
  output->clear();
  if (command.empty()) {
    return false;
  }
  int read_fd = -1;
  const pid_t pid = spawn_shell_capture(command, &read_fd);
  if (pid < 0) {
    return false;
  }
  const int timeout = timeout_ms > 0 ? timeout_ms : 2000;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);
  std::string data;
  bool timed_out = false;
  for (;;) {
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
    if (remaining <= 0) {
      timed_out = true;
      break;
    }
    struct pollfd pfd{};
    pfd.fd = read_fd;
    pfd.events = POLLIN | POLLHUP;
    const int ready = ::poll(&pfd, 1, static_cast<int>(remaining));
    if (ready < 0 && errno == EINTR) {
      continue;
    }
    if (ready <= 0) {
      timed_out = true;
      break;
    }
    char buf[4096];
    const ssize_t n = ::read(read_fd, buf, sizeof(buf));
    if (n > 0) {
      if (data.size() < 65536) {
        const size_t take =
            std::min(static_cast<size_t>(n), static_cast<size_t>(65536) - data.size());
        data.append(buf, take);
      }
      continue;
    }
    if (n == 0) {
      break;
    }
    if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
      continue;
    }
    break;
  }
  ::close(read_fd);
  if (timed_out) {
    ::kill(-pid, SIGKILL);
    ::kill(pid, SIGKILL);
  }
  int status = 0;
  bool reaped = false;
  for (;;) {
    const pid_t waited = ::waitpid(pid, &status, WNOHANG);
    if (waited == pid) {
      reaped = true;
      break;
    }
    if (waited < 0 && errno != EINTR) {
      break;
    }
    if (timed_out || std::chrono::steady_clock::now() >= deadline) {
      ::kill(-pid, SIGKILL);
      ::kill(pid, SIGKILL);
      while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
      }
      reaped = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  *output = std::move(data);
  return !timed_out && reaped;
}

Indicator::Indicator(std::vector<DesktopApp> apps, IndicatorOptions options)
    : Launcher(std::move(apps), options.pie, "indicator: "),
      indicator_options_(std::move(options)),
      command_(indicator_options_.command),
      interval_ms_(indicator_options_.interval_ms > 0 ? indicator_options_.interval_ms : 2000)
{
}

Indicator::Indicator(std::vector<DesktopApp> apps,
                     PieOptions pie,
                     std::string command,
                     int interval_ms)
    : Indicator(std::move(apps), IndicatorOptions{std::move(pie), std::move(command), interval_ms})
{
}

Indicator::~Indicator()
{
  cancel_async_capture();
}

void Indicator::run()
{
  run_window("Indicator");
  if (restart_requested_) {
    restart_process();
  }
}

void Indicator::capture_output()
{
  cancel_async_capture();
  std::string raw;
  if (run_shell_command_capture(command_, &raw)) {
    output_ = indicator_format_output(raw);
  }
  else {
    output_ = {};
  }
  next_refresh_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(interval_ms_);
  debug("command output: " + output_);
}

void Indicator::update_indicator_view()
{
  if (closed_ || !ctx_ || !menu_open_) {
    return;
  }
  if (pie_title() == output_) {
    return;
  }
  if (pie_collapsed()) {
    render_page();
    return;
  }
  if (home_) {
    set_pie_title(output_);
    BK_node_invalidate(root_);
  }
}

bool Indicator::start_async_capture()
{
  next_refresh_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(interval_ms_);
  if (command_.empty()) {
    output_.clear();
    update_indicator_view();
    return false;
  }
  int read_fd = -1;
  const pid_t pid = spawn_shell_capture(command_, &read_fd);
  if (pid < 0) {
    output_.clear();
    update_indicator_view();
    return false;
  }
  capture_fd_ = read_fd;
  capture_pid_ = pid;
  capture_eof_ = false;
  capture_reaped_ = false;
  capture_timed_out_ = false;
  capture_raw_.clear();
  capture_deadline_ =
      std::chrono::steady_clock::now() + std::chrono::milliseconds(2000);
  return true;
}

void Indicator::finish_async_capture(bool ok)
{
  if (capture_fd_ >= 0) {
    ::close(capture_fd_);
    capture_fd_ = -1;
  }
  capture_pid_ = -1;
  capture_eof_ = false;
  capture_reaped_ = false;
  capture_timed_out_ = false;
  std::string raw = std::move(capture_raw_);
  capture_raw_.clear();
  if (ok) {
    output_ = indicator_format_output(raw);
  }
  else {
    output_.clear();
  }
  next_refresh_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(interval_ms_);
  debug("command output: " + output_);
  update_indicator_view();
}

void Indicator::poll_async_capture()
{
  if (capture_pid_ <= 0 && capture_fd_ < 0) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  if (capture_fd_ >= 0 && !capture_eof_ && !capture_timed_out_) {
    for (;;) {
      char buf[4096];
      const ssize_t n = ::read(capture_fd_, buf, sizeof(buf));
      if (n > 0) {
        if (capture_raw_.size() < 65536) {
          const size_t take = std::min(static_cast<size_t>(n),
                                       static_cast<size_t>(65536) - capture_raw_.size());
          capture_raw_.append(buf, take);
        }
        continue;
      }
      if (n == 0) {
        capture_eof_ = true;
        break;
      }
      if (errno == EINTR) {
        continue;
      }
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        break;
      }
      capture_eof_ = true;
      break;
    }
  }
  if (!capture_reaped_ && capture_pid_ > 0) {
    int status = 0;
    const pid_t waited = ::waitpid(capture_pid_, &status, WNOHANG);
    if (waited == capture_pid_ || (waited < 0 && errno == ECHILD)) {
      capture_reaped_ = true;
    }
  }
  if (!capture_timed_out_ && now >= capture_deadline_) {
    capture_timed_out_ = true;
    capture_eof_ = true;
    if (!capture_reaped_ && capture_pid_ > 0) {
      ::kill(-capture_pid_, SIGKILL);
      ::kill(capture_pid_, SIGKILL);
    }
    if (capture_fd_ >= 0) {
      ::close(capture_fd_);
      capture_fd_ = -1;
    }
  }
  if (!capture_timed_out_ && capture_reaped_ && capture_eof_) {
    finish_async_capture(true);
    return;
  }
  if (capture_timed_out_) {
    if (capture_fd_ >= 0) {
      ::close(capture_fd_);
      capture_fd_ = -1;
    }
    if (capture_reaped_ || capture_pid_ <= 0) {
      finish_async_capture(false);
      return;
    }
    ::kill(-capture_pid_, SIGKILL);
    ::kill(capture_pid_, SIGKILL);
  }
}

void Indicator::cancel_async_capture()
{
  if (capture_pid_ > 0) {
    ::kill(-capture_pid_, SIGKILL);
    ::kill(capture_pid_, SIGKILL);
    if (!capture_reaped_) {
      int status = 0;
      while (::waitpid(capture_pid_, &status, 0) < 0 && errno == EINTR) {
      }
    }
  }
  if (capture_fd_ >= 0) {
    ::close(capture_fd_);
    capture_fd_ = -1;
  }
  capture_pid_ = -1;
  capture_eof_ = false;
  capture_reaped_ = false;
  capture_timed_out_ = false;
  capture_raw_.clear();
}

void Indicator::refresh_output()
{
  cancel_async_capture();
  capture_output();
  update_indicator_view();
}

void Indicator::reap_launched_children()
{
  int status = 0;
  while (::waitpid(-1, &status, WNOHANG) > 0) {
  }
}

void Indicator::on_menu_open()
{
  home_ = true;
  reset_navigation();
  capture_output();
  if (!pie_collapsed()) {
    set_collapsed(true);
  }
  else {
    render_page();
  }
}

void Indicator::dismiss()
{
  if (closed_ || closing_) {
    return;
  }
  collapse_indicator();
}

void Indicator::collapse_indicator()
{
  home_ = true;
  reset_navigation();
  selected_row_ = 0;
  if (!pie_collapsed()) {
    set_collapsed(true);
  }
  else {
    render_page();
  }
}

void Indicator::on_collapsed_changed(bool collapsed)
{
  if (collapsed) {
    home_ = true;
    reset_navigation();
  }
}

void Indicator::toggle_theme()
{
  const bool light = std::strcmp(BK_theme_mode(), "light") == 0;
  options_.theme = light ? "dark" : "light";
  pie_apply_theme(options_.theme);
  render_page();
}

void Indicator::finish_app_pick()
{
  collapse_indicator();
}

void Indicator::on_watch_tick()
{
  if (closed_) {
    return;
  }
  if (capture_pid_ > 0 || capture_fd_ >= 0) {
    poll_async_capture();
    return;
  }
  reap_launched_children();
  const auto now = std::chrono::steady_clock::now();
  if (now >= next_refresh_) {
    start_async_capture();
  }
}

void Indicator::activate_pick(const PickData& pick)
{
  if (closed_ || closing_) {
    return;
  }
  if (pick.kind == PickKind::IndicatorTheme) {
    toggle_theme();
    return;
  }
  if (pick.kind == PickKind::IndicatorLauncher) {
    reset_navigation();
    home_ = false;
    selected_row_ = 0;
    render_page();
    return;
  }
  if (pick.kind == PickKind::IndicatorRestart) {
    restart_requested_ = true;
    close_window();
    return;
  }
  Launcher::activate_pick(pick);
}

void Indicator::on_window_ready()
{
  if (!win_) {
    return;
  }
  void* surface = BK_window_handle(win_);
  if (surface) {
    wayland_set_window_input_region(surface, 0, 0, 0, 0);
  }
}

bool Indicator::custom_expanded_title() const
{
  return home_;
}

double Indicator::layer_keyboard_interactivity() const
{
  return 2.0;
}

std::vector<std::string> Indicator::build_restart_args() const
{
  std::vector<std::string> args = {
      "/proc/self/exe",
      "--indicator",
      "--command",
      command_,
      "--interval",
      std::to_string(interval_ms_) + "ms",
      "--theme",
      options_.theme,
  };
  if (options_.center) {
    args.push_back("--center");
  }
  if (options_.debug) {
    args.push_back("--debug");
  }
  return args;
}

void Indicator::restart_process()
{
  cancel_async_capture();
  std::vector<std::string> args = build_restart_args();
  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (std::string& arg : args) {
    argv.push_back(arg.data());
  }
  argv.push_back(nullptr);
  ::execv(args.front().c_str(), argv.data());
  throw std::runtime_error(std::string("could not restart indicator: ") +
                           std::strerror(errno));
}

void Indicator::apply_input_region()
{
  if (!win_) {
    return;
  }
  void* surface = BK_window_handle(win_);
  if (!surface) {
    return;
  }
  const float scale = BK_scale() > 0.0f ? BK_scale() : 1.0f;
  if (!pie_collapsed()) {
    const int w = std::max(1, static_cast<int>(std::ceil(menu_w_ / scale)));
    const int h = std::max(1, static_cast<int>(std::ceil(menu_h_ / scale)));
    wayland_set_window_input_region(surface, 0, 0, w, h);
    return;
  }
  const float pad = 2.0f * scale;
  const float ring = 19.0f * scale + pad;
  float title_half = 0.0f;
  const std::string& title = pie_title();
  if (!title.empty()) {
    const float title_pad =
        2.0f * std::floor(0.4f * static_cast<float>(BK_unit()) + 0.5f);
    title_half = (BK_text_width(title.c_str(), -1) + title_pad) * 0.5f + pad;
  }
  const float half = std::max(ring, title_half);
  const float top =
      std::max(ring, 21.0f * scale + static_cast<float>(BK_unit()) + pad);
  const float rx = std::floor(static_cast<float>(menu_x_) - half);
  const float ry = std::floor(static_cast<float>(menu_y_) - top);
  const float rw = std::ceil(2.0f * half);
  const float rh = std::ceil(top + ring);
  const int x = static_cast<int>(std::floor(rx / scale));
  const int y = static_cast<int>(std::floor(ry / scale));
  const int right = static_cast<int>(std::ceil((rx + rw) / scale));
  const int bottom = static_cast<int>(std::ceil((ry + rh) / scale));
  wayland_set_window_input_region(surface, x, y, std::max(1, right - x),
                                   std::max(1, bottom - y));
}

void Indicator::handle_key(const std::string& text, const std::string& keysym, int mods)
{
  if (closing_ || closed_) {
    return;
  }
  if (!home_) {
    Launcher::handle_key(text, keysym, mods);
    return;
  }
  if (ctx_) {
    BK_key_release(ctx_, keysym.c_str(), mods);
  }
  const PieKeyEvent event = decode_pie_key(text, keysym, mods);
  if (event.action == PieKeyAction::Dismiss) {
    dismiss();
    return;
  }
  if (pie_collapsed()) {
    return;
  }
  switch (event.action) {
    case PieKeyAction::Accept:
      accept_selected();
      break;
    case PieKeyAction::Previous:
      move_selection(-1);
      break;
    case PieKeyAction::Next:
      move_selection(1);
      break;
    case PieKeyAction::PagePrevious:
      move_selection(-static_cast<int>(kMaxPieItems));
      break;
    case PieKeyAction::PageNext:
      move_selection(static_cast<int>(kMaxPieItems));
      break;
    case PieKeyAction::First:
      select_index(0);
      break;
    case PieKeyAction::Last:
      if (!row_actions_.empty()) {
        select_index(row_actions_.size() - 1);
      }
      break;
    default:
      break;
  }
}

void Indicator::render_page()
{
  if (closed_ || !ctx_ || nav_stack_.empty()) {
    return;
  }
  if (!home_ && !pie_collapsed()) {
    Launcher::render_page();
    apply_input_region();
    return;
  }
  home_ = true;
  pick_data_.clear();
  row_actions_.clear();
  std::vector<BKMenuSpec> specs;
  specs.reserve(3);
  auto push_spec = [&](const char* label, const char* icon, PickKind kind) {
    PickData data;
    data.launcher = this;
    data.kind = kind;
    row_actions_.push_back(data);
    pick_data_.push_back(std::move(data));
    BKMenuSpec spec{};
    spec.text = label;
    spec.icon = pie_icon_id(icon);
    spec.checked = -1;
    spec.enabled = 1;
    spec.fn = &Launcher::on_item_pick;
    spec.data = &pick_data_.back();
    specs.push_back(spec);
  };
  const bool light = std::strcmp(BK_theme_mode(), "light") == 0;
  push_spec(light ? "Theme: Light" : "Theme: Dark", "PREFERENCES",
            PickKind::IndicatorTheme);
  push_spec("Launcher", "MENU_PANEL", PickKind::IndicatorLauncher);
  push_spec("Restart", "SYSTEM", PickKind::IndicatorRestart);
  if (selected_row_ >= row_actions_.size()) {
    selected_row_ = 0;
  }
  const std::string title = output_;
  set_pie_title(title);
  const PiePoint center =
      pie_collapsed()
          ? pie_fit_collapsed_center(anchor_x_, anchor_y_, menu_w_, menu_h_, title)
          : pie_fit_center(anchor_x_, anchor_y_, menu_w_, menu_h_, specs, title);
  menu_x_ = center.x;
  menu_y_ = center.y;
  if (pie_collapsed()) {
    if (BK_popup_count(ctx_) > 0) {
      BK_close_popups(ctx_);
    }
    BK_node_invalidate(root_);
  }
  else {
    BK_open_pie(ctx_, specs.data(), static_cast<int>(specs.size()), nullptr,
                menu_x_, menu_y_);
    if (!row_actions_.empty()) {
      highlight_selected();
    }
    BK_node_invalidate(root_);
  }
  apply_input_region();
}

}
