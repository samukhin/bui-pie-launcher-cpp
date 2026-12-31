#include "ui.hpp"

#include "pie_ui.hpp"
#include "text_util.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace bui_pie {

Launcher::Launcher(std::vector<DesktopApp> apps, LauncherOptions options, std::string tag)
    : PieWindow(std::move(options), std::move(tag)), all_apps_(std::move(apps))
{
  std::sort(all_apps_.begin(), all_apps_.end(), [](const DesktopApp& a, const DesktopApp& b) {
    const std::string an = lowercase_utf8(a.name);
    const std::string bn = lowercase_utf8(b.name);
    if (an != bn) {
      return an < bn;
    }
    return a.desktop_id < b.desktop_id;
  });
  categories_ = build_categories(all_apps_);
  root_categories_ = select_root_categories(categories_);
  search_targets_.reserve(root_categories_.size() + all_apps_.size() + 1);
  for (size_t i = 0; i < root_categories_.size(); ++i) {
    search_targets_.push_back(
        {PickKind::Category, i, lowercase_utf8(root_categories_[i].label)});
  }
  for (size_t i = 0; i < all_apps_.size(); ++i) {
    search_targets_.push_back({PickKind::App, i, lowercase_utf8(all_apps_[i].name)});
  }
  if (!all_apps_.empty() || !root_categories_.empty()) {
    search_targets_.push_back({PickKind::AllApps, 0, lowercase_utf8("All Apps")});
  }
}

void Launcher::on_item_pick(void* data)
{
  auto* pick = static_cast<PickData*>(data);
  if (!pick || !pick->launcher) {
    return;
  }
  Launcher* self = pick->launcher;
  PickData copy = *pick;
  if (self->closed_ || self->closing_) {
    return;
  }
  self->activate_pick(copy);
}

void Launcher::reset_navigation()
{
  nav_stack_.assign(1, {PageState::Kind::Root, 0, 0});
  reset_search();
}

void Launcher::on_menu_open()
{
  reset_navigation();
  debug("opening pie at (" + std::to_string(menu_x_) + ", " +
        std::to_string(menu_y_) + ") in " + std::to_string(menu_w_) + "x" +
        std::to_string(menu_h_) + ": " + std::to_string(root_categories_.size()) +
        " categories, " + std::to_string(all_apps_.size()) + " apps");
  render_page();
}

