#include "audio/tone.h"
#include "test.h"

TEST(full_volume_is_half_duty) { CHECK_EQ(toneDuty(255, 8), 128u); }

TEST(zero_volume_is_silent) { CHECK_EQ(toneDuty(0, 8), 0u); }

TEST(eighty_percent_volume_matches_fundamental_amplitude) {
  // Fundamental amplitude of a pulse wave is sin(pi * duty): 0.8 -> duty 0.2952.
  CHECK_EQ(toneDuty(204, 8), 76u);
}
