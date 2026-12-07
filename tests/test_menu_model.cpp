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
