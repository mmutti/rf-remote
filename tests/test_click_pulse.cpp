#include "input/click_pulse.h"
#include "test.h"

TEST(click_pulse_idle_is_released) {
  ClickPulse p(100, 50);
  CHECK(!p.pressed(0));
  CHECK(!p.pressed(5000));
}

TEST(click_pulse_one_press) {
  ClickPulse p(100, 50);
  p.click(10);
  CHECK(p.pressed(10));
  CHECK(p.pressed(109));
  CHECK(!p.pressed(110));
  CHECK(!p.pressed(400));
}

TEST(click_pulse_queued_clicks_keep_count) {
  ClickPulse p(100, 50);
  p.click(0);
  p.click(0);
  CHECK(p.pressed(0));
  CHECK(!p.pressed(100));
  CHECK(!p.pressed(149));
  CHECK(p.pressed(150));
  CHECK(p.pressed(249));
  CHECK(!p.pressed(250));
  CHECK(!p.pressed(1000));
}

// Polls far apart (a slow loop) still show a release between two presses.
TEST(click_pulse_late_poll_never_merges_presses) {
  ClickPulse p(100, 50);
  p.click(0);
  p.click(0);
  CHECK(p.pressed(0));
  CHECK(!p.pressed(500));
  CHECK(!p.pressed(549));
  CHECK(p.pressed(550));
  CHECK(!p.pressed(650));
}

// A click first polled late still plays a whole press from that poll.
TEST(click_pulse_press_starts_at_first_poll) {
  ClickPulse p(100, 50);
  p.click(0);
  CHECK(p.pressed(300));
  CHECK(p.pressed(399));
  CHECK(!p.pressed(400));
}

TEST(click_pulse_click_during_gap) {
  ClickPulse p(100, 50);
  p.click(0);
  CHECK(p.pressed(0));
  CHECK(!p.pressed(100));
  p.click(120);
  CHECK(!p.pressed(120));
  CHECK(p.pressed(150));
}

TEST(click_pulse_millis_wrap) {
  ClickPulse p(100, 50);
  p.click(0xFFFFFFF0u);
  CHECK(p.pressed(0xFFFFFFF0u));
  CHECK(p.pressed(0x53u));
  CHECK(!p.pressed(0x54u));
}
