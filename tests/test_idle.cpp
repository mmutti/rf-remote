#include "input/idle.h"
#include "test.h"

TEST(elapsed_is_zero_when_activity_after_now) {
  // A web request handled after `now` was read must not look like ~49 days idle.
  CHECK_EQ(elapsedSince(1000, 1005), 0u);
}

TEST(elapsed_counts_normally) { CHECK_EQ(elapsedSince(5000, 1000), 4000u); }

TEST(elapsed_handles_millis_wraparound) { CHECK_EQ(elapsedSince(100, 0xFFFFFF00u), 356u); }

TEST(hold_counts_as_activity_only_briefly) {
  CHECK(!holdIsActivity(0, 2000));
  CHECK(holdIsActivity(1500, 2000));
  CHECK(holdIsActivity(5000, 2000));
  CHECK(!holdIsActivity(5001, 2000));
}

TEST(send_repeat_stops_after_cap) {
  CHECK(shouldRepeatSend(true, 1000));
  CHECK(!shouldRepeatSend(false, 1000));
  CHECK(!shouldRepeatSend(true, 30000));
}
