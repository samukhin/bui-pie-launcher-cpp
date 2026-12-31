#pragma once

#include <deque>
#include <string>
#include <vector>

#include "catalog.hpp"
#include "desktop.hpp"
#include "pie_window.hpp"

namespace bui_pie {

using LauncherOptions = PieOptions;

class Launcher : public PieWindow {
 public:
  Launcher(std::vector<DesktopApp> apps, LauncherOptions options = {},
           std::string tag = {});

  void run();

 protected:
  enum class PickKind {
    App,
    Category,
    AllApps,
    Back,
    More,
    SearchMore,
    SearchBack,
    IndicatorTheme,
    IndicatorLauncher,
    IndicatorRestart,
    None,
  };
  struct PickData {
    Launcher* launcher = nullptr;
    PickKind kind = PickKind::None;
    DesktopApp app;
    size_t category_index = 0;
    size_t offset = 0;
  };

  struct PageState {
    enum class Kind { Root, Category, AllApps } kind = Kind::Root;
    size_t category_index = 0;
    size_t offset = 0;
  };

  struct SearchTarget {
    PickKind kind = PickKind::None;
    size_t index = 0;
    std::string lowered;
  };

  static void on_item_pick(void* data);

  void on_menu_open() override;
  void handle_key(const std::string& text, const std::string& keysym, int mods) override;
  void sync_pointer_selection(double px, double py) override;
  void dismiss() override;

  void render_page() override;
  void reset_navigation();
  virtual void activate_pick(const PickData& pick);
  void activate_row(size_t row);
  void accept_selected();
  void move_selection(int delta);
  void select_index(size_t index);
  void highlight_selected();
  virtual void pick_app(const DesktopApp& app);
  virtual void finish_app_pick();
  void go_back();
  void search_more(size_t offset);
  void search_back();
  void apply_search_filter();
  void clear_search();
  void reset_search();
  void pop_query_codepoint();

  std::vector<DesktopApp> all_apps_;
  std::vector<Category> categories_;
  std::vector<Category> root_categories_;
  std::vector<SearchTarget> search_targets_;
  std::vector<size_t> search_matches_;
  std::vector<size_t> search_history_;
  std::vector<PickData> row_actions_;
  std::string query_;
  size_t search_top_ = 0;
  size_t selected_row_ = 0;

  std::vector<PageState> nav_stack_;
  std::deque<PickData> pick_data_;
};

}
