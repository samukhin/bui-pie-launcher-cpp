#include "chooser.hpp"

#include <string>
#include <utility>
#include <vector>

#include "pie_ui.hpp"
#include "text_util.hpp"

namespace bui_pie {

Chooser::Chooser(std::vector<std::string> lines, ChooserOptions options)
    : PieWindow(std::move(options), "chooser: "), lines_(std::move(lines))
{
  lowered_.reserve(lines_.size());
  for (const std::string& line : lines_) {
    lowered_.push_back(lowercase_utf8(line));
  }
  apply_filter();
}

void Chooser::on_item_pick(void* data)
{
  auto* pick = static_cast<PickData*>(data);
  if (!pick || !pick->chooser) {
    return;
  }
  Chooser* self = pick->chooser;
  if (self->closing_ || self->closed_) {
    return;
  }
  self->activate_pick(pick->kind, pick->value);
}

void Chooser::on_menu_open()
{
  debug("opening pie chooser at (" + std::to_string(menu_x_) + ", " +
        std::to_string(menu_y_) + ") in " + std::to_string(menu_w_) + "x" +
        std::to_string(menu_h_) + " with " + std::to_string(lines_.size()) + " sources");
  render_page();
}

void Chooser::dismiss()
{
  cancel();
}

void Chooser::apply_filter()
{
  filtered_.clear();
  const std::string needle = lowercase_utf8(query_);
  for (size_t i = 0; i < lines_.size(); ++i) {
    if (needle.empty() || lowered_[i].find(needle) != std::string::npos) {
      filtered_.push_back(i);
    }
  }
  selected_row_ = 0;
  top_ = 0;
  page_history_.clear();
}

void Chooser::render_page()
{
  if (closed_ || !ctx_ || !menu_open_) {
    return;
  }
  if (!filtered_.empty() && top_ >= filtered_.size()) {
    top_ = 0;
    selected_row_ = 0;
    page_history_.clear();
  }
  pick_data_.clear();
  rows_.clear();
  std::vector<BKMenuSpec> specs;
  specs.reserve(kMaxVisible);
  std::vector<std::string> labels;
  labels.reserve(kMaxVisible);
  std::string placeholder;

  if (lines_.empty()) {
    placeholder = "No sources";
  }
  else if (filtered_.empty()) {
    placeholder = "Nothing found";
  }

  if (!placeholder.empty()) {
    BKMenuSpec spec{};
    spec.text = placeholder.c_str();
    spec.icon = pie_icon_id("INFO");
    spec.checked = -1;
    spec.enabled = 0;
    specs.push_back(spec);
  }
  else {
    const bool has_back = !page_history_.empty();
    const PiePageSlice slice = pie_page_slice(filtered_.size(), top_, has_back);

    auto push_spec = [&](RowKind kind, size_t value, const std::string& label,
                         const char* icon) {
      labels.push_back(label);
      PickData pick;
      pick.chooser = this;
      pick.kind = kind;
      pick.value = value;
      pick_data_.push_back(pick);
      BKMenuSpec spec{};
      spec.text = labels.back().c_str();
      spec.icon = pie_icon_id(icon);
      spec.checked = -1;
      spec.enabled = 1;
      spec.fn = &Chooser::on_item_pick;
      spec.data = &pick_data_.back();
      specs.push_back(spec);
      rows_.push_back({kind, value});
    };

    for (size_t slot = 0; slot < slice.shown; ++slot) {
      const size_t line_index = filtered_[top_ + slot];
      push_spec(RowKind::Source, line_index, pie_display_text(lines_[line_index], kMaxDisplayCodepoints), "FILE");
    }
    if (slice.overflow) {
      push_spec(RowKind::More, slice.next_offset, "More", "PLUS");
    }
    if (has_back) {
      push_spec(RowKind::Back, 0, "Back", "LOOP_BACK");
    }
  }

  if (selected_row_ >= rows_.size()) {
    selected_row_ = 0;
  }

  const std::string title = pie_search_title(query_, top_);
  set_pie_title(title);
  const PiePoint center =
      pie_collapsed()
          ? pie_fit_collapsed_center(anchor_x_, anchor_y_, menu_w_, menu_h_, title)
          : pie_fit_center(anchor_x_, anchor_y_, menu_w_, menu_h_, specs, title);
  menu_x_ = center.x;
  menu_y_ = center.y;
  BK_set_pointer(ctx_, anchor_x_, anchor_y_);
  debug("showing pie chooser '" + title + "' with " + std::to_string(specs.size()) +
        " items from " + std::to_string(filtered_.size()) + " matches at page " +
        std::to_string(top_) + " at (" + std::to_string(menu_x_) + ", " +
        std::to_string(menu_y_) + ")");
  if (pie_collapsed()) {
    if (BK_popup_count(ctx_) > 0) {
      BK_close_popups(ctx_);
    }
    BK_node_invalidate(root_);
  }
  else {
    BK_open_pie(ctx_, specs.data(), static_cast<int>(specs.size()), title.c_str(),
                menu_x_, menu_y_);
    if (!rows_.empty()) {
      highlight_selected();
    }
  }
}

void Chooser::highlight_selected()
{
  if (center_gesture_active() || pie_collapsed() || !ctx_ || rows_.empty() ||
      selected_row_ >= rows_.size()) {
    return;
  }
  pie_highlight_slot(ctx_, menu_x_, menu_y_, menu_w_, menu_h_, selected_row_);
}

void Chooser::sync_pointer_selection(double px, double py)
{
  if (center_gesture_active() || pie_collapsed() || !ctx_ || rows_.empty()) {
    return;
  }
  size_t slot = 0;
  if (pie_pointer_slot(px, py, menu_x_, menu_y_, menu_w_, menu_h_, rows_.size(), &slot)) {
    selected_row_ = slot;
  }
}

void Chooser::move_selection(int delta)
{
  if (rows_.empty()) {
    return;
  }
  const size_t next = pie_move_index(selected_row_, delta, rows_.size());
  if (next == selected_row_) {
    return;
  }
  selected_row_ = next;
  highlight_selected();
}

void Chooser::select_index(size_t index)
{
  if (rows_.empty()) {
    return;
  }
  const size_t target = pie_clamp_index(index, rows_.size());
  if (target == selected_row_) {
    return;
  }
  selected_row_ = target;
  highlight_selected();
}

void Chooser::clear_query()
{
  if (query_.empty()) {
    return;
  }
  query_.clear();
  apply_filter();
  render_page();
}

void Chooser::pop_query_codepoint()
{
  if (query_.empty()) {
    return;
  }
  const size_t prev = prev_codepoint(query_, query_.size());
  query_.resize(prev);
  apply_filter();
  render_page();
}

void Chooser::handle_key(const std::string& text, const std::string& keysym, int mods)
{
  if (closing_ || closed_) {
    return;
  }
  BK_key_release(ctx_, keysym.c_str(), mods);
  const PieKeyEvent event = decode_pie_key(text, keysym, mods);
  switch (event.action) {
    case PieKeyAction::None:
      break;
    case PieKeyAction::Dismiss:
      cancel();
      break;
    case PieKeyAction::ClearQuery:
      clear_query();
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
      move_selection(-static_cast<int>(kMaxVisible));
      break;
    case PieKeyAction::PageNext:
      move_selection(static_cast<int>(kMaxVisible));
      break;
    case PieKeyAction::First:
      select_index(0);
      break;
    case PieKeyAction::Last:
      if (!rows_.empty()) {
        select_index(rows_.size() - 1);
      }
      break;
    case PieKeyAction::Backspace:
      pop_query_codepoint();
      break;
    case PieKeyAction::Text:
      query_ += event.text;
      apply_filter();
      render_page();
      break;
  }
}

void Chooser::activate_row(size_t row)
{
  if (row >= rows_.size()) {
    return;
  }
  const RowAction action = rows_[row];
  activate_pick(action.kind, action.value);
}

void Chooser::activate_pick(RowKind kind, size_t value)
{
  if (closing_ || closed_) {
    return;
  }
  switch (kind) {
    case RowKind::Source:
      accept_line(value);
      break;
    case RowKind::More:
      open_next_page(value);
      break;
    case RowKind::Back:
      go_back();
      break;
  }
}

void Chooser::open_next_page(size_t offset)
{
  if (closing_ || closed_ || offset >= filtered_.size()) {
    return;
  }
  page_history_.push_back(top_);
  top_ = offset;
  selected_row_ = 0;
  render_page();
}

void Chooser::go_back()
{
  if (closing_ || closed_ || page_history_.empty()) {
    return;
  }
  top_ = page_history_.back();
  page_history_.pop_back();
  selected_row_ = 0;
  render_page();
}

void Chooser::accept_line(size_t line_index)
{
  if (closing_ || closed_ || line_index >= lines_.size()) {
    return;
  }
  selected_ = lines_[line_index];
  accepted_ = true;
  close_window();
}

void Chooser::accept_selected()
{
  if (rows_.empty() || selected_row_ >= rows_.size()) {
    return;
  }
  activate_row(selected_row_);
}

void Chooser::cancel()
{
  if (closed_) {
    return;
  }
  accepted_ = false;
  close_window();
}

bool Chooser::run()
{
  run_window("Select source");
  return accepted_;
}

const std::string& Chooser::selected_line() const
{
  return selected_;
}

}
