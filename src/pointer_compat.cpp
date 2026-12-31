#include "pointer_compat.hpp"

#include <unordered_map>

#include "pie_window.hpp"

namespace bui_pie {

namespace {

std::unordered_map<BKContext*, PieWindow*>& pointer_windows()
{
  static std::unordered_map<BKContext*, PieWindow*> windows;
  return windows;
}

}

void register_pointer_window(BKContext* ctx, PieWindow* window)
{
  if (ctx && window) {
    pointer_windows()[ctx] = window;
  }
}

void unregister_pointer_window(BKContext* ctx)
{
  auto& windows = pointer_windows();
  auto it = windows.find(ctx);
  if (it != windows.end()) {
    windows.erase(it);
  }
}

PieWindow* find_pointer_window(BKContext* ctx)
{
  auto& windows = pointer_windows();
  auto it = windows.find(ctx);
  return it == windows.end() ? nullptr : it->second;
}

}

extern "C" {

int __real_BK_press(BKContext* ctx, int x, int y, int mods);
int __real_BK_release(BKContext* ctx, int x, int y, int mods);
int __real_BK_motion(BKContext* ctx, int x, int y, int mods);
int __real_BK_cancel(BKContext* ctx, int mods);

int __wrap_BK_press(BKContext* ctx, int x, int y, int mods)
{
  if (bui_pie::PieWindow* window = bui_pie::find_pointer_window(ctx)) {
    if (window->handle_pointer_press(x, y, mods)) {
      window->update_pointer_cursor(x, y);
      __real_BK_motion(ctx, x, y, mods);
      return 1;
    }
  }
  return __real_BK_press(ctx, x, y, mods);
}

int __wrap_BK_release(BKContext* ctx, int x, int y, int mods)
{
  if (bui_pie::PieWindow* window = bui_pie::find_pointer_window(ctx)) {
    if (window->handle_pointer_release(x, y, mods)) {
      window->update_pointer_cursor(x, y);
      __real_BK_motion(ctx, x, y, mods);
      return 1;
    }
  }
  return __real_BK_release(ctx, x, y, mods);
}

int __wrap_BK_motion(BKContext* ctx, int x, int y, int mods)
{
  if (bui_pie::PieWindow* window = bui_pie::find_pointer_window(ctx)) {
    const bool handled = window->handle_pointer_motion(x, y, mods);
    window->update_pointer_cursor(x, y);
    const int result = __real_BK_motion(ctx, x, y, mods);
    return handled ? 1 : result;
  }
  return __real_BK_motion(ctx, x, y, mods);
}

int __wrap_BK_cancel(BKContext* ctx, int mods)
{
  if (bui_pie::PieWindow* window = bui_pie::find_pointer_window(ctx)) {
    if (window->handle_pointer_cancel(mods)) {
      return 1;
    }
  }
  return __real_BK_cancel(ctx, mods);
}

}
