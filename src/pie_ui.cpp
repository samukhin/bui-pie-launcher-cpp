#include "pie_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "catalog.hpp"
#include "text_util.hpp"

namespace bui_pie {

void pie_apply_theme(const std::string& theme)
{
  BK_set_theme(theme.c_str());
  if (std::strcmp(BK_theme_mode(), "light") != 0) {
    return;
  }
  float background[4] = {};
  float border[4] = {};
  float border_sel[4] = {};
  float background_sel[4] = {};
  float text[4] = {};
  BK_theme_color("button.background", background);
  BK_theme_color("button.border", border);
  BK_theme_color("button.border.selected", border_sel);
  BK_theme_color("button.background.selected", background_sel);
  BK_theme_color("button.text", text);
  const float fill[4] = {0xb3 / 255.0f, 0xb3 / 255.0f, 0xb3 / 255.0f, 1.0f};
  BK_theme_set_color("pie_menu.background", background);
  BK_theme_set_color("pie_menu.background.selected", background_sel);
  BK_theme_set_color("pie_menu.fill", fill);
  BK_theme_set_color("pie_menu.border", border);
  BK_theme_set_color("pie_menu.border.selected", border_sel);
  BK_theme_set_color("pie_menu.text", text);
  BK_theme_set_color("pie_menu.text.selected", text);
}

HostKeyEvent parse_host_key_event(const void* ref)
{
  HostKeyEvent event;
  if (!ref) {
    return event;
  }
  const char* raw = static_cast<const char*>(ref);
  const char* tab = std::strchr(raw, '\t');
  if (tab) {
    event.text.assign(raw, tab);
    event.keysym = tab + 1;
  }
  else {
    event.text = raw;
  }
  return event;
}

PieKeyEvent decode_pie_key(const std::string& text, const std::string& keysym, int mods)
{
  const bool ctrl = (mods & BK_CTRL) != 0;
  const bool alt = (mods & BK_ALT) != 0;
  auto any_key = [&](std::initializer_list<const char*> names) {
    for (const char* name : names) {
      if (keysym == name) {
        return true;
      }
    }
    return false;
  };

  if (any_key({"Escape", "Esc"})) {
    return {PieKeyAction::Dismiss, {}};
  }
  if ((ctrl && any_key({"c", "C"})) || text == "\x03") {
    return {PieKeyAction::Dismiss, {}};
  }
  if ((ctrl && any_key({"u", "U"})) || text == "\x15") {
    return {PieKeyAction::ClearQuery, {}};
  }
  if (!alt && any_key({"Return", "KP_Enter", "ISO_Enter"})) {
    return {PieKeyAction::Accept, {}};
  }
  if (!ctrl && !alt && any_key({"Up", "KP_Up", "Left", "KP_Left"})) {
    return {PieKeyAction::Previous, {}};
  }
  if (!ctrl && !alt && any_key({"Down", "KP_Down", "Right", "KP_Right"})) {
    return {PieKeyAction::Next, {}};
  }
  if (!ctrl && !alt && any_key({"Prior", "Page_Up", "PageUp"})) {
    return {PieKeyAction::PagePrevious, {}};
  }
  if (!ctrl && !alt && any_key({"Next", "Page_Down", "PageDown"})) {
    return {PieKeyAction::PageNext, {}};
  }
  if (!ctrl && !alt && any_key({"Home"})) {
    return {PieKeyAction::First, {}};
  }
  if (!ctrl && !alt && any_key({"End"})) {
    return {PieKeyAction::Last, {}};
  }
  if (!ctrl && !alt && any_key({"BackSpace", "Backspace"})) {
    return {PieKeyAction::Backspace, {}};
  }
  if (ctrl || alt) {
    return {};
  }
  if (is_printable_text(text)) {
    return {PieKeyAction::Text, text};
  }
  return {};
}

int pie_icon_id(const std::string& name)
{
  return BK_icon_id(mono_icon(name).c_str());
}

std::string pie_display_text(const std::string& text, size_t max_codepoints)
{
  return truncate_utf8(strip_controls(text), max_codepoints);
}

std::string pie_search_title(const std::string& query, size_t page_start)
{
  std::string title;
  if (query.empty()) {
    title = "Search";
  }
  else {
    title = "Search: " + truncate_utf8(strip_controls(query), kMaxTitleCodepoints);
  }
  if (page_start > 0) {
    title += " (" + std::to_string(page_start + 1) + "+)";
  }
  return title;
}

void pie_direction_vector(size_t slot, float* dx, float* dy)
{
  static const float kDirections[8][2] = {
      {-1.0f, 0.0f},
      {1.0f, 0.0f},
      {0.0f, 1.0f},
      {0.0f, -1.0f},
      {-0.70710678f, -0.70710678f},
      {0.70710678f, -0.70710678f},
      {-0.70710678f, 0.70710678f},
      {0.70710678f, 0.70710678f},
  };
  const size_t index = slot % 8;
  *dx = kDirections[index][0];
  *dy = kDirections[index][1];
}

void pie_center_point(int x, int y, int w, int h, float* cx, float* cy)
{
  const float scale = BK_scale();
  const float radius = 100.0f * scale;
  const float unit = static_cast<float>(BK_unit());
  const float margin_x = radius + 6.0f * unit;
  const float margin_y = radius + 2.5f * unit;
  *cx = std::max(margin_x,
                 std::min(static_cast<float>(w) - margin_x, static_cast<float>(x)));
  *cy = std::max(margin_y,
                 std::min(static_cast<float>(h) - margin_y, static_cast<float>(y)));
}

void pie_highlight_slot(BKContext* ctx, int x, int y, int w, int h, size_t slot)
{
  (void)w;
  (void)h;
  if (!ctx) {
    return;
  }
  const float cx = static_cast<float>(x);
  const float cy = static_cast<float>(y);
  float dx = 0.0f;
  float dy = 0.0f;
  pie_direction_vector(slot, &dx, &dy);
  const float reach = 70.0f * BK_scale();
  const int px = static_cast<int>(std::lround(cx + dx * reach));
  const int py = static_cast<int>(std::lround(cy + dy * reach));
  BK_motion(ctx, px, py, 0);
}

bool pie_pointer_in_center(double px, double py, int x, int y, int w, int h)
{
  (void)w;
  (void)h;
  const float dx = static_cast<float>(px) - static_cast<float>(x);
  const float dy = static_cast<float>(py) - static_cast<float>(y);
  return std::hypot(dx, dy) < 12.0f * BK_scale();
}

bool pie_pointer_slot(double px,
                      double py,
                      int x,
                      int y,
                      int w,
                      int h,
                      size_t count,
                      size_t* slot)
{
  if (!slot || count == 0) {
    return false;
  }
  if (pie_pointer_in_center(px, py, x, y, w, h)) {
    return false;
  }
  const float cx = static_cast<float>(x);
  const float cy = static_cast<float>(y);
  const float dx = static_cast<float>(px) - cx;
  const float dy = static_cast<float>(py) - cy;
  const float len = std::hypot(dx, dy);
  size_t best_slot = 0;
  float best_dot = -2.0f;
  for (size_t candidate = 0; candidate < count && candidate < kMaxPieItems; ++candidate) {
    float vx = 0.0f;
    float vy = 0.0f;
    pie_direction_vector(candidate, &vx, &vy);
    const float dot = (dx * vx + dy * vy) / len;
    if (dot > best_dot) {
      best_dot = dot;
      best_slot = candidate;
    }
  }
  if (best_dot < kDirectionThreshold) {
    return false;
  }
  *slot = best_slot;
  return true;
}

PiePageSlice pie_page_slice(size_t total, size_t offset, bool has_back)
{
  PiePageSlice slice;
  const size_t available = kMaxPieItems - (has_back ? 1 : 0);
  const size_t remaining = total > offset ? total - offset : 0;
  slice.overflow = remaining > available;
  slice.shown = slice.overflow ? available - 1 : remaining;
  slice.next_offset = offset + slice.shown;
  return slice;
}

size_t pie_move_index(size_t current, int delta, size_t count)
{
  if (count == 0) {
    return 0;
  }
  const long next = std::max(
      0L,
      std::min(static_cast<long>(count) - 1,
               static_cast<long>(current) + static_cast<long>(delta)));
  return static_cast<size_t>(next);
}

size_t pie_clamp_index(size_t index, size_t count)
{
  if (count == 0) {
    return 0;
  }
  return std::min(index, count - 1);
}

PieOpenDecision pie_decide_open(BKWindow* win,
                                bool center,
                                std::chrono::steady_clock::time_point opened_at)
{
  PieOpenDecision decision;
  if (!win || !BK_window_is_open(win)) {
    decision.status = PieOpenDecision::Status::Closed;
    return decision;
  }
  const double elapsed =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - opened_at).count();
  int w = 0;
  int h = 0;
  BK_window_get_size(win, &w, &h);
  const bool ready = w > 1 && h > 1;

