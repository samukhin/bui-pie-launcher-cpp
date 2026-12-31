#include "test_support.hpp"

using namespace bui_pie;
using test::check;
using test::open_chooser;

void test_chooser()
{
  {
    Chooser c({"Monitor: eDP-1", "Window: Firefox", "Window: Terminal"});
    open_chooser(c);
    check(BK_popup_count(c.ctx_) == 1, "chooser opens pie popup");
    BKNode* pie = BK_popup(c.ctx_, 0);
    check(BK_menu_row_count(pie) == 3, "chooser shows all source rows");
    check(std::string(BK_menu_row_text(pie, 0)) == "Monitor: eDP-1",
          "chooser preserves source order");
    BK_key(c.ctx_, "", "Down", 0);
    check(c.selected_row_ == 1, "chooser Down moves selection");
    BK_key(c.ctx_, "", "Return", 0);
    check(c.accepted_ && c.closed_, "chooser Enter accepts selected row");
    check(c.selected_line() == "Window: Firefox", "chooser returns selected source unchanged");
    check(BK_popup_count(c.ctx_) == 0, "chooser accept closes pie");
  }

  {
    Chooser c({"Монитор: eDP-1", "Window: Firefox", "Окно: Терминал"});
    open_chooser(c);
    BK_key(c.ctx_, "МОНИТОР", "", 0);
    check(c.filtered_.size() == 1, "chooser filters UTF-8 case-insensitively");
    BKNode* pie = BK_popup(c.ctx_, 0);
    check(BK_menu_row_count(pie) == 1, "chooser shows one filtered row");
    check(std::string(BK_menu_row_text(pie, 0)) == "Монитор: eDP-1",
          "chooser filtered row text is original");
    for (int i = 0; i < 7; ++i) {
      BK_key(c.ctx_, "", "BackSpace", 0);
    }
    check(c.query_.empty() && c.filtered_.size() == 3, "chooser BackSpace edits UTF-8 query");
    BK_key(c.ctx_, "zzz", "zzz", 0);
    check(c.filtered_.empty(), "chooser reports empty filter");
    pie = BK_popup(c.ctx_, 0);
    check(BK_menu_row_count(pie) == 1, "chooser shows placeholder row");
    check(std::string(BK_menu_row_text(pie, 0)) == "Nothing found",
          "chooser placeholder says Nothing found");
    BK_key(c.ctx_, "", "Return", 0);
    check(!c.closed_ && !c.accepted_, "chooser ignores Enter with no matches");
    BK_key(c.ctx_, "", "Escape", 0);
    check(c.closed_ && !c.accepted_, "chooser Escape cancels");
    check(BK_popup_count(c.ctx_) == 0, "chooser Escape closes pie");
  }

  {
    std::vector<std::string> lines;
    for (int i = 1; i <= 20; ++i) {
      char buf[32];
      std::snprintf(buf, sizeof(buf), "Source %02d", i);
      lines.push_back(buf);
    }
    Chooser c(lines);
    open_chooser(c);
    BKNode* pie = BK_popup(c.ctx_, 0);
    check(BK_menu_row_count(pie) == 8, "chooser shows at most 8 items per page");
    check(std::string(BK_menu_row_text(pie, 0)) == "Source 01", "chooser first page starts at Source 01");
    check(std::string(BK_menu_row_text(pie, 6)) == "Source 07", "chooser first page ends with Source 07");
    check(std::string(BK_menu_row_text(pie, 7)) == "More", "chooser first page ends with More");
    for (int i = 0; i < 7; ++i) {
      BK_key(c.ctx_, "", "Down", 0);
    }
    check(c.selected_row_ == 7, "chooser Down reaches More");
    BK_key(c.ctx_, "", "Return", 0);
    check(c.top_ == 7 && c.page_history_.size() == 1, "chooser Enter activates More");
    check(c.selected_row_ == 0, "chooser More resets row selection");
    pie = BK_popup(c.ctx_, 0);
    check(BK_menu_row_count(pie) == 8, "chooser second page has 8 rows");
    check(std::string(BK_menu_row_text(pie, 0)) == "Source 08", "chooser second page starts at Source 08");
    check(std::string(BK_menu_row_text(pie, 5)) == "Source 13", "chooser second page has 6 sources");
    check(std::string(BK_menu_row_text(pie, 6)) == "More", "chooser second page has More");
    check(std::string(BK_menu_row_text(pie, 7)) == "Back", "chooser second page has Back");
    int rect[4] = {};
    BK_menu_row_rect(pie, 7, rect);
    BK_press(c.ctx_, rect[0] + rect[2] / 2, rect[1] + rect[3] / 2, BK_BUTTON1);
    check(c.top_ == 0 && c.page_history_.empty(), "chooser native click on Back returns to first page");
    check(c.selected_row_ == 0, "chooser Back resets row selection");
    pie = BK_popup(c.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Source 01", "chooser Back restores first page");
    check(std::string(BK_menu_row_text(pie, 7)) == "More", "chooser Back restores More");
    BK_menu_row_rect(pie, 7, rect);
    BK_press(c.ctx_, rect[0] + rect[2] / 2, rect[1] + rect[3] / 2, BK_BUTTON1);
    check(c.top_ == 7 && c.page_history_.size() == 1, "chooser native click on More opens second page");
    BK_key(c.ctx_, "", "End", 0);
    check(c.selected_row_ == 7, "chooser End selects Back");
    BK_key(c.ctx_, "", "Up", 0);
    check(c.selected_row_ == 6, "chooser Up selects More");
    BK_key(c.ctx_, "", "Return", 0);
    check(c.top_ == 13 && c.page_history_.size() == 2, "chooser second More opens third page");
    pie = BK_popup(c.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Source 14", "chooser third page starts at Source 14");
    check(std::string(BK_menu_row_text(pie, 6)) == "Source 20", "chooser third page ends at Source 20");
    check(std::string(BK_menu_row_text(pie, 7)) == "Back", "chooser third page ends with Back");
    BK_key(c.ctx_, "", "End", 0);
    BK_key(c.ctx_, "", "Return", 0);
    check(c.top_ == 7 && c.page_history_.size() == 1, "chooser Back returns to second page");
    BK_key(c.ctx_, "", "End", 0);
    BK_key(c.ctx_, "", "Return", 0);
    check(c.top_ == 0 && c.page_history_.empty(), "chooser Back returns to first page");
    BK_key(c.ctx_, "", "Down", 0);
    BK_key(c.ctx_, "", "Home", 0);
    check(c.selected_row_ == 0, "chooser Home selects first row");
    BK_key(c.ctx_, "", "Down", 0);
    BK_key(c.ctx_, "", "Return", 0);
    check(c.accepted_ && c.selected_line() == "Source 02", "chooser returns second source after paging");
  }

  {
    Chooser c({"Alpha", "Beta"});
    open_chooser(c);
    BKNode* pie = BK_popup(c.ctx_, 0);
    int rect[4] = {};
    BK_menu_row_rect(pie, 1, rect);
    const int x = rect[0] + rect[2] / 2;
    const int y = rect[1] + rect[3] / 2;
    BK_press(c.ctx_, x, y, BK_BUTTON1);
    check(c.accepted_ && c.closed_, "chooser native pie click accepts item");
    check(c.selected_line() == "Beta", "chooser native pie click picks matching row");
  }

  {
    Chooser c({"Alpha", "Beta"});
    open_chooser(c);
    BK_press(c.ctx_, 320, 240, BK_BUTTON1);
    check(BK_popup_count(c.ctx_) == 1, "chooser center press keeps pie open");
    check(!c.closed_ && !c.accepted_, "chooser center press does not close or accept");
    BK_release(c.ctx_, 320, 240, 0);
    c.watch_popups();
    check(BK_popup_count(c.ctx_) == 0, "chooser center click hides branches");
    check(c.pie_collapsed() && !c.closed_ && !c.accepted_,
          "chooser center click does not cancel");
    BK_press(c.ctx_, 320, 240, BK_BUTTON1);
    check(BK_popup_count(c.ctx_) == 0 && !c.closed_ && !c.accepted_,
          "chooser collapsed center press stays collapsed");
    BK_release(c.ctx_, 320, 240, 0);
    c.watch_popups();
    check(BK_popup_count(c.ctx_) == 1 && !c.closed_ && !c.accepted_,
          "chooser second center click keeps pie open");
    check(BK_menu_row_count(BK_popup(c.ctx_, 0)) == 2,
          "chooser second center click shows branches again");
  }

  {
    Chooser c({"Alpha", "Beta"});
    open_chooser(c);
    const int sx = c.menu_x_;
    const int sy = c.menu_y_;
    c.selected_row_ = 1;
    BK_press(c.ctx_, sx, sy, BK_BUTTON1);
    BK_motion(c.ctx_, sx + 40, sy + 25, BK_BUTTON1);
    check(c.menu_x_ == sx + 40 && c.menu_y_ == sy + 25,
          "chooser center drag moves pie");
    check(c.selected_row_ == 1, "chooser center drag does not change selection");
    check(BK_popup_count(c.ctx_) == 1 && !c.closed_ && !c.accepted_,
          "chooser center drag keeps pie open");
    BK_motion(c.ctx_, sx + 4000, sy + 4000, BK_BUTTON1);
    check(c.menu_x_ <= c.menu_w_ && c.menu_y_ <= c.menu_h_,
          "chooser center drag clamps to the output");
    check(test::pie_rows_inside(c.ctx_, c.menu_w_, c.menu_h_),
          "chooser dragged pie stays inside output");
    BK_motion(c.ctx_, sx + 40, sy + 25, BK_BUTTON1);
    check(c.menu_x_ == sx + 40 && c.menu_y_ == sy + 25,
          "chooser center drag reverses without accumulating clamp");
    BK_release(c.ctx_, sx + 40, sy + 25, 0);
    check(BK_popup_count(c.ctx_) == 1 && !c.closed_ && !c.accepted_,
          "chooser center drag release keeps pie open");
    check(BK_menu_row_count(BK_popup(c.ctx_, 0)) == 2,
          "chooser center drag keeps branches visible");
  }

  {
    Chooser c({"Alpha", "Beta"});
    open_chooser(c);
    c.sync_pointer_selection(390, 240);
    check(c.selected_row_ == 1, "chooser pointer sync selects east item");
    c.sync_pointer_selection(320, 240);
    check(c.selected_row_ == 1, "chooser pointer sync keeps selection in dead zone");
  }

  {
    Chooser c({"Alpha"});
    open_chooser(c);
    c.install_signal_handler();
    ::kill(::getpid(), SIGUSR1);
    c.watch_popups();
    check(c.closed_ && !c.accepted_, "SIGUSR1 cancels chooser");
    c.restore_signal_handler();
  }

  {
    const pid_t child = test::spawn_named_child("bui-pie-launcher");
    check(child > 0, "launcher probe child started");
    if (child > 0) {
      check(handle_instance_conflict(true, std::to_string(static_cast<long>(child)), false) == 1,
            "chooser lock conflict exits with code 1");
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      check(::kill(child, 0) == 0, "chooser lock conflict does not signal running instance");
      check(handle_instance_conflict(false, std::to_string(static_cast<long>(child)), false) == 0,
            "launcher lock conflict exits with code 0");
      check(test::wait_child_success(child), "launcher lock conflict signals running instance");
    }
  }

  {
    Chooser c({"Alpha"});
    c.had_focus_ = false;
    c.on_focus_cb(&c, nullptr, 0);
    check(!c.closed_, "chooser ignores initial focus-out");
    c.on_focus_cb(&c, nullptr, 1);
    check(c.had_focus_ && !c.closed_, "chooser focus-in arms focus watcher");
    c.on_focus_cb(&c, nullptr, 0);
    check(c.closed_ && !c.accepted_, "chooser focus-out cancels");
  }
}
