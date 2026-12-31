#include "pie_window.hpp"

#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <utility>

#include "pie_ui.hpp"
#include "pointer_compat.hpp"

extern "C" int bk_animations_enabled(void);

namespace bui_pie {

namespace {

volatile std::sig_atomic_t g_dismiss_requested = 0;

extern "C" void pie_window_sigusr1_handler(int)
{
  g_dismiss_requested = 1;
}

}

PieWindow::PieWindow(PieOptions options, std::string tag)
    : options_(std::move(options)), tag_(std::move(tag))
{
}

PieWindow::~PieWindow()
{
  cleanup();
}

void PieWindow::debug(const std::string& message) const
{
  if (options_.debug) {
    std::fprintf(stderr, "[bui-pie-launcher] %s%s\n", tag_.c_str(), message.c_str());
    std::fflush(stderr);
  }
}

void PieWindow::init_ui()
{
  root_ = BK_node_new("custom");
  if (!root_) {
    throw std::runtime_error("could not create the BUI root node");
  }
  BKCustomClass custom{};
  custom.draw = &PieWindow::custom_draw_cb;
  BK_custom_set(root_, &custom, this);
  BK_set_num(root_, "events", 1);
  ctx_ = BK_context_new(root_);
  if (!ctx_) {
    throw std::runtime_error("could not create the BUI context");
  }
  register_pointer_window(ctx_, this);
  BKHost host{};
  host.data = this;
  host.emit = &PieWindow::host_emit_cb;
  BK_context_set_host(ctx_, &host);
}

void PieWindow::cleanup()
{
  restore_signal_handler();
  end_center_gesture();
  if (ctx_) {
    unregister_pointer_window(ctx_);
  }
  if (win_) {
    BK_window_free(win_);
    win_ = nullptr;
  }
  if (ctx_) {
    BK_context_free(ctx_);
    ctx_ = nullptr;
  }
  if (root_) {
    BK_node_free(root_);
    root_ = nullptr;
  }
}

void PieWindow::install_signal_handler()
{
  if (sigusr1_installed_) {
    return;
  }
  g_dismiss_requested = 0;
  struct sigaction action{};
  action.sa_handler = &pie_window_sigusr1_handler;
  sigemptyset(&action.sa_mask);
  action.sa_flags = SA_RESTART;
  if (::sigaction(SIGUSR1, &action, &prev_sigusr1_) == 0) {
    sigusr1_installed_ = true;
  }
}

void PieWindow::restore_signal_handler()
{
  if (!sigusr1_installed_) {
    return;
  }
  ::sigaction(SIGUSR1, &prev_sigusr1_, nullptr);
  sigusr1_installed_ = false;
  g_dismiss_requested = 0;
}

bool PieWindow::consume_dismiss_signal()
{
  if (!g_dismiss_requested) {
    return false;
  }
  g_dismiss_requested = 0;
  return true;
}

void PieWindow::host_emit_cb(void* data, BKNode* node, int kind, void* ref, double a, double b)
{
  (void)node;
  (void)b;
  auto* self = static_cast<PieWindow*>(data);
  if (!self) {
    return;
  }
  if (kind == BK_EV_KEY) {
    const HostKeyEvent event = parse_host_key_event(ref);
    self->handle_key(event.text, event.keysym, static_cast<int>(a));
    if (self->ctx_) {
      BK_key_taken(self->ctx_);
    }
  }
  else if (kind == BK_EV_CALL) {
    self->dismiss();
  }
}

void PieWindow::on_timer_cb(void* data, BKWindow* win, int id)
{
  (void)win;
  (void)id;
  auto* self = static_cast<PieWindow*>(data);
  if (!self || self->closed_) {
    return;
  }
  if (self->consume_dismiss_signal()) {
    self->debug("received SIGUSR1; dismissing");
    self->dismiss();
    if (!self->closed_) {
      self->schedule(kPopupWatchMs);
    }
    return;
  }
  if (self->pending_close_) {
    self->pending_close_ = false;
    self->close_window();
    return;
  }
  if (!self->menu_open_) {
    const bool opened = self->try_open();
    if (!self->closed_) {
      self->schedule(opened ? kPopupWatchMs : 20);
    }
    return;
  }
  self->watch_popups();
}

int PieWindow::on_close_cb(void* data, BKWindow* win)
{
  (void)win;
  auto* self = static_cast<PieWindow*>(data);
  if (self) {
    self->closing_ = true;
    self->closed_ = true;
  }
  return 1;
}

void PieWindow::on_frame_cb(void* data, BKWindow* win)
{
  auto* self = static_cast<PieWindow*>(data);
  if (!self || !win || self->closed_) {
    return;
  }
  if (self->consume_dismiss_signal()) {
    self->debug("received SIGUSR1; dismissing");
    self->dismiss();
    return;
  }
  if (!self->menu_open_) {
    return;
  }
  double px = 0.0;
  double py = 0.0;
  if (BK_window_wm_get(win, "pointer", &px, &py) == 0) {
    return;
  }
  const int ix = static_cast<int>(std::llround(px));
  const int iy = static_cast<int>(std::llround(py));
  if (ix == self->last_pointer_x_ && iy == self->last_pointer_y_) {
    return;
  }
  self->last_pointer_x_ = ix;
  self->last_pointer_y_ = iy;
  if (self->collapsed_) {
    BK_node_invalidate(self->root_);
  }
  self->sync_pointer_selection(px, py);
}

void PieWindow::on_focus_cb(void* data, BKWindow* win, int active)
{
  (void)win;
  auto* self = static_cast<PieWindow*>(data);
  if (!self) {
    return;
  }
  if (active) {
    self->had_focus_ = true;
    return;
  }
  if (self->had_focus_ && !self->closing_) {
    self->debug("focus lost; dismissing");
    self->dismiss();
  }
}

bool PieWindow::center_gesture_active() const
{
  return center_pressed_;
}

bool PieWindow::pie_collapsed() const
{
  return collapsed_;
}

void PieWindow::set_pie_title(const std::string& title)
{
  pie_title_ = title;
}

const std::string& PieWindow::pie_title() const
{
  return pie_title_;
}

void PieWindow::set_collapsed(bool collapsed)
{
  if (collapsed_ == collapsed) {
    return;
  }
  collapsed_ = collapsed;
  on_collapsed_changed(collapsed_);
  render_page();
}

void PieWindow::custom_draw_cb(void* data,
                               BKNode* node,
                               BuiRaster* raster,
                               const int* rect)
{
  (void)node;
  (void)rect;
  auto* self = static_cast<PieWindow*>(data);
  if (!self || !self->menu_open_ || self->closed_ || self->closing_) {
    return;
  }
  if (self->collapsed_) {
    pie_draw_collapsed(raster, self->menu_x_, self->menu_y_, self->pie_title_,
                       self->last_pointer_x_, self->last_pointer_y_);
    return;
  }
  if (self->custom_expanded_title()) {
    pie_draw_title(raster, self->menu_x_, self->menu_y_, self->pie_title_);
  }
}

bool PieWindow::pointer_exceeds_drag(int x, int y) const
{
  const float dx = static_cast<float>(x - drag_press_x_);
  const float dy = static_cast<float>(y - drag_press_y_);
  const float threshold = 4.0f * BK_scale();
  return dx * dx + dy * dy > threshold * threshold;
}

void PieWindow::end_center_gesture()
{
  center_pressed_ = false;
  center_drag_moved_ = false;
  cursor_pie_ = nullptr;
  cursor_value_ = -2;
}

void PieWindow::update_pointer_cursor(int x, int y)
{
  if (!ctx_ || closed_ || closing_ || !menu_open_) {
    return;
  }
  BKNode* target = BK_popup(ctx_, 0);
  if (!target && collapsed_) {
    target = root_;
  }
  if (!target) {
    return;
  }
  int value = -1;
  if (center_pressed_) {
    value = BK_CURSOR_MOVE;
  }
  else if (pie_pointer_in_center(x, y, menu_x_, menu_y_, menu_w_, menu_h_)) {
    value = BK_CURSOR_HAND;
  }
  if (target == cursor_pie_ && value == cursor_value_) {
    return;
  }
  if (target == root_) {
    BK_custom_set_cursor(root_, value);
  }
  else {
    BK_set_num(target, "cursor", value);
  }
  cursor_pie_ = target;
  cursor_value_ = value;
}

void PieWindow::update_center_drag(int x, int y)
{
  int next_x = drag_start_anchor_x_ + (x - drag_press_x_);
  int next_y = drag_start_anchor_y_ + (y - drag_press_y_);
  if (menu_w_ > 0) {
    next_x = std::clamp(next_x, 0, menu_w_ - 1);
  }
  if (menu_h_ > 0) {
    next_y = std::clamp(next_y, 0, menu_h_ - 1);
  }
  if (next_x == anchor_x_ && next_y == anchor_y_) {
    return;
  }
  anchor_x_ = next_x;
  anchor_y_ = next_y;
  const bool animations = bk_animations_enabled() != 0;
  BK_set_animations(0);
  render_page();
  BK_set_animations(animations ? 1 : 0);
}

bool PieWindow::handle_pointer_press(int x, int y, int mods)
{
  (void)mods;
  if (center_pressed_) {
    return true;
  }
  if (closed_ || closing_ || !menu_open_) {
    return false;
  }
  if (!pie_pointer_in_center(x, y, menu_x_, menu_y_, menu_w_, menu_h_)) {
    if (collapsed_) {
      dismiss();
      return true;
    }
    return false;
  }
  center_pressed_ = true;
  center_drag_moved_ = false;
  drag_press_x_ = x;
  drag_press_y_ = y;
  drag_start_anchor_x_ = menu_x_;
  drag_start_anchor_y_ = menu_y_;
  return true;
}

bool PieWindow::handle_pointer_motion(int x, int y, int mods)
{
  if (!center_pressed_) {
    return false;
  }
  if ((mods & BK_BUTTON1) == 0) {
    return false;
  }
  if (closed_ || closing_ || !menu_open_) {
    end_center_gesture();
    return true;
  }
  if (!center_drag_moved_) {
    if (!pointer_exceeds_drag(x, y)) {
      return true;
    }
    center_drag_moved_ = true;
  }
  update_center_drag(x, y);
  return true;
}

bool PieWindow::handle_pointer_release(int x, int y, int mods)
{
  (void)mods;
  if (!center_pressed_) {
    return false;
  }
  bool toggle = false;
  if (!closed_ && !closing_ && menu_open_) {
    if (center_drag_moved_ || pointer_exceeds_drag(x, y)) {
      center_drag_moved_ = true;
      update_center_drag(x, y);
    }
    else {
      toggle = true;
    }
  }
  end_center_gesture();
  if (toggle) {
    set_collapsed(!collapsed_);
  }
  return true;
}

bool PieWindow::handle_pointer_cancel(int mods)
{
  (void)mods;
  if (!center_pressed_) {
    return false;
  }
  end_center_gesture();
  return true;
}

void PieWindow::schedule(int ms)
{
  if (closed_) {
    return;
  }
  ++schedule_count_;
  last_schedule_ms_ = ms;
  if (win_) {
    BK_window_timer(win_, ms);
  }
}

bool PieWindow::try_open()
{
  if (closed_ || !win_) {
    closed_ = true;
    return false;
  }
  const PieOpenDecision decision = pie_decide_open(win_, options_.center, opened_at_);
  if (decision.status == PieOpenDecision::Status::Wait) {
    return false;
  }
  if (decision.status == PieOpenDecision::Status::Closed) {
    closed_ = true;
    return false;
  }
  if (decision.fallback_size) {
    debug("output size is still unknown; falling back to 1280x800");
  }
  open_menu(decision.x, decision.y, decision.w, decision.h);
  return true;
}

void PieWindow::open_menu(int x, int y, int w, int h)
{
  anchor_x_ = x;
  anchor_y_ = y;
  menu_x_ = x;
  menu_y_ = y;
  menu_w_ = w;
  menu_h_ = h;
  menu_open_ = true;
  collapsed_ = false;
  cursor_pie_ = nullptr;
  cursor_value_ = -2;
  last_pointer_x_ = x;
  last_pointer_y_ = y;
  if (win_) {
    double px = 0.0;
    double py = 0.0;
    if (BK_window_wm_get(win_, "pointer", &px, &py) != 0) {
      last_pointer_x_ = static_cast<int>(std::llround(px));
      last_pointer_y_ = static_cast<int>(std::llround(py));
    }
  }
  BK_set_pointer(ctx_, x, y);
  on_menu_open();
}

void PieWindow::watch_popups()
{
  if (closed_) {
    return;
  }
  if (consume_dismiss_signal()) {
    debug("received SIGUSR1; dismissing");
    dismiss();
    if (!closed_) {
      schedule(kPopupWatchMs);
    }
    return;
  }
  if (!ctx_) {
    if (!closed_) {
      schedule(kPopupWatchMs);
    }
    return;
  }
  if (win_ && !BK_window_is_open(win_)) {
    closed_ = true;
    return;
  }
  if (menu_open_ && !collapsed_ && BK_popup_count(ctx_) == 0) {
    debug("menu closed; dismissing");
    dismiss();
    if (!closed_) {
      schedule(kPopupWatchMs);
    }
    return;
  }
  on_watch_tick();
  schedule(kPopupWatchMs);
}

void PieWindow::close_window()
{
  if (closed_) {
    return;
  }
  end_center_gesture();
  closing_ = true;
  closed_ = true;
  if (ctx_) {
    BK_close_popups(ctx_);
  }
  if (win_) {
    BK_window_close(win_);
  }
}

void PieWindow::run_window(const char* title)
{
  setenv("BUI_APP_ID", "bui-pie-launcher", 0);
  setenv("BUI_WINDOW_BACKEND", "wayland", 0);
  pie_apply_theme(options_.theme);
  install_signal_handler();
  init_ui();

  win_ = BK_window_new(ctx_, title, 640, 480);
  if (!win_) {
    cleanup();
    throw std::runtime_error("could not create the native window");
  }
  BKWindowCallbacks callbacks{};
  callbacks.data = this;
  callbacks.on_timer = &PieWindow::on_timer_cb;
  callbacks.on_close = &PieWindow::on_close_cb;
  callbacks.on_frame = &PieWindow::on_frame_cb;
  callbacks.on_focus = &PieWindow::on_focus_cb;
  BK_window_set_callbacks(win_, &callbacks);

  double has_layer = 0.0;
  double current_layer = 0.0;
  const int layer_ok = BK_window_wm_get(win_, "layer", &has_layer, &current_layer);
  if (!layer_ok || has_layer == 0.0) {
    close_window();
    cleanup();
    throw std::runtime_error(
        "the Wayland compositor does not support wlr-layer-shell (zwlr_layer_shell_v1)");
  }

  BK_window_wm(win_, "transparent", 1.0, 0.0);
  BK_window_wm(win_, "anchor", 15.0, 0.0);
  BK_window_wm(win_, "layer", 3.0, layer_keyboard_interactivity());
  BK_window_show(win_);
  on_window_ready();

  opened_at_ = std::chrono::steady_clock::now();
  BK_window_timer(win_, 20);
  BK_window_run();

  closed_ = true;
  if (win_ && options_.debug) {
    debug("event loop finished after " + std::to_string(BK_window_frames(win_)) +
          " rendered frames");
  }
  cleanup();
}

}
