// Selection and scroll state for a wrapping list with a fixed visible window.
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <initializer_list>
#include <utility>
#include <vector>

// Index of `preferred` in `names`, else of `fallback`, else 0. Name is
// std::string in tests and Arduino String on the device.
template <typename Name>
int preferredIndex(const std::vector<Name>& names, const Name& preferred, const Name& fallback) {
  for (const Name* wanted : {&preferred, &fallback}) {
    for (size_t i = 0; i < names.size(); ++i) {
      if (names[i] == *wanted) return static_cast<int>(i);
    }
  }
  return 0;
}

// `name` after the renames (from, to), applied in order.
template <typename Name>
Name followRenames(Name name, const std::vector<std::pair<Name, Name>>& renames) {
  for (const auto& [from, to] : renames) {
    if (name == from) name = to;
  }
  return name;
}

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
