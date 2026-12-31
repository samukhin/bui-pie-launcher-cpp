#include "test_support.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>

using namespace bui_pie;
using test::check;
using test::make_app;
using test::open_indicator;
using test::wait_file;

namespace {

void write_text_file(const std::string& path, const std::string& text)
{
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out << text;
}

}

void test_indicator()
{
  unsetenv("BUI_PIE_LAUNCHER_THEME");
  {
    int ms = 0;
    check(parse_duration_ms("2s", &ms) && ms == 2000, "duration parses seconds");
    check(parse_duration_ms("500ms", &ms) && ms == 500, "duration parses milliseconds");
    check(parse_duration_ms("1m", &ms) && ms == 60000, "duration parses minutes");
    check(parse_duration_ms("1h", &ms) && ms == 3600000, "duration parses hours");
    check(parse_duration_ms("1.5s", &ms) && ms == 1500, "duration parses fractional seconds");
    check(!parse_duration_ms("", &ms), "empty duration is rejected");
    check(!parse_duration_ms("2", &ms), "duration without unit is rejected");
    check(!parse_duration_ms("0s", &ms), "zero duration is rejected");
    check(!parse_duration_ms("-1s", &ms), "negative duration is rejected");
    check(!parse_duration_ms("2x", &ms), "unknown duration unit is rejected");
    check(!parse_duration_ms("nan", &ms), "non-finite duration is rejected");
  }
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--indicator";
    char p2[] = "--command";
    char p3[] = "echo test";
    char p4[] = "--interval";
    char p5[] = "2s";
    char* argv[] = {p0, p1, p2, p3, p4, p5};
    CliOptions opts;
    check(parse_cli(6, argv, &opts) == -1, "cli parses indicator arguments");
    check(opts.indicator && opts.command == "echo test" && opts.interval == "2s" &&
              opts.interval_ms == 2000,
          "cli stores indicator command and interval");
  }
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--indicator";
    char p2[] = "--command=printf ok";
    char p3[] = "--interval=250ms";
    char* argv[] = {p0, p1, p2, p3};
    CliOptions opts;
    check(parse_cli(4, argv, &opts) == -1 && opts.command == "printf ok" &&
              opts.interval_ms == 250,
          "cli accepts attached indicator options");
  }
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--indicator";
    char* argv[] = {p0, p1};
    CliOptions opts;
    check(parse_cli(2, argv, &opts) == 2, "indicator requires a command");
  }
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--indicator";
    char p2[] = "--chooser";
    char p3[] = "--command";
    char p4[] = "echo test";
    char* argv[] = {p0, p1, p2, p3, p4};
    CliOptions opts;
    check(parse_cli(5, argv, &opts) == 2, "indicator rejects chooser mode");
  }
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--indicator";
    char p2[] = "--command";
    char p3[] = "echo test";
    char p4[] = "--interval";
    char p5[] = "later";
    char* argv[] = {p0, p1, p2, p3, p4, p5};
    CliOptions opts;
    check(parse_cli(6, argv, &opts) == 2, "cli rejects invalid indicator interval");
  }
  {
    check(indicator_format_output("  hello \n\tworld \x01\r\n") == "hello world",
          "indicator output collapses whitespace and strips controls");
    std::string long_text(120, 'x');
    const std::string truncated = indicator_format_output(long_text);
    check(truncated.size() == kMaxDisplayCodepoints + 3 &&
              truncated.substr(truncated.size() - 3) == "...",
          "indicator output truncates long labels with display ellipsis");
    std::string out = "stale";
    check(run_shell_command_capture("printf 'line one\\nline two\\n'", &out, 1000) &&
              indicator_format_output(out) == "line one line two",
          "indicator command captures stdout");
    out = "stale";
    check(!run_shell_command_capture("", &out, 100) && out.empty(),
          "empty indicator command fails cleanly");
    const auto start = std::chrono::steady_clock::now();
    check(!run_shell_command_capture("sleep 5", &out, 60),
          "indicator command timeout returns failure");
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - start)
                             .count();
    check(elapsed < 1500, "indicator command timeout kills the command promptly");
  }

  const std::string data_path = "/tmp/bui-pie-launcher-cpp-indicator.txt";
  write_text_file(data_path, "first\n");
  pie_apply_theme("dark");
  {
    Indicator ind({make_app("Probe")}, PieOptions{}, "cat " + data_path, 2000);
    open_indicator(ind);
    check(ind.pie_collapsed(), "indicator starts collapsed");
    check(BK_popup_count(ind.ctx_) == 0, "indicator starts without popup branches");
    check(ind.home() && ind.pie_title() == "first",
          "indicator label starts with command output");
    check(ind.interval_ms() == 2000 && ind.command() == "cat " + data_path,
          "indicator stores interval and command");
    BuiRaster* raster = BUI_raster_create(640, 480);
    BUI_raster_set_alpha(raster, 1);
    BK_render(ind.ctx_, raster, 640, 480, 1);
    const uint32_t* pixels = BUI_raster_pixels(raster);
    check((pixels[ind.menu_y_ * 640 + ind.menu_x_ + 15] & 0xff000000u) != 0,
          "collapsed indicator renders its ring");
    BUI_raster_free(raster);

    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    check(!ind.pie_collapsed() && BK_popup_count(ind.ctx_) == 1,
          "indicator center click expands branches");
    BKNode* pie = BK_popup(ind.ctx_, 0);
    check(BK_menu_row_count(pie) == 3, "indicator root has three branches");
    check(std::string(BK_menu_row_text(pie, 0)) == "Theme: Dark",
          "indicator root exposes theme branch");
    check(std::string(BK_menu_row_text(pie, 1)) == "Launcher",
          "indicator root exposes launcher branch");
    check(std::string(BK_menu_row_text(pie, 2)) == "Restart",
          "indicator root exposes restart branch");

    BK_key(ind.ctx_, "", "Return", 0);
    check(std::strcmp(BK_theme_mode(), "light") == 0,
          "indicator theme branch switches to light");
    pie = BK_popup(ind.ctx_, 0);
    check(BK_menu_row_count(pie) == 3 &&
              std::string(BK_menu_row_text(pie, 0)) == "Theme: Light",
          "indicator theme label updates");
    BK_key(ind.ctx_, "", "Return", 0);
    check(std::strcmp(BK_theme_mode(), "dark") == 0,
          "indicator theme branch switches back to dark");

    BK_key(ind.ctx_, "", "Down", 0);
    BK_key(ind.ctx_, "", "Return", 0);
    check(!ind.home(), "indicator launcher branch enters launcher navigation");
    pie = BK_popup(ind.ctx_, 0);
    check(BK_menu_row_count(pie) == 2 &&
              std::string(BK_menu_row_text(pie, 0)) == "Other",
          "indicator launcher shows launcher root categories");

    BK_key(ind.ctx_, "", "Escape", 0);
    check(ind.pie_collapsed() && !ind.closed_ && !ind.closing_ && ind.home(),
          "Esc in indicator launcher collapses branches but keeps indicator alive");
    check(BK_popup_count(ind.ctx_) == 0, "Esc collapse removes indicator branches");
    BK_key(ind.ctx_, "", "Escape", 0);
    check(ind.pie_collapsed() && !ind.closed_ && ind.home(),
          "Esc while collapsed keeps indicator alive");
    BK_key(ind.ctx_, "c", "c", BK_CTRL);
    check(ind.pie_collapsed() && !ind.closed_, "Ctrl+C does not close indicator");

    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    check(!ind.pie_collapsed(), "indicator expands again");
    BK_key(ind.ctx_, "c", "c", BK_CTRL);
    check(ind.pie_collapsed() && !ind.closed_, "Ctrl+C collapses expanded indicator");
    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    BK_key(ind.ctx_, "x", "x", 0);
    BK_key(ind.ctx_, "", "Return", 0);
    check(!ind.closed_ && !ind.pie_collapsed() && ind.home(),
          "typing and Enter on indicator root do not close it");
    BK_key(ind.ctx_, "", "Escape", 0);
    check(ind.pie_collapsed() && !ind.closed_ && ind.home(),
          "Escape collapses indicator root");

    write_text_file(data_path, "second\n");
    ind.refresh_output();
    check(ind.pie_title() == "second", "indicator refresh updates collapsed label");

    BK_press(ind.ctx_, 1, 1, BK_BUTTON1);
    BK_release(ind.ctx_, 1, 1, 0);
    check(!ind.closed_ && ind.pie_collapsed() && ind.home(),
          "collapsed outside click keeps indicator alive");
  }

  {
    write_text_file(data_path, "open\n");
    Indicator ind({make_app("Probe")}, PieOptions{}, "cat " + data_path, 2000);
    open_indicator(ind);
    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    BKNode* pie = BK_popup(ind.ctx_, 0);
    check(pie != nullptr && BK_menu_row_count(pie) == 3,
          "expanded indicator starts with three branches");
    write_text_file(data_path, "updated\n");
    ind.next_refresh_ = std::chrono::steady_clock::now() - std::chrono::milliseconds(1);
    ind.on_watch_tick();
    check(ind.capture_pid_ > 0, "expanded indicator starts asynchronous refresh");
    for (int i = 0; i < 100 && ind.capture_pid_ > 0; ++i) {
      ind.on_watch_tick();
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(ind.pie_title() == "updated", "expanded indicator label updates in place");
    check(BK_popup(ind.ctx_, 0) == pie,
          "expanded indicator refresh keeps the same popup");
    check(ind.home() && !ind.pie_collapsed(),
          "expanded indicator stays open after refresh");
    BuiRaster* raster = BUI_raster_create(640, 480);
    BUI_raster_set_alpha(raster, 1);
    BK_render(ind.ctx_, raster, 640, 480, 1);
    const int title_y = static_cast<int>(
        ind.menu_y_ - 21.0f * BK_scale() - static_cast<float>(BK_unit()) * 0.5f);
    const uint32_t* pixels = BUI_raster_pixels(raster);
    check((pixels[title_y * 640 + ind.menu_x_] & 0xff000000u) != 0,
          "expanded indicator draws its custom title panel");
    BUI_raster_free(raster);
  }

  {
    write_text_file(data_path, "v1\n");
    Indicator ind({make_app("Probe")}, PieOptions{}, "cat " + data_path, 5000);
    open_indicator(ind);
    check(ind.pie_title() == "v1", "indicator initial output for interval test");
    write_text_file(data_path, "v2\n");
    ind.on_watch_tick();
    check(ind.pie_title() == "v1" && ind.capture_pid_ < 0,
          "indicator waits for its refresh interval");
    ind.next_refresh_ = std::chrono::steady_clock::now() - std::chrono::milliseconds(1);
    ind.on_watch_tick();
    check(ind.capture_pid_ > 0 && ind.pie_title() == "v1",
          "indicator timer starts non-blocking capture");
    for (int i = 0; i < 100 && ind.capture_pid_ > 0; ++i) {
      ind.on_watch_tick();
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(ind.pie_title() == "v2", "indicator watch tick refreshes after interval");
    write_text_file(data_path, "v3\n");
    ind.next_refresh_ = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    ind.on_watch_tick();
    check(ind.pie_title() == "v2", "indicator does not refresh before interval");
  }

  {
    write_text_file(data_path, "quick\n");
    Indicator ind({make_app("Probe")}, PieOptions{}, "cat " + data_path, 2000);
    open_indicator(ind);
    ind.command_ = "sleep 5";
    ind.next_refresh_ = std::chrono::steady_clock::now() - std::chrono::milliseconds(1);
    const auto start = std::chrono::steady_clock::now();
    ind.on_watch_tick();
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - start)
                             .count();
    check(elapsed < 300, "slow indicator command does not block timer callback");
    check(ind.capture_pid_ > 0, "slow indicator command runs asynchronously");
    ind.capture_deadline_ = std::chrono::steady_clock::now() - std::chrono::milliseconds(1);
    const auto kill_start = std::chrono::steady_clock::now();
    ind.on_watch_tick();
    const auto kill_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  std::chrono::steady_clock::now() - kill_start)
                                  .count();
    check(kill_elapsed < 300, "timed out indicator command is killed without blocking");
    for (int i = 0; i < 200 && (ind.capture_pid_ > 0 || ind.capture_fd_ >= 0); ++i) {
      ind.on_watch_tick();
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(ind.capture_pid_ <= 0 && ind.capture_fd_ < 0 && ind.output().empty(),
          "timed out indicator command clears label after asynchronous reap");
  }

  {
    pie_apply_theme("dark");
    PieOptions pie;
    pie.center = true;
    pie.debug = true;
    Indicator ind({make_app("Probe")}, pie, "printf test", 250);
    open_indicator(ind);
    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    BK_key(ind.ctx_, "", "Return", 0);
    check(std::strcmp(BK_theme_mode(), "light") == 0,
          "indicator theme toggled before restart");
    BK_key(ind.ctx_, "", "End", 0);
    BK_key(ind.ctx_, "", "Return", 0);
    check(ind.restart_requested() && ind.closed_,
          "indicator restart branch requests process restart");
    const std::vector<std::string> args = ind.build_restart_args();
    auto has_arg_pair = [&](const std::string& key, const std::string& value) {
      for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] == key && args[i + 1] == value) {
          return true;
        }
      }
      return false;
    };
    auto has_arg = [&](const std::string& value) {
      return std::find(args.begin(), args.end(), value) != args.end();
    };
    check(!args.empty() && args[0] == "/proc/self/exe" && has_arg("--indicator") &&
              has_arg_pair("--command", "printf test") &&
              has_arg_pair("--interval", "250ms") &&
              has_arg_pair("--theme", "light") && has_arg("--center") &&
              has_arg("--debug"),
          "indicator restart arguments preserve current options and theme");
    pie_apply_theme("dark");
  }

  {
    write_text_file(data_path, "alive\n");
    Indicator ind({make_app("Probe")}, PieOptions{}, "cat " + data_path, 2000);
    open_indicator(ind);
    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    ind.had_focus_ = true;
    ind.on_focus_cb(&ind, nullptr, 0);
    check(!ind.closed_ && ind.pie_collapsed() && ind.home(),
          "focus loss collapses indicator without closing it");

    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    BK_close_popups(ind.ctx_);
    const int popup_loss_schedules = ind.schedule_count_;
    ind.watch_popups();
    check(!ind.closed_ && ind.pie_collapsed() && ind.home(),
          "popup loss collapses indicator without closing it");
    check(ind.schedule_count_ == popup_loss_schedules + 1 &&
              ind.last_schedule_ms_ == kPopupWatchMs,
          "popup loss reschedules indicator popup watcher");

    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    ind.install_signal_handler();
    ::kill(::getpid(), SIGUSR1);
    const int timer_signal_schedules = ind.schedule_count_;
    ind.on_timer_cb(&ind, nullptr, 0);
    check(!ind.closed_ && ind.pie_collapsed() && ind.home(),
          "SIGUSR1 collapses indicator without closing it");
    check(ind.schedule_count_ == timer_signal_schedules + 1 &&
              ind.last_schedule_ms_ == kPopupWatchMs,
          "SIGUSR1 timer path reschedules indicator popup watcher");

    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    ::kill(::getpid(), SIGUSR1);
    const int watcher_signal_schedules = ind.schedule_count_;
    ind.watch_popups();
    check(!ind.closed_ && ind.pie_collapsed() && ind.home(),
          "SIGUSR1 popup watcher collapses indicator without closing it");
    check(ind.schedule_count_ == watcher_signal_schedules + 1 &&
              ind.last_schedule_ms_ == kPopupWatchMs,
          "SIGUSR1 popup watcher reschedules indicator timer");
    ind.restore_signal_handler();
  }

  {
    const std::string probe = "/tmp/bui-pie-launcher-cpp-indicator-probe";
    std::remove(probe.c_str());
    Indicator ind({make_app("Probe", probe)}, PieOptions{}, "printf test", 2000);
    open_indicator(ind);
    BK_press(ind.ctx_, ind.menu_x_, ind.menu_y_, BK_BUTTON1);
    BK_release(ind.ctx_, ind.menu_x_, ind.menu_y_, 0);
    BK_key(ind.ctx_, "", "Down", 0);
    BK_key(ind.ctx_, "", "Return", 0);
    check(!ind.home(), "indicator entered launcher before app selection");
    BK_key(ind.ctx_, "", "Return", 0);
    check(ind.nav_stack_.size() == 2, "indicator launcher opens category");
    BK_key(ind.ctx_, "", "Return", 0);
    check(wait_file(probe), "indicator launcher launches selected application");
    check(!ind.closed_ && !ind.closing_ && ind.pie_collapsed() && ind.home(),
          "indicator collapses after launching an application");
  }

  {
    const std::string probe = "/tmp/bui-pie-launcher-cpp-indicator-reap-probe";
    std::remove(probe.c_str());
    Indicator ind({make_app("Probe", probe)}, PieOptions{}, "printf test", 5000);
    open_indicator(ind);
    const pid_t child = launch_app(make_app("Probe", probe));
    check(child > 0 && wait_file(probe), "indicator launch probe starts");
    bool reaped = false;
    for (int i = 0; i < 100 && !reaped; ++i) {
      ind.on_watch_tick();
      errno = 0;
      int status = 0;
      const pid_t waited = ::waitpid(child, &status, WNOHANG);
      if (waited < 0 && errno == ECHILD) {
        reaped = true;
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(reaped, "indicator reaps launched child processes");
    std::remove(probe.c_str());
  }

  {
    check(default_lock_path() != indicator_lock_path(),
          "indicator uses a separate instance lock path");
    const std::string normal_path = "/tmp/bui-pie-launcher-cpp-normal.lock";
    const std::string indicator_path_path = "/tmp/bui-pie-launcher-cpp-indicator.lock";
    std::remove(normal_path.c_str());
    std::remove(indicator_path_path.c_str());
    InstanceLock normal;
    InstanceLock indicator;
    InstanceLock second_indicator;
    check(normal.acquire(normal_path), "normal instance acquires normal lock");
    check(indicator.acquire(indicator_path_path),
          "indicator acquires its lock while normal instance runs");
    check(!second_indicator.acquire(indicator_path_path),
          "second indicator is rejected while indicator runs");
    normal.release();
    indicator.release();
    const pid_t child = test::spawn_named_child("bui-pie-launcher");
    check(child > 0, "indicator conflict probe child started");
    if (child > 0) {
      check(handle_indicator_conflict(std::to_string(static_cast<long>(child)), false) == 1,
            "indicator lock conflict exits with code 1");
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      check(::kill(child, 0) == 0, "indicator lock conflict does not signal running instance");
      test::terminate_child(child);
    }
  }
  pie_apply_theme("dark");
}
