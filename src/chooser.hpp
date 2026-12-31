#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <vector>

#include "pie_window.hpp"

namespace bui_pie {

using ChooserOptions = PieOptions;

class Chooser : public PieWindow {
 public:
  Chooser(std::vector<std::string> lines, ChooserOptions options = {});

  bool run();
  const std::string& selected_line() const;

 private:
  static constexpr size_t kMaxVisible = 8;

  enum class RowKind { Source, More, Back };
  struct RowAction {
    RowKind kind = RowKind::Source;
    size_t value = 0;
  };
  struct PickData {
    Chooser* chooser = nullptr;
    RowKind kind = RowKind::Source;
    size_t value = 0;
  };

  static void on_item_pick(void* data);

  void on_menu_open() override;
  void handle_key(const std::string& text, const std::string& keysym, int mods) override;
  void sync_pointer_selection(double px, double py) override;
  void dismiss() override;

  void render_page() override;
  void highlight_selected();
  void apply_filter();
  void move_selection(int delta);
  void select_index(size_t index);
  void clear_query();
  void pop_query_codepoint();
  void activate_row(size_t row);
  void activate_pick(RowKind kind, size_t value);
  void open_next_page(size_t offset);
  void go_back();
  void accept_line(size_t line_index);
  void accept_selected();
  void cancel();

  std::vector<std::string> lines_;
  std::vector<std::string> lowered_;
  std::vector<size_t> filtered_;
  size_t selected_row_ = 0;
  size_t top_ = 0;
  std::vector<size_t> page_history_;
  std::vector<RowAction> rows_;
  std::string query_;
  std::string selected_;

  bool accepted_ = false;
  std::deque<PickData> pick_data_;
};

}