  double px = 0.0;
  double py = 0.0;
  bool pointer_ok = false;
  if (!center) {
    pointer_ok = BK_window_wm_get(win, "pointer", &px, &py) != 0;
  }

  if (!ready && elapsed < kSizeGraceSeconds) {
    return decision;
  }
  if (!center && !pointer_ok && elapsed < kPointerGraceSeconds) {
    return decision;
  }

  if (!ready) {
    decision.fallback_size = true;
    w = 1280;
    h = 800;
  }

  int x = 0;
  int y = 0;
  if (center || !pointer_ok) {
    x = w / 2;
    y = h / 2;
  }
  else {
    x = static_cast<int>(std::llround(px));
    y = static_cast<int>(std::llround(py));
    x = std::max(0, std::min(w - 1, x));
    y = std::max(0, std::min(h - 1, y));
  }

  decision.status = PieOpenDecision::Status::Open;
  decision.x = x;
  decision.y = y;
  decision.w = w;
  decision.h = h;
  return decision;
}

PiePoint pie_fit_center(int anchor_x,
                        int anchor_y,
                        int w,
                        int h,
                        const std::vector<BKMenuSpec>& items,
                        const std::string& title)
{
  const float scale = BK_scale();
  const float unit = static_cast<float>(BK_unit());
  const float radius = 100.0f * scale;
  const float item_h = 1.5f * unit;
  const float pad2 = 2.0f * std::floor(0.4f * unit + 0.5f);
  const float icon_size = std::floor(0.8f * unit + 0.5f);
  float min_x = 0.0f;
  float max_x = 0.0f;
  float min_y = 0.0f;
  float max_y = 0.0f;
  for (size_t i = 0; i < items.size() && i < kMaxPieItems; ++i) {
    const char* text = items[i].text ? items[i].text : "";
    const float text_w = BK_text_width(text, -1);
    float item_w = text_w + pad2 + (items[i].icon ? icon_size + 0.3f * unit : 0.0f);
    item_w = std::max(item_w, 3.0f * unit) + 1.5f * unit;
    float dx = 0.0f;
    float dy = 0.0f;
    pie_direction_vector(i, &dx, &dy);
    const float fx = dx > 0.01f ? 0.0f : (dx < -0.01f ? -1.0f : -0.5f);
    const float left = dx * radius + fx * item_w;
    const float right = left + item_w;
    const float vy = -dy;
    const float fy = vy > 0.99f ? 0.0f : (vy < -0.99f ? -1.0f : -0.5f);
    const float top = dy * radius - (fy + 1.0f) * item_h;
    const float bottom = top + item_h;
    min_x = std::min(min_x, left);
    max_x = std::max(max_x, right);
    min_y = std::min(min_y, top);
    max_y = std::max(max_y, bottom);
  }
  if (!title.empty()) {
    const float title_w = BK_text_width(title.c_str(), -1) + pad2;
    min_x = std::min(min_x, -0.5f * title_w);
    max_x = std::max(max_x, 0.5f * title_w);
  }
  const float base_x = radius + 6.0f * unit;
  const float base_y = radius + 2.5f * unit;
  const float lo_x = std::max(base_x, -min_x);
  const float hi_x = std::min(static_cast<float>(w) - base_x,
                              static_cast<float>(w) - max_x);
  const float lo_y = std::max(base_y, -min_y);
  const float hi_y = std::min(static_cast<float>(h) - base_y,
                              static_cast<float>(h) - max_y);
  auto clamp_axis = [](int anchor, float lo, float hi, float base, int limit) {
    if (lo > hi) {
      const float centered = static_cast<float>(limit) * 0.5f;
      const float upper = static_cast<float>(limit) - base;
      return static_cast<int>(std::lround(std::max(base, std::min(upper, centered))));
    }
    return static_cast<int>(std::lround(
        std::max(lo, std::min(hi, static_cast<float>(anchor)))));
  };
  return {clamp_axis(anchor_x, lo_x, hi_x, base_x, w),
          clamp_axis(anchor_y, lo_y, hi_y, base_y, h)};
}

