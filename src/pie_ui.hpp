#pragma once

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

#include "BUI_kit.h"

namespace bui_pie {

inline constexpr double kPointerGraceSeconds = 0.18;
inline constexpr double kSizeGraceSeconds = 1.0;
inline constexpr int kPopupWatchMs = 50;
inline constexpr size_t kMaxPieItems = 8;
inline constexpr size_t kMaxDisplayCodepoints = 52;
inline constexpr size_t kMaxTitleCodepoints = 32;
inline constexpr float kDirectionThreshold = 0.70710678f;

struct HostKeyEvent {
  std::string text;
  std::string keysym;
};

enum class PieKeyAction {
  None,
  Dismiss,
  ClearQuery,
  Accept,
  Previous,
  Next,
  PagePrevious,
  PageNext,
  First,
  Last,
  Backspace,
  Text,
};

struct PieKeyEvent {
  PieKeyAction action = PieKeyAction::None;
  std::string text;
};

struct PieOpenDecision {
  enum class Status { Wait, Open, Closed };
  Status status = Status::Wait;
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  bool fallback_size = false;
};

struct PiePoint {
  int x = 0;
  int y = 0;
};

struct PiePageSlice {
  size_t shown = 0;
  size_t next_offset = 0;
  bool overflow = false;
};

void pie_apply_theme(const std::string& theme);
HostKeyEvent parse_host_key_event(const void* ref);
PieKeyEvent decode_pie_key(const std::string& text, const std::string& keysym, int mods);
int pie_icon_id(const std::string& name);
std::string pie_display_text(const std::string& text, size_t max_codepoints);
std::string pie_search_title(const std::string& query, size_t page_start);
void pie_direction_vector(size_t slot, float* dx, float* dy);
void pie_center_point(int x, int y, int w, int h, float* cx, float* cy);
void pie_highlight_slot(BKContext* ctx, int x, int y, int w, int h, size_t slot);
bool pie_pointer_slot(double px,
                      double py,
                      int x,
                      int y,
                      int w,
                      int h,
                      size_t count,
                      size_t* slot);
bool pie_pointer_in_center(double px, double py, int x, int y, int w, int h);
PiePageSlice pie_page_slice(size_t total, size_t offset, bool has_back);
size_t pie_move_index(size_t current, int delta, size_t count);
size_t pie_clamp_index(size_t index, size_t count);
PieOpenDecision pie_decide_open(BKWindow* win,
                                bool center,
                                std::chrono::steady_clock::time_point opened_at);
PiePoint pie_fit_center(int anchor_x,
                        int anchor_y,
                        int w,
                        int h,
                        const std::vector<BKMenuSpec>& items,
                        const std::string& title);
PiePoint pie_fit_collapsed_center(int anchor_x,
                                  int anchor_y,
                                  int w,
                                  int h,
                                  const std::string& title);
void pie_draw_title(BuiRaster* raster, int x, int y, const std::string& title);
void pie_draw_collapsed(BuiRaster* raster,
                        int x,
                        int y,
                        const std::string& title,
                        int pointer_x,
                        int pointer_y);

}