void Launcher::render_page()
{
  if (closed_ || !ctx_ || nav_stack_.empty()) {
    return;
  }
  const PageState page = nav_stack_.back();
  std::vector<BKMenuSpec> specs;
  specs.reserve(kMaxPieItems);
  std::string title = "Applications";
  pick_data_.clear();
  row_actions_.clear();

  auto push_spec = [&](const char* text, const std::string& icon, PickKind kind,
                       const DesktopApp* app = nullptr, size_t category_index = 0,
                       size_t offset = 0, bool enabled = true) {
    PickData data;
    data.launcher = this;
    data.kind = kind;
    if (app) {
      data.app = *app;
    }
    data.category_index = category_index;
    data.offset = offset;
    row_actions_.push_back(data);
    pick_data_.push_back(std::move(data));
    BKMenuSpec spec{};
    spec.text = text;
    spec.icon = pie_icon_id(icon);
    spec.checked = -1;
    if (enabled) {
      spec.enabled = 1;
      spec.fn = &Launcher::on_item_pick;
      spec.data = &pick_data_.back();
    }
    else {
      spec.enabled = 0;
    }
    specs.push_back(spec);
  };

  auto push_back = [&]() {
    if (nav_stack_.size() > 1) {
      push_spec("Back", "LOOP_BACK", PickKind::Back);
    }
  };

  auto push_apps = [&](const std::vector<DesktopApp>& apps, size_t offset) {
    const bool has_back = nav_stack_.size() > 1;
    const PiePageSlice slice = pie_page_slice(apps.size(), offset, has_back);
    for (size_t i = 0; i < slice.shown; ++i) {
      const DesktopApp& app = apps[offset + i];
      push_spec(app.name.c_str(), app_icon_for(app), PickKind::App, &app);
    }
    if (slice.overflow) {
      push_spec("More", "PLUS", PickKind::More, nullptr, page.category_index,
                slice.next_offset);
    }
    push_back();
  };

  if (!query_.empty()) {
    title = pie_search_title(query_, search_top_);
    if (search_matches_.empty()) {
      push_spec("Nothing found", "INFO", PickKind::None, nullptr, 0, 0, false);
    }
    else {
      const bool has_back = !search_history_.empty();
      const PiePageSlice slice =
          pie_page_slice(search_matches_.size(), search_top_, has_back);
      for (size_t i = 0; i < slice.shown; ++i) {
        const SearchTarget& target = search_targets_[search_matches_[search_top_ + i]];
        if (target.kind == PickKind::Category &&
            target.index < root_categories_.size()) {
          const Category& category = root_categories_[target.index];
          push_spec(category.label.c_str(), category.icon, PickKind::Category, nullptr,
                    target.index);
        }
        else if (target.kind == PickKind::App && target.index < all_apps_.size()) {
          const DesktopApp& app = all_apps_[target.index];
          push_spec(app.name.c_str(), app_icon_for(app), PickKind::App, &app);
        }
        else if (target.kind == PickKind::AllApps) {
          push_spec("All Apps", "MENU_PANEL", PickKind::AllApps);
        }
      }
      if (slice.overflow) {
        push_spec("More", "PLUS", PickKind::SearchMore, nullptr, 0,
                  slice.next_offset);
      }
      if (has_back) {
        push_spec("Back", "LOOP_BACK", PickKind::SearchBack);
      }
    }
  }
  else if (page.kind == PageState::Kind::Root) {
    title = "Applications";
    if (all_apps_.empty() && root_categories_.empty()) {
      push_spec("No applications found", "INFO", PickKind::None, nullptr, 0, 0, false);
    }
    else {
      for (size_t i = 0; i < root_categories_.size() && specs.size() < kMaxPieItems; ++i) {
        const Category& category = root_categories_[i];
        push_spec(category.label.c_str(), category.icon, PickKind::Category, nullptr, i);
      }
      if (specs.size() < kMaxPieItems) {
        push_spec("All Apps", "MENU_PANEL", PickKind::AllApps);
      }
    }
  }
  else if (page.kind == PageState::Kind::Category) {
    if (page.category_index >= root_categories_.size()) {
      debug("stale category page; returning to root");
      nav_stack_.assign(1, {PageState::Kind::Root, 0, 0});
      selected_row_ = 0;
      render_page();
      return;
    }
    const Category& category = root_categories_[page.category_index];
    title = category.label;
    if (page.offset > 0) {
      title += " (" + std::to_string(page.offset + 1) + "+)";
    }
    push_apps(category.apps, page.offset);
  }
  else {
    title = "All Apps";
    if (page.offset > 0) {
      title += " (" + std::to_string(page.offset + 1) + "+)";
    }
    push_apps(all_apps_, page.offset);
  }

  if (selected_row_ >= row_actions_.size()) {
    selected_row_ = 0;
  }
  set_pie_title(title);
  const PiePoint center =
      pie_collapsed()
          ? pie_fit_collapsed_center(anchor_x_, anchor_y_, menu_w_, menu_h_, title)
          : pie_fit_center(anchor_x_, anchor_y_, menu_w_, menu_h_, specs, title);
  menu_x_ = center.x;
  menu_y_ = center.y;
  debug("showing pie page '" + title + "' at (" + std::to_string(menu_x_) + ", " +
        std::to_string(menu_y_) + ") with " + std::to_string(specs.size()) + " items");
  if (pie_collapsed()) {
    if (BK_popup_count(ctx_) > 0) {
      BK_close_popups(ctx_);
    }
    BK_node_invalidate(root_);
  }
  else {
    BK_open_pie(ctx_, specs.data(), static_cast<int>(specs.size()), title.c_str(),
                menu_x_, menu_y_);
    if (!row_actions_.empty()) {
      highlight_selected();
    }
  }
}

void Launcher::go_back()
{
  if (nav_stack_.size() <= 1) {
    return;
  }
  nav_stack_.pop_back();
  selected_row_ = 0;
  render_page();
}

void Launcher::search_more(size_t offset)
{
  if (closed_ || closing_ || offset >= search_matches_.size()) {
    return;
  }
  search_history_.push_back(search_top_);
  search_top_ = offset;
  selected_row_ = 0;
  render_page();
}

void Launcher::search_back()
{
  if (closed_ || closing_ || search_history_.empty()) {
    return;
  }
  search_top_ = search_history_.back();
  search_history_.pop_back();
  selected_row_ = 0;
  render_page();
}

void Launcher::apply_search_filter()
{
  search_matches_.clear();
  search_history_.clear();
  search_top_ = 0;
  selected_row_ = 0;
  if (query_.empty()) {
    return;
  }
  const std::string needle = lowercase_utf8(query_);
  for (size_t i = 0; i < search_targets_.size(); ++i) {
    if (search_targets_[i].lowered.find(needle) != std::string::npos) {
      search_matches_.push_back(i);
    }
  }
}

void Launcher::reset_search()
{
  query_.clear();
  search_matches_.clear();
  search_history_.clear();
  search_top_ = 0;
  selected_row_ = 0;
}

void Launcher::clear_search()
{
  if (query_.empty()) {
    return;
  }
  reset_search();
  render_page();
}

void Launcher::pop_query_codepoint()
{
  if (query_.empty()) {
    return;
  }
  query_.resize(prev_codepoint(query_, query_.size()));
  apply_search_filter();
  render_page();
}