static float collapsed_ring_inner()
{
  return 12.0f * BK_scale();
}

static float collapsed_ring_outer()
{
  return 19.0f * BK_scale();
}

static float collapsed_edge_pad()
{
  return 1.0f * BK_scale();
}

static float collapsed_title_pad()
{
  return 2.0f * std::floor(0.4f * static_cast<float>(BK_unit()) + 0.5f);
}

static float collapsed_title_offset()
{
  return 21.0f * BK_scale() + static_cast<float>(BK_unit());
}

PiePoint pie_fit_collapsed_center(int anchor_x,
                                  int anchor_y,
                                  int w,
                                  int h,
                                  const std::string& title)
{
  const float pad = collapsed_edge_pad();
  const float ring = collapsed_ring_outer() + pad;
  float title_half = 0.0f;
  if (!title.empty()) {
    title_half =
        (BK_text_width(title.c_str(), -1) + collapsed_title_pad()) * 0.5f + pad;
  }
  const float margin_x = std::max(ring, title_half);
  const float top = std::max(ring, collapsed_title_offset() + pad);
  const float bottom = ring;
  auto clamp_axis = [](int anchor, float lo, float hi, int limit) {
    if (lo > hi) {
      return limit / 2;
    }
    return static_cast<int>(
        std::lround(std::max(lo, std::min(hi, static_cast<float>(anchor)))));
  };
  return {clamp_axis(anchor_x, margin_x, static_cast<float>(w) - margin_x, w),
          clamp_axis(anchor_y, top, static_cast<float>(h) - bottom, h)};
}

