#pragma once

#include <chrono>
#include <string>
#include <sys/types.h>
#include <vector>

#include "ui.hpp"

namespace bui_pie {

struct IndicatorOptions {
  PieOptions pie;
  std::string command;
  int interval_ms = 2000;
};

std::string indicator_format_output(const std::string& raw);
bool run_shell_command_capture(const std::string& command,
                               std::string* output,
                               int timeout_ms = 2000);

class Indicator : public Launcher {
 public:
  Indicator(std::vector<DesktopApp> apps, IndicatorOptions options);
  Indicator(std::vector<DesktopApp> apps,
            PieOptions pie,
            std::string command,
            int interval_ms = 2000);
  ~Indicator() override;

  void run();
  void refresh_output();
  const std::string& output() const { return output_; }
  const std::string& command() const { return command_; }
  int interval_ms() const { return interval_ms_; }
  bool home() const { return home_; }
  bool restart_requested() const { return restart_requested_; }

 protected:
  void on_menu_open() override;
  void handle_key(const std::string& text, const std::string& keysym, int mods) override;
  void render_page() override;
  void dismiss() override;
  void activate_pick(const PickData& pick) override;
  void finish_app_pick() override;
  void on_watch_tick() override;
  void on_collapsed_changed(bool collapsed) override;
  void on_window_ready() override;
  bool custom_expanded_title() const override;
  double layer_keyboard_interactivity() const override;

 private:
  void capture_output();
  void update_indicator_view();
  bool start_async_capture();
  void poll_async_capture();
  void finish_async_capture(bool ok);
  void cancel_async_capture();
  void reap_launched_children();
  void toggle_theme();
  void collapse_indicator();
  void apply_input_region();
  std::vector<std::string> build_restart_args() const;
  void restart_process();

  IndicatorOptions indicator_options_;
  std::string command_;
  int interval_ms_ = 2000;
  std::string output_;
  bool home_ = true;
  bool restart_requested_ = false;
  int capture_fd_ = -1;
  pid_t capture_pid_ = -1;
  bool capture_eof_ = false;
  bool capture_reaped_ = false;
  bool capture_timed_out_ = false;
  std::string capture_raw_;
  std::chrono::steady_clock::time_point capture_deadline_{};
  std::chrono::steady_clock::time_point next_refresh_{};
};

}