void Launcher::handle_key(const std::string& text, const std::string& keysym, int mods)
{
  if (closing_ || closed_) {
    return;
  }
  if (ctx_) {
    BK_key_release(ctx_, keysym.c_str(), mods);
  }
  const PieKeyEvent event = decode_pie_key(text, keysym, mods);
  switch (event.action) {
    case PieKeyAction::None:
      break;
    case PieKeyAction::Dismiss:
      dismiss();
      break;
    case PieKeyAction::ClearQuery:
      clear_search();
      break;
    case PieKeyAction::Accept:
      accept_selected();
      break;
    case PieKeyAction::Previous:
      move_selection(-1);
      break;
    case PieKeyAction::Next:
      move_selection(1);
      break;
    case PieKeyAction::PagePrevious:
      move_selection(-static_cast<int>(kMaxPieItems));
      break;
    case PieKeyAction::PageNext:
      move_selection(static_cast<int>(kMaxPieItems));
      break;
    case PieKeyAction::First:
      select_index(0);
      break;
    case PieKeyAction::Last:
      if (!row_actions_.empty()) {
        select_index(row_actions_.size() - 1);
      }
      break;
    case PieKeyAction::Backspace:
      if (!query_.empty()) {
        pop_query_codepoint();
      }
      else {
        go_back();
      }
      break;
    case PieKeyAction::Text:
      query_ += event.text;
      apply_search_filter();
      render_page();
      break;
  }
}

void Launcher::activate_pick(const PickData& pick)
{
  if (closed_ || closing_) {
    return;
  }
  switch (pick.kind) {
    case PickKind::None:
      break;
    case PickKind::App:
      pick_app(pick.app);
      break;
    case PickKind::Category:
      if (pick.category_index < root_categories_.size()) {
        reset_search();
        nav_stack_.push_back({PageState::Kind::Category, pick.category_index, 0});
        selected_row_ = 0;
        render_page();
      }
      break;
    case PickKind::AllApps:
      reset_search();
      nav_stack_.push_back({PageState::Kind::AllApps, 0, 0});
      selected_row_ = 0;
      render_page();
      break;
    case PickKind::More:
      if (!nav_stack_.empty()) {
        PageState next = nav_stack_.back();
        next.offset = pick.offset;
        nav_stack_.push_back(next);
        selected_row_ = 0;
        render_page();
      }
      break;
    case PickKind::Back:
      go_back();
      break;
    case PickKind::SearchMore:
      search_more(pick.offset);
      break;
    case PickKind::SearchBack:
      search_back();
      break;
    case PickKind::IndicatorTheme:
    case PickKind::IndicatorLauncher:
    case PickKind::IndicatorRestart:
      break;
  }
}

void Launcher::activate_row(size_t row)
{
  if (row >= row_actions_.size()) {
    return;
  }
  PickData pick = row_actions_[row];
  activate_pick(pick);
}

void Launcher::accept_selected()
{
  if (row_actions_.empty() || selected_row_ >= row_actions_.size()) {
    return;
  }
  activate_row(selected_row_);
}

void Launcher::move_selection(int delta)
{
  if (row_actions_.empty()) {
    return;
  }
  const size_t next = pie_move_index(selected_row_, delta, row_actions_.size());
  if (next == selected_row_) {
    return;
  }
  selected_row_ = next;
  highlight_selected();
}

void Launcher::select_index(size_t index)
{
  if (row_actions_.empty()) {
    return;
  }
  const size_t target = pie_clamp_index(index, row_actions_.size());
  if (target == selected_row_) {
    return;
  }
  selected_row_ = target;
  highlight_selected();
}

void Launcher::highlight_selected()
{
  if (center_gesture_active() || pie_collapsed() || !ctx_ || row_actions_.empty() ||
      selected_row_ >= row_actions_.size()) {
    return;
  }
  pie_highlight_slot(ctx_, menu_x_, menu_y_, menu_w_, menu_h_, selected_row_);
}

void Launcher::sync_pointer_selection(double px, double py)
{
  if (center_gesture_active() || pie_collapsed() || !ctx_ || row_actions_.empty()) {
    return;
  }
  size_t slot = 0;
  if (pie_pointer_slot(px, py, menu_x_, menu_y_, menu_w_, menu_h_, row_actions_.size(),
                       &slot)) {
    selected_row_ = slot;
  }
}

void Launcher::dismiss()
{
  close_window();
}

void Launcher::pick_app(const DesktopApp& app)
{
  if (closed_ || closing_) {
    return;
  }
  try {
    debug("launching " + app.name + ": " + shell_join(build_launch_argv(app)));
    launch_app(app);
  }
  catch (const std::exception& exc) {
    std::fprintf(stderr, "bui-pie-launcher: failed to launch '%s': %s\n", app.name.c_str(),
                 exc.what());
    std::fflush(stderr);
  }
  finish_app_pick();
}

void Launcher::finish_app_pick()
{
  closing_ = true;
  if (win_ && !closed_) {
    pending_close_ = true;
    BK_window_timer(win_, 0);
  }
}

void Launcher::run()
{
  run_window("Applications");
}

}
