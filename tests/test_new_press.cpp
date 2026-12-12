#include "input/new_press.h"
#include "test.h"

TEST(held_at_start_is_ignored) {
  NewPressDetector d;
  d.begin(kBtnA, 0);
  CHECK(!d.update(kBtnA, 500));
}

TEST(held_at_start_counts_after_release) {
  NewPressDetector d;
  d.begin(kBtnA, 0);
  d.update(0, 10);
  CHECK(!d.update(kBtnA, 20));
  CHECK(d.update(kBtnA, 30));
}

TEST(new_press_needs_10ms) {
  NewPressDetector d;
  d.begin(0, 0);
  CHECK(!d.update(kBtnB, 0));
  CHECK(!d.update(kBtnB, 9));
  CHECK(d.update(kBtnB, 10));
}

TEST(bounce_is_ignored) {
  NewPressDetector d;
  d.begin(0, 0);
  d.update(kBtnB, 0);
  d.update(0, 5);
  d.update(kBtnB, 8);
  CHECK(!d.update(kBtnB, 17));
  CHECK(d.update(kBtnB, 18));
}

TEST(other_button_interrupts) {
  NewPressDetector d;
  d.begin(kBtnA, 0);
  d.update(kBtnA | kBtnPwr, 0);
  CHECK(d.update(kBtnA | kBtnPwr, 10));
}

// Buttons up at any moment of the cue: the caller tells M5 they were released.
TEST(reports_buttons_seen_released) {
  NewPressDetector d;
  d.begin(kBtnA | kBtnB, 0);
  CHECK_EQ(+d.seenReleased(), +kBtnPwr);
  d.update(kBtnB, 5);
  CHECK_EQ(+d.seenReleased(), +(kBtnPwr | kBtnA));
  d.update(kBtnA | kBtnB, 10);
  CHECK_EQ(+d.seenReleased(), +(kBtnPwr | kBtnA));
}
