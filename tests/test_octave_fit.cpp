#include "audio/octave_fit.h"
#include "test.h"

TEST(fit_keeps_melody_in_band) { CHECK_EQ(fitOctaves({{2000, 100}, {3000, 100}}), 0); }

TEST(fit_raises_low_melody) { CHECK_EQ(fitOctaves({{440, 100}, {554, 100}, {659, 100}}), 2); }

// G8 fits both one and two octaves down: the smaller shift wins.
TEST(fit_lowers_high_melody) { CHECK_EQ(fitOctaves({{6272, 100}}), -1); }

TEST(fit_ignores_rests) { CHECK_EQ(fitOctaves({{0, 500}, {440, 100}}), 2); }

TEST(fit_all_rests_is_zero) { CHECK_EQ(fitOctaves({{0, 100}}), 0); }

// Pins the proposed rule: the most sounding time inside the band wins.
TEST(fit_weights_by_time) { CHECK_EQ(fitOctaves({{1000, 100}, {1600, 900}}), 1); }

TEST(shift_doubles_and_halves) {
  std::vector<Note> up{{440, 100}, {0, 50}};
  shiftOctaves(up, 2);
  CHECK_EQ(up[0].freq_hz, 1760);
  CHECK_EQ(up[0].ms, 100);
  CHECK_EQ(up[1].freq_hz, 0);
  CHECK_EQ(up[1].ms, 50);
  std::vector<Note> down{{3520, 100}};
  shiftOctaves(down, -1);
  CHECK_EQ(down[0].freq_hz, 1760);
}

// A shift never wraps a frequency around or turns a note into a rest.
TEST(shift_clamps_to_valid_range) {
  std::vector<Note> high{{7902, 100}};
  shiftOctaves(high, 4);
  CHECK_EQ(high[0].freq_hz, 65535);
  std::vector<Note> low{{33, 100}};
  shiftOctaves(low, -6);
  CHECK_EQ(low[0].freq_hz, 1);
}
