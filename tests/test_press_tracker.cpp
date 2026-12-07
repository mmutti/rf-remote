#include "input/press_tracker.h"
#include "test.h"

TEST(short_on_release) {
  PressTracker t(2000, true);
  CHECK(t.update(true, 0) == PressEvent::None);
  CHECK(t.update(true, 200) == PressEvent::None);
  CHECK(t.update(false, 300) == PressEvent::Short);
  CHECK(t.update(false, 400) == PressEvent::None);
}

TEST(long_fires_once_while_held) {
  PressTracker t(2000, true);
  CHECK(t.update(true, 0) == PressEvent::None);
  CHECK(t.update(true, 1999) == PressEvent::None);
  CHECK_EQ(t.heldMs(1999), 1999u);
  CHECK(t.update(true, 2000) == PressEvent::Long);
  CHECK(t.update(true, 2500) == PressEvent::None);
  CHECK(t.update(false, 2600) == PressEvent::None);
  CHECK_EQ(t.heldMs(2700), 0u);
}

TEST(unarmed_tracker_ignores_boot_press) {
  PressTracker t(2000, false);
  CHECK(t.update(true, 0) == PressEvent::None);
  CHECK_EQ(t.heldMs(300), 0u);
  CHECK(t.update(true, 400) == PressEvent::None);
  CHECK(t.update(false, 500) == PressEvent::None);
  CHECK(t.update(true, 1000) == PressEvent::None);
  CHECK(t.update(false, 1100) == PressEvent::Short);
}

TEST(unarmed_becomes_armed_on_first_release_state) {
  PressTracker t(2000, false);
  CHECK(t.update(false, 0) == PressEvent::None);
  CHECK(t.update(true, 100) == PressEvent::None);
  CHECK(t.update(false, 200) == PressEvent::Short);
}
