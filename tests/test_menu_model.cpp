#include <string>
#include <utility>
#include <vector>

#include "input/menu_model.h"
#include "test.h"

TEST(down_scrolls_past_window) {
  MenuModel m(8);
  m.setItems(10, 7);
  m.down();
  CHECK_EQ(m.selected(), 8);
  CHECK_EQ(m.scroll(), 1);
}

TEST(up_wraps_to_last) {
  MenuModel m(8);
  m.setItems(10, 0);
  m.up();
  CHECK_EQ(m.selected(), 9);
  CHECK_EQ(m.scroll(), 2);
}

TEST(down_wraps_to_first) {
  MenuModel m(8);
  m.setItems(10, 9);
  CHECK_EQ(m.scroll(), 2);
  m.down();
  CHECK_EQ(m.selected(), 0);
  CHECK_EQ(m.scroll(), 0);
}

TEST(setitems_clamps) {
  MenuModel m(8);
  m.setItems(3, 7);
  CHECK_EQ(m.selected(), 2);
  CHECK_EQ(m.count(), 3);
}

TEST(empty_menu_is_inert) {
  MenuModel m(8);
  m.setItems(0, 0);
  m.up();
  m.down();
  CHECK_EQ(m.selected(), 0);
  CHECK_EQ(m.scroll(), 0);
  CHECK_EQ(m.count(), 0);
}

TEST(preferred_index_falls_back) {
  const std::vector<std::string> names{"A.sub", "Home.sub", "Work.sub"};
  CHECK_EQ(preferredIndex(names, std::string("Work.sub"), std::string("Home.sub")), 2);
  // The selected gate was renamed in Wi-Fi setup: the last sent one, not the first.
  CHECK_EQ(preferredIndex(names, std::string("New 1.sub"), std::string("Home.sub")), 1);
  CHECK_EQ(preferredIndex(names, std::string("New 1.sub"), std::string("Gone.sub")), 0);
}

TEST(follow_renames_in_order) {
  const std::vector<std::pair<std::string, std::string>> renames{
      {"New 1.sub", "Garage.sub"}, {"Garage.sub", "Box.sub"}, {"New 2.sub", "Home.sub"}};
  CHECK(followRenames(std::string("New 1.sub"), renames) == "Box.sub");
  CHECK(followRenames(std::string("New 2.sub"), renames) == "Home.sub");
  CHECK(followRenames(std::string("Work.sub"), renames) == "Work.sub");
}
