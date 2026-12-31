#include "test_support.hpp"

using namespace bui_pie;
using test::check;
using test::open_chooser;
using test::open_launcher;
using test::pie_rows_inside;

void test_boundaries()
{
  const std::string long_name =
      "Very Long Application Or Window Title For Edge Clamping 1234567890";
  const int w = 1280;
  const int h = 800;

  {
    Chooser c({"Monitor: eDP-1"});
    open_chooser(c, 500, 300, w, h);
    check(c.menu_x_ == 500 && c.menu_y_ == 300,
          "pie keeps pointer anchor when it fits");
  }
  {
    Chooser c({long_name, long_name});
    open_chooser(c, 0, 400, w, h);
    check(c.menu_x_ > 0, "chooser shifts right from left edge for long labels");
    check(pie_rows_inside(c.ctx_, w, h), "chooser rows stay inside left edge");
    c.selected_row_ = 1;
    c.sync_pointer_selection(0, c.menu_y_);
    check(c.selected_row_ == 0, "pointer direction uses the fitted pie center");
  }
  {
    Chooser c({long_name, long_name});
    open_chooser(c, w - 1, 400, w, h);
    check(c.menu_x_ < w - 1, "chooser shifts left from right edge for long labels");
    check(pie_rows_inside(c.ctx_, w, h), "chooser rows stay inside right edge");
  }
  {
    Chooser c({long_name, long_name, long_name, long_name, long_name});
    open_chooser(c, 640, 0, w, h);
    check(c.menu_y_ > 0, "pie shifts down from top edge");
    check(pie_rows_inside(c.ctx_, w, h), "chooser rows stay inside top edge");
  }
  {
    Chooser c({long_name, long_name, long_name, long_name, long_name});
    open_chooser(c, 640, h - 1, w, h);
    check(c.menu_y_ < h - 1, "pie shifts up from bottom edge");
    check(pie_rows_inside(c.ctx_, w, h), "chooser rows stay inside bottom edge");
  }
  {
    std::vector<std::string> lines;
    for (int i = 1; i <= 7; ++i) {
      lines.push_back("Source " + std::to_string(i));
    }
    lines.push_back(long_name);
    lines.push_back("Tail");
    Chooser c(lines);
    open_chooser(c, 0, 400, w, h);
    const int first_x = c.menu_x_;
    check(pie_rows_inside(c.ctx_, w, h), "chooser first page fits left edge");
    BK_key(c.ctx_, "", "End", 0);
    BK_key(c.ctx_, "", "Return", 0);
    check(c.top_ == 7, "chooser More opens the long-label page");
    check(c.menu_x_ > first_x, "chooser refits the center for a new page");
    check(pie_rows_inside(c.ctx_, w, h), "chooser second page fits left edge");
  }
  {
    Launcher l({test::make_app(long_name)});
    open_launcher(l, 0, 400, w, h);
    const int root_x = l.menu_x_;
    check(pie_rows_inside(l.ctx_, w, h), "launcher root fits left edge");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.nav_stack_.size() == 2, "launcher opens category for boundary test");
    check(l.menu_x_ > root_x, "launcher refits the center for a long app label");
    check(pie_rows_inside(l.ctx_, w, h), "launcher long app row fits left edge");
  }
  {
    Chooser c({long_name, "Short"});
    open_chooser(c, 500, 300, w, h);
    BK_press(c.ctx_, c.menu_x_, c.menu_y_, BK_BUTTON1);
    BK_motion(c.ctx_, w + 500, h + 500, BK_BUTTON1);
    check(c.menu_x_ < w && c.menu_y_ < h, "dragged pie center clamps to output");
    check(pie_rows_inside(c.ctx_, w, h), "long-label dragged pie stays inside output");
    BK_release(c.ctx_, w + 500, h + 500, 0);
    check(BK_popup_count(c.ctx_) == 1 && !c.closed_,
          "clamped drag release keeps pie open");
  }
  {
    Chooser c({long_name, "Short"});
    open_chooser(c, 640, 400, w, h);
    const int expanded_x = c.menu_x_;
    const int expanded_y = c.menu_y_;
    BK_press(c.ctx_, c.menu_x_, c.menu_y_, BK_BUTTON1);
    BK_release(c.ctx_, c.menu_x_, c.menu_y_, 0);
    check(c.pie_collapsed() && BK_popup_count(c.ctx_) == 0,
          "chooser collapsed before edge drag");
    BK_press(c.ctx_, c.menu_x_, c.menu_y_, BK_BUTTON1);
    BK_motion(c.ctx_, 0, 0, BK_BUTTON1);
    check(c.menu_x_ < expanded_x && c.menu_y_ < expanded_y,
          "collapsed pie center moves closer to the edge than branches allow");
    check(c.menu_x_ <= 100 && c.menu_y_ <= 100,
          "collapsed pie center fits close to the output corner");
    BK_release(c.ctx_, 0, 0, 0);
    check(c.pie_collapsed() && BK_popup_count(c.ctx_) == 0,
          "collapsed edge drag keeps branches hidden");
    const int collapsed_x = c.menu_x_;
    const int collapsed_y = c.menu_y_;
    BuiRaster* raster = BUI_raster_create(w, h);
    BUI_raster_set_alpha(raster, 1);
    BK_render(c.ctx_, raster, w, h, 1);
    const uint32_t* pixels = BUI_raster_pixels(raster);
    check((pixels[c.menu_y_ * w + c.menu_x_ + 15] & 0xff000000u) != 0,
          "collapsed center ring renders near the output edge");
    check((pixels[c.menu_y_ * w + c.menu_x_ + 60] & 0xff000000u) == 0,
          "collapsed center render clears the surrounding overlay");
    BUI_raster_free(raster);
    BK_press(c.ctx_, c.menu_x_, c.menu_y_, BK_BUTTON1);
    BK_release(c.ctx_, c.menu_x_, c.menu_y_, 0);
    check(BK_menu_row_count(BK_popup(c.ctx_, 0)) == 2,
          "expanding after edge drag restores branches");
    check(c.menu_x_ > collapsed_x && c.menu_y_ > collapsed_y,
          "expanding pushes the pie inward so branches fit");
    check(pie_rows_inside(c.ctx_, w, h),
          "branches pushed inward from the edge stay inside output");
    BK_press(c.ctx_, c.menu_x_, c.menu_y_, BK_BUTTON1);
    BK_release(c.ctx_, c.menu_x_, c.menu_y_, 0);
    check(c.pie_collapsed() && BK_popup_count(c.ctx_) == 0,
          "collapsing again hides branches");
    BK_press(c.ctx_, c.menu_x_, c.menu_y_, BK_BUTTON1);
    BK_motion(c.ctx_, w + 500, h + 500, BK_BUTTON1);
    BK_release(c.ctx_, w + 500, h + 500, 0);
    check(c.menu_x_ > w - 100 && c.menu_y_ > h - 100,
          "collapsed pie center moves close to bottom-right edges");
    check(c.menu_y_ >= h - 30 && c.menu_y_ <= h - 15,
          "collapsed ring stays inside the bottom edge");
    BK_press(c.ctx_, c.menu_x_, c.menu_y_, BK_BUTTON1);
    BK_release(c.ctx_, c.menu_x_, c.menu_y_, 0);
    check(pie_rows_inside(c.ctx_, w, h),
          "expanding from bottom-right keeps branches inside output");
  }
  pie_apply_theme("light");
  {
    Chooser c({"Short", "Other"});
    open_chooser(c, 500, 300, w, h);
    BuiRaster* raster = BUI_raster_create(w, h);
    BUI_raster_set_alpha(raster, 1);
    BK_render(c.ctx_, raster, w, h, 1);
    BKNode* pie = BK_popup(c.ctx_, 0);
    int rect[4] = {};
    BK_menu_row_rect(pie, 0, rect);
    const uint32_t* pixels = BUI_raster_pixels(raster);
    const int px = rect[0] + rect[2] / 2;
    const int py = rect[1] + 3;
    const uint32_t pixel = pixels[py * w + px];
    check(((pixel >> 16) & 0xffu) > 150 && ((pixel >> 8) & 0xffu) > 150 &&
              (pixel & 0xffu) > 150,
          "light theme branches render light pixels");
    BUI_raster_free(raster);
  }
  pie_apply_theme("dark");
  BK_set_scale(1.5f);
  {
    Chooser c({long_name, "Short"});
    open_chooser(c, 0, 600, w, h);
    check(pie_rows_inside(c.ctx_, w, h), "chooser rows fit left edge at scaled UI");
  }
  BK_set_scale(1.0f);
}
