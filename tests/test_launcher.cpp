#include "test_support.hpp"

using namespace bui_pie;
using test::check;
using test::make_app;
using test::open_launcher;
using test::wait_file;

void test_launcher()
{
  {
    Launcher l({make_app("Probe")});
    open_launcher(l);
    check(BK_popup_count(l.ctx_) == 1, "pie popup opened");
    BK_key(l.ctx_, "", "Escape", 0);
    check(l.closed_, "Escape sets closed");
    check(BK_popup_count(l.ctx_) == 0, "Escape closes popup");
  }

  {
    Launcher l({make_app("Probe")});
    l.had_focus_ = true;
    l.on_focus_cb(&l, nullptr, 0);
    check(l.closed_, "focus lost closes launcher");
  }
  {
    Launcher l({make_app("Probe")});
    l.on_focus_cb(&l, nullptr, 0);
    check(!l.closed_, "initial focus-out is ignored");
    l.on_focus_cb(&l, nullptr, 1);
    check(l.had_focus_ && !l.closed_, "focus-in arms launcher");
    l.on_focus_cb(&l, nullptr, 0);
    check(l.closed_, "focus-out after focus-in closes");
  }

  {
    Launcher l({make_app("Probe")});
    l.init_ui();
    l.menu_open_ = true;
    l.watch_popups();
    check(l.closed_, "watch_popups closes when no popup is open");
  }

  {
    std::remove("/tmp/bui-pie-launcher-cpp-probe");
    Launcher l({make_app("Probe")});
    open_launcher(l);
    check(BK_popup_count(l.ctx_) == 1, "root pie open");
    check(l.nav_stack_.size() == 1, "root is the only page");
    BKNode* pie = BK_popup(l.ctx_, 0);
    check(BK_menu_row_count(pie) == 2, "root has category and All Apps");
    check(std::string(BK_menu_row_text(pie, 0)) == "Other", "root starts with category");
    check(std::string(BK_menu_row_text(pie, 1)) == "All Apps", "root ends with All Apps");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.nav_stack_.size() == 2, "category page pushed by Enter");
    pie = BK_popup(l.ctx_, 0);
    check(BK_menu_row_count(pie) == 2, "category page has app and Back");
    check(std::string(BK_menu_row_text(pie, 0)) == "Probe", "category lists app");
    check(std::string(BK_menu_row_text(pie, 1)) == "Back", "category ends with Back");
    BK_key(l.ctx_, "", "Down", 0);
    check(l.selected_row_ == 1, "launcher Down reaches Back");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.nav_stack_.size() == 1, "launcher Back returns to root");
    check(!l.closing_, "Back must not launch or close the launcher");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.nav_stack_.size() == 2, "category reopened with Enter");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.closing_, "selection starts launch/closing");
    check(wait_file("/tmp/bui-pie-launcher-cpp-probe"), "selected app actually launched");
  }

  {
    std::remove("/tmp/bui-pie-launcher-cpp-firefox");
    std::remove("/tmp/bui-pie-launcher-cpp-files");
    std::remove("/tmp/bui-pie-launcher-cpp-terminal");
    Launcher l({make_app("Firefox", "/tmp/bui-pie-launcher-cpp-firefox"),
                make_app("Files", "/tmp/bui-pie-launcher-cpp-files"),
                make_app("Terminal", "/tmp/bui-pie-launcher-cpp-terminal")});
    open_launcher(l);
    BK_key(l.ctx_, "F", "F", 0);
    check(l.query_ == "F" && l.search_matches_.size() == 2,
          "launcher typing filters apps case-insensitively");
    BKNode* pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Files",
          "launcher search keeps sorted order first");
    check(std::string(BK_menu_row_text(pie, 1)) == "Firefox",
          "launcher search keeps sorted order second");
    BK_key(l.ctx_, "ir", "ir", 0);
    check(l.query_ == "Fir" && l.search_matches_.size() == 1,
          "launcher search matches substring");
    pie = BK_popup(l.ctx_, 0);
    check(BK_menu_row_count(pie) == 1, "launcher search narrows visible pie");
    check(std::string(BK_menu_row_text(pie, 0)) == "Firefox",
          "launcher search shows matching app");
    BK_key(l.ctx_, "", "BackSpace", 0);
    check(l.query_ == "Fi" && l.search_matches_.size() == 2,
          "launcher BackSpace edits search query");
    BK_key(l.ctx_, "z", "z", 0);
    check(l.search_matches_.empty(), "launcher search reports no matches");
    pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Nothing found",
          "launcher search shows Nothing found");
    BK_key(l.ctx_, "", "Return", 0);
    check(!l.closing_, "launcher Enter on Nothing found is ignored");
    BK_key(l.ctx_, "", "BackSpace", 0);
    check(l.query_ == "Fi" && l.search_matches_.size() == 2,
          "launcher BackSpace returns to previous matches");
    BK_key(l.ctx_, "u", "u", BK_CTRL);
    check(l.query_.empty() && l.search_matches_.empty(), "launcher Ctrl+U clears search");
    check(l.nav_stack_.size() == 1, "launcher clearing search restores root");
    BK_key(l.ctx_, "fi", "fi", 0);
    BK_key(l.ctx_, "", "Down", 0);
    check(l.selected_row_ == 1, "launcher search Down selects second app");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.closing_, "launcher search Enter launches selected app");
    check(wait_file("/tmp/bui-pie-launcher-cpp-firefox"),
          "launcher search launches highlighted app");
  }

  {
    Launcher l({make_app("Терминал"), make_app("Браузер")});
    open_launcher(l);
    BK_key(l.ctx_, "тЕР", "тЕР", 0);
    check(l.query_ == "тЕР" && l.search_matches_.size() == 1,
          "launcher search filters UTF-8 case-insensitively");
    BKNode* pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Терминал",
          "launcher UTF-8 search shows original name");
    for (int i = 0; i < 3; ++i) {
      BK_key(l.ctx_, "", "BackSpace", 0);
    }
    check(l.query_.empty() && l.search_matches_.empty(),
          "launcher BackSpace removes UTF-8 codepoints");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.nav_stack_.size() == 2, "launcher category opens before searching");
    BK_key(l.ctx_, "p", "p", 0);
    check(!l.query_.empty() && l.nav_stack_.size() == 2,
          "launcher search works from category page");
    BK_key(l.ctx_, "", "BackSpace", 0);
    check(l.query_.empty() && l.nav_stack_.size() == 2,
          "launcher clearing search restores category page");
    BK_key(l.ctx_, "", "BackSpace", 0);
    check(l.nav_stack_.size() == 1, "launcher BackSpace with empty query goes back");
  }

  {
    std::vector<DesktopApp> apps;
    for (int i = 1; i <= 20; ++i) {
      char buf[32];
      std::snprintf(buf, sizeof(buf), "App %02d", i);
      apps.push_back(make_app(buf));
    }
    Launcher l(apps);
    open_launcher(l);
    BK_key(l.ctx_, "app", "app", 0);
    check(l.search_matches_.size() == 21,
          "launcher search matches all pages and All Apps");
    BKNode* pie = BK_popup(l.ctx_, 0);
    check(BK_menu_row_count(pie) == 8, "launcher search page has 8 rows");
    check(std::string(BK_menu_row_text(pie, 0)) == "App 01",
          "launcher search page starts at App 01");
    check(std::string(BK_menu_row_text(pie, 6)) == "App 07",
          "launcher search page ends with App 07");
    check(std::string(BK_menu_row_text(pie, 7)) == "More",
          "launcher search page ends with More");
    BK_key(l.ctx_, "", "End", 0);
    BK_key(l.ctx_, "", "Return", 0);
    check(l.search_top_ == 7 && l.search_history_.size() == 1,
          "launcher search More opens next page");
    check(l.selected_row_ == 0, "launcher search More resets selection");
    pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "App 08",
          "launcher search second page starts at App 08");
    check(std::string(BK_menu_row_text(pie, 5)) == "App 13",
          "launcher search second page has six apps");
    check(std::string(BK_menu_row_text(pie, 6)) == "More",
          "launcher search second page has More");
    check(std::string(BK_menu_row_text(pie, 7)) == "Back",
          "launcher search second page has Back");
    BK_key(l.ctx_, "", "End", 0);
    BK_key(l.ctx_, "", "Return", 0);
    check(l.search_top_ == 0 && l.search_history_.empty(),
          "launcher search Back returns to first page");
    check(l.selected_row_ == 0, "launcher search Back resets selection");
    BK_key(l.ctx_, "", "End", 0);
    BK_key(l.ctx_, "", "Return", 0);
    pie = BK_popup(l.ctx_, 0);
    int rect[4] = {};
    BK_menu_row_rect(pie, 7, rect);
    BK_press(l.ctx_, rect[0] + rect[2] / 2, rect[1] + rect[3] / 2, BK_BUTTON1);
    check(l.search_top_ == 0 && l.search_history_.empty() && !l.closing_,
          "launcher search native click on Back returns to first page");
    BK_key(l.ctx_, "u", "u", BK_CTRL);
    check(l.query_.empty() && l.search_matches_.empty(), "launcher search Ctrl+U after paging");
    pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Other",
          "launcher Ctrl+U restores root categories");
  }

  {
    Launcher l({make_app("Probe")});
    open_launcher(l);
    l.install_signal_handler();
    ::kill(::getpid(), SIGUSR1);
    l.watch_popups();
    check(l.closed_, "SIGUSR1 dismisses launcher through popup watcher");
    l.restore_signal_handler();
  }

  {
    Launcher l({make_app("Probe")});
    open_launcher(l);
    l.install_signal_handler();
    ::kill(::getpid(), SIGUSR1);
    l.on_timer_cb(&l, nullptr, 0);
    check(l.closed_, "SIGUSR1 dismisses launcher through timer");
    l.restore_signal_handler();
  }

  {
    Launcher l({make_app("Probe"), make_app("Tools")});
    open_launcher(l);
    const int sx = l.menu_x_;
    const int sy = l.menu_y_;
    const int visible_rows = BK_menu_row_count(BK_popup(l.ctx_, 0));
    check(visible_rows > 1, "launcher starts with visible branches");
    BK_press(l.ctx_, sx, sy, BK_BUTTON1);
    check(BK_popup_count(l.ctx_) == 1 && !l.closed_ && !l.closing_,
          "launcher center press keeps pie open");
    check(l.selected_row_ == 0 && l.nav_stack_.size() == 1,
          "launcher center press does not select or navigate");
    BK_release(l.ctx_, sx, sy, 0);
    check(BK_popup_count(l.ctx_) == 0 && !l.closed_ && !l.closing_,
          "launcher center click hides branches");
    check(l.pie_collapsed(), "launcher center click enters collapsed mode");
    const int cx = l.menu_x_;
    const int cy = l.menu_y_;
    BK_press(l.ctx_, cx, cy, BK_BUTTON1);
    check(BK_popup_count(l.ctx_) == 0 && !l.closed_ && !l.closing_,
          "launcher collapsed center press stays collapsed");
    BK_release(l.ctx_, cx, cy, 0);
    check(BK_popup_count(l.ctx_) == 1 && !l.closed_ && !l.closing_,
          "launcher second center click keeps pie open");
    check(BK_menu_row_count(BK_popup(l.ctx_, 0)) == visible_rows,
          "launcher second center click shows branches again");
  }

  {
    Launcher l({make_app("Probe")});
    open_launcher(l);
    const int sx = l.menu_x_;
    const int sy = l.menu_y_;
    const int visible_rows = BK_menu_row_count(BK_popup(l.ctx_, 0));
    BK_press(l.ctx_, sx, sy, BK_BUTTON1);
    BK_motion(l.ctx_, sx + 30, sy + 20, BK_BUTTON1);
    check(l.menu_x_ == sx + 30 && l.menu_y_ == sy + 20,
          "launcher center drag moves pie");
    check(l.selected_row_ == 0 && l.nav_stack_.size() == 1 && !l.closed_ && !l.closing_,
          "launcher center drag does not select or close");
    BK_release(l.ctx_, sx + 30, sy + 20, 0);
    check(BK_popup_count(l.ctx_) == 1 && !l.closed_ && !l.closing_,
          "launcher center release keeps pie open");
    check(BK_menu_row_count(BK_popup(l.ctx_, 0)) == visible_rows,
          "launcher center drag keeps branches visible");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.nav_stack_.size() == 2, "launcher remains usable after center drag");
  }

  {
    Launcher l({make_app("Terminal"), make_app("Firefox"), make_app("Files")});
    open_launcher(l);
    BK_key(l.ctx_, "TERM", "TERM", 0);
    check(l.query_ == "TERM" && l.search_matches_.size() == 2,
          "launcher search matches categories and apps case-insensitively");
    BKNode* pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Terminals",
          "launcher category match appears first");
    check(std::string(BK_menu_row_text(pie, 1)) == "Terminal",
          "launcher app match follows category match");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.query_.empty() && l.search_matches_.empty(),
          "launcher selecting a category clears search");
    check(l.nav_stack_.size() == 2 &&
              l.nav_stack_.back().kind == Launcher::PageState::Kind::Category,
          "launcher opens category from search");
    pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Terminal",
          "launcher category from search lists its apps");
    BK_key(l.ctx_, "", "BackSpace", 0);
    check(l.nav_stack_.size() == 1, "launcher BackSpace returns to root after category");
    BK_key(l.ctx_, "all", "all", 0);
    check(l.search_matches_.size() == 1, "launcher search matches All Apps item");
    pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "All Apps",
          "launcher search shows All Apps item");
    BK_key(l.ctx_, "", "Return", 0);
    check(l.query_.empty() && l.nav_stack_.size() == 2 &&
              l.nav_stack_.back().kind == Launcher::PageState::Kind::AllApps,
          "launcher opens All Apps from search");
    pie = BK_popup(l.ctx_, 0);
    check(std::string(BK_menu_row_text(pie, 0)) == "Files",
          "launcher All Apps from search lists all applications");
  }
}
