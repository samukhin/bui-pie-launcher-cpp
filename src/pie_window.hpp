#pragma once

#include <chrono>
#include <csignal>
#include <string>

#include "BUI_kit.h"

namespace bui_pie {

struct PieOptions {
  bool center = false;
  std::string theme = "dark";
  bool debug = false;
};

class PieWindow {
 public:
  explicit PieWindow(PieOptions options, std::string tag = {});
  virtual ~PieWindow();

  PieWindow(const PieWindow&) = delete;
  PieWindow& operator=(const PieWindow&) = delete;

 protected:
  virtual void on_menu_open() = 0;
  virtual void handle_key(const std::string& text, const std::string& keysym, int mods) = 0;
  virtual void sync_pointer_selection(double px, double py) = 0;
  virtual void dismiss() = 0;

  virtual void render_page() = 0;
  virtual void on_watch_tick() {}
  virtual void on_collapsed_changed(bool collapsed) { (void)collapsed; }
  virtual void on_window_ready() {}
  virtual bool custom_expanded_title() const { return false; }
  virtual double layer_keyboard_interactivity() const { return 1.0; }

  void init_ui();
  void run_window(const char* title);
  void close_window();
  void schedule(int ms);
  void watch_popups();
  void debug(const std::string& message) const;
  bool center_gesture_active() const;
  bool pie_collapsed() const;
  void set_pie_title(const std::string& title);
  const std::string& pie_title() const;
  void set_collapsed(bool collapsed);

 public:
  bool handle_pointer_press(int x, int y, int mods);
  bool handle_pointer_motion(int x, int y, int mods);
  bool handle_pointer_release(int x, int y, int mods);
  bool handle_pointer_cancel(int mods);
  void update_pointer_cursor(int x, int y);

  PieOptions options_;
  BKNode* root_ = nullptr;
  BKContext* ctx_ = nullptr;
  BKWindow* win_ = nullptr;
  int anchor_x_ = 0;
  int anchor_y_ = 0;
  int menu_x_ = 0;
  int menu_y_ = 0;
  int menu_w_ = 640;
  int menu_h_ = 480;
  bool menu_open_ = false;
  bool pending_close_ = false;
  bool closing_ = false;
  bool closed_ = false;

 private:
  static void host_emit_cb(void* data, BKNode* node, int kind, void* ref, double a, double b);
  static void on_timer_cb(void* data, BKWindow* win, int id);
  static int on_close_cb(void* data, BKWindow* win);
  static void on_frame_cb(void* data, BKWindow* win);
  static void on_focus_cb(void* data, BKWindow* win, int active);
  static void custom_draw_cb(void* data, BKNode* node, BuiRaster* raster, const int* rect);

  bool try_open();
  void open_menu(int x, int y, int w, int h);
  void update_center_drag(int x, int y);
  bool pointer_exceeds_drag(int x, int y) const;
  void end_center_gesture();
  void cleanup();
  bool consume_dismiss_signal();
  void install_signal_handler();
  void restore_signal_handler();

  std::string tag_;
  std::string pie_title_;
  bool center_pressed_ = false;
  bool center_drag_moved_ = false;
  bool collapsed_ = false;
  int drag_press_x_ = 0;
  int drag_press_y_ = 0;
  int drag_start_anchor_x_ = 0;
  int drag_start_anchor_y_ = 0;
  BKNode* cursor_pie_ = nullptr;
  int cursor_value_ = -2;
  std::chrono::steady_clock::time_point opened_at_{};
  int last_pointer_x_ = 0;
  int last_pointer_y_ = 0;
  bool had_focus_ = false;
  int schedule_count_ = 0;
  int last_schedule_ms_ = 0;
  struct sigaction prev_sigusr1_{};
  bool sigusr1_installed_ = false;
};

}