static void draw_title_panel(BuiRaster* raster,
                             float cx,
                             float cy,
                             const std::string& title)
{
  if (!raster || title.empty()) {
    return;
  }
  const float tw = BK_text_width(title.c_str(), -1) + collapsed_title_pad();
  const float th = static_cast<float>(BK_unit());
  float rect[4] = {cx - tw * 0.5f, cy - collapsed_title_offset(), tw, th};
  BKWidgetDraw back{};
  back.kind = BK_WIDGET_MENU_BACK;
  back.corners = BK_CORNERS_ALL;
  for (int i = 0; i < 4; ++i) {
    back.rect[i] = rect[i];
  }
  BK_draw_widget(raster, &back);
  BKWidgetDraw label{};
  label.kind = BK_WIDGET_LABEL;
  label.corners = BK_CORNERS_ALL;
  label.align = 1;
  for (int i = 0; i < 4; ++i) {
    label.rect[i] = rect[i];
  }
  BK_theme_color("popup.text", label.color);
  label.text = title.c_str();
  BK_draw_widget(raster, &label);
}

void pie_draw_title(BuiRaster* raster, int x, int y, const std::string& title)
{
  draw_title_panel(raster, static_cast<float>(x), static_cast<float>(y), title);
}

void pie_draw_collapsed(BuiRaster* raster,
                        int x,
                        int y,
                        const std::string& title,
                        int pointer_x,
                        int pointer_y)
{
  if (!raster) {
    return;
  }
  const float cx = static_cast<float>(x);
  const float cy = static_cast<float>(y);
  const float r_in = collapsed_ring_inner();
  const float r_out = collapsed_ring_outer();
  float inner[4] = {};
  float inner_sel[4] = {};
  float outline[4] = {};
  BK_theme_color("pie_menu.background", inner);
  BK_theme_color("pie_menu.background.selected", inner_sel);
  BK_theme_color("pie_menu.border", outline);
  BUI_raster_circle(raster, cx, cy, (r_in + r_out) * 0.5f, r_out - r_in, inner);
  const float dx = static_cast<float>(pointer_x) - cx;
  const float dy = cy - static_cast<float>(pointer_y);
  const float len = std::hypot(dx, dy);
  if (len >= r_in && len > 0.0f) {
    const float angle = std::atan2(dy, dx);
    const float range = 3.14159265358979323846f * 0.5f;
    const float start = angle - range * 0.5f;
    const int segments = 40;
    float points[2 * (segments + 1)][2];
    for (int i = 0; i <= segments; ++i) {
      const float a = start + range * static_cast<float>(i) / segments;
      points[i][0] = cx + r_out * std::cos(a);
      points[i][1] = cy - r_out * std::sin(a);
      points[2 * segments + 1 - i][0] = cx + r_in * std::cos(a);
      points[2 * segments + 1 - i][1] = cy - r_in * std::sin(a);
    }
    BUI_raster_polygon(raster, points, 2 * (segments + 1), inner_sel);
  }
  BUI_raster_circle(raster, cx, cy, r_in, 1.0f, outline);
  BUI_raster_circle(raster, cx, cy, r_out, 1.0f, outline);
  draw_title_panel(raster, cx, cy, title);
}

}
