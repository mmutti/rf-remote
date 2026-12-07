// Selection and scroll state for a wrapping list with a fixed visible window.
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

class MenuModel {
 public:
  explicit MenuModel(int visible_rows);

  // Sets the item count and selection; selection is clamped into range.
  // A count of 0 is allowed: up/down then do nothing.
  void setItems(int count, int selected);

  // Move the selection with wrap-around, keeping it inside the visible window.
  void up();
  void down();

  int count() const { return count_; }
  int selected() const { return selected_; }
  int scroll() const { return scroll_; }

 private:
  void keepVisible();

  int visible_rows_;
  int count_ = 0;
  int selected_ = 0;
  int scroll_ = 0;
};
