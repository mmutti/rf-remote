#include <cmath>
#include <cstdlib>
#include <string>

#include "learn/decoder.h"
#include "learn/raw_cleaner.h"
#include "test.h"

namespace {

constexpr int32_t kTe = 335;

// Lengths in TE of a frame like Matteo's home gate's (49 durations, HIGH
// first); signs alternate. Not his code: the bits are made up.
const std::vector<int> kUnits{1, 2, 1, 2, 1, 1, 2, 2, 1, 2, 1, 1, 2, 1, 2, 2, 1,
                              1, 2, 2, 1, 2, 1, 1, 2, 1, 2, 2, 1, 2, 1, 2, 1, 1,
                              2, 2, 1, 1, 2, 1, 2, 2, 1, 2, 1, 1, 2, 2, 1};

std::vector<int32_t> nominalFrame(const std::vector<int>& units, int32_t te) {
  std::vector<int32_t> frame;
  for (size_t i = 0; i < units.size(); ++i) frame.push_back(i % 2 ? -units[i] * te : units[i] * te);
  return frame;
}

// What the RF433R made of it: HIGHs longer and LOWs shorter by an offset that
// is largest after the gap and settles during the frame, smaller in later
// frames; +-15 µs jitter; a 167 ms pause after the first frame.
std::vector<int32_t> receivedPress(const std::vector<int>& units, int frames) {
  std::vector<int32_t> raw;
  uint32_t seed = 11;
  for (int f = 0; f < frames; ++f) {
    const std::vector<int32_t> frame = nominalFrame(units, kTe);
    for (size_t i = 0; i < frame.size(); ++i) {
      seed = seed * 1664525u + 1013904223u;
      const int32_t jitter = static_cast<int32_t>((seed >> 16) % 31) - 15;
      const int32_t offset = 70 - 2 * f - static_cast<int32_t>(40 * i / frame.size());
      raw.push_back(frame[i] + offset + jitter);  // HIGHs longer, LOWs shorter
    }
    raw.push_back(f == 0 ? -167400 : -23600 - f * 10);
  }
  return raw;
}

bool within(int32_t value, int32_t expected, double fraction) {
  return std::abs(value - expected) <= std::abs(expected) * fraction;
}

}  // namespace

TEST(cleans_distorted_capture) {
  std::vector<int32_t> out;
  CHECK(learn::cleanRaw(receivedPress(kUnits, 13), out));
  const size_t frame = kUnits.size() + 1;
  CHECK_EQ(out.size(), learn::kCleanFrames * frame);
  if (out.size() != learn::kCleanFrames * frame) return;
  const std::vector<int32_t> nominal = nominalFrame(kUnits, kTe);
  for (size_t i = 0; i < out.size(); ++i) {
    const size_t at = i % frame;
    if (at == kUnits.size()) {
      CHECK(within(out[i], -23670, 0.002));  // median gap, not the 167 ms pause
    } else {
      CHECK(within(out[i], nominal[at], 0.04));
      CHECK_EQ(out[i], out[at]);  // every frame identical
    }
  }
}

TEST(keeps_clean_capture_values) {
  std::vector<int32_t> raw;
  for (int f = 0; f < 5; ++f) {
    for (int32_t d : nominalFrame(kUnits, kTe)) raw.push_back(d);
    raw.push_back(-23600);
  }
  std::vector<int32_t> out;
  CHECK(learn::cleanRaw(raw, out));
  if (out.size() < kUnits.size()) return;
  for (size_t i = 0; i < kUnits.size(); ++i) CHECK_EQ(out[i], raw[i]);
}

// A remote alternating two frames of the same length: picking one would drop
// the other, so the capture stays as received.
TEST(leaves_alternating_frames_unchanged) {
  std::vector<int> other = kUnits;
  std::swap(other[3], other[4]);
  std::swap(other[11], other[12]);
  std::vector<int32_t> raw;
  for (int f = 0; f < 8; ++f) {
    for (int32_t d : nominalFrame(f % 2 ? other : kUnits, kTe)) raw.push_back(d);
    raw.push_back(-23600);
  }
  std::vector<int32_t> out{1, 2, 3};
  CHECK(!learn::cleanRaw(raw, out));
  CHECK_EQ(out.size(), size_t{3});
}

// Lengths spread evenly (no classes): not a code to quantize.
TEST(leaves_spread_lengths_unchanged) {
  std::vector<int32_t> frame;
  for (int i = 0; i < 31; ++i) {
    const int32_t d = 300 + 25 * i;
    frame.push_back(i % 2 ? -d : d);
  }
  std::vector<int32_t> raw;
  for (int f = 0; f < 5; ++f) {
    raw.insert(raw.end(), frame.begin(), frame.end());
    raw.push_back(-15000);
  }
  std::vector<int32_t> out;
  CHECK(!learn::cleanRaw(raw, out));
}

// HIGH classes 4/9 TE and LOW classes 6/11 TE (rc-switch protocol 3) differ
// by design, not by receiver offset: 1 TE is 20 % of the shortest pair, over
// the 15 % limit, so lengths are kept.
TEST(keeps_unequal_level_classes) {
  const std::vector<int> units{9, 6, 4, 11, 9, 6, 4, 11, 4, 11, 9, 6, 9, 6, 4, 11, 4, 11};
  std::vector<int32_t> raw;
  for (int f = 0; f < 5; ++f) {
    for (int32_t d : nominalFrame(units, 100)) raw.push_back(d);
    raw.push_back(-7100);
  }
  std::vector<int32_t> out;
  CHECK(learn::cleanRaw(raw, out));
  if (out.size() < units.size()) return;
  for (size_t i = 0; i < units.size(); ++i) CHECK_EQ(out[i], raw[i]);
}

TEST(too_few_frames_stay_unchanged) {
  std::vector<int32_t> raw;
  for (int f = 0; f < 2; ++f) {
    for (int32_t d : nominalFrame(kUnits, kTe)) raw.push_back(d);
    raw.push_back(-23600);
  }
  std::vector<int32_t> out;
  CHECK(!learn::cleanRaw(raw, out));
}

// HIGHs 1/3 and LOWs 1/2.5 units: the pairs disagree on the offset (0 and
// 100 µs), so it is not the receiver's and lengths are kept.
TEST(keeps_classes_whose_offsets_disagree) {
  const std::vector<int32_t> frame{400, -400, 1200, -1000, 400, -1000, 1200, -400,
                                   400, -400, 1200, -1000, 1200, -400, 400, -1000, 400};
  std::vector<int32_t> raw;
  for (int f = 0; f < 5; ++f) {
    raw.insert(raw.end(), frame.begin(), frame.end());
    raw.push_back(-12000);
  }
  std::vector<int32_t> out;
  CHECK(learn::cleanRaw(raw, out));
  if (out.size() < frame.size()) return;
  for (size_t i = 0; i < frame.size(); ++i) CHECK_EQ(out[i], frame[i]);
}

TEST(long_frames_repeat_within_2000_durations) {
  std::vector<int> units;
  for (int i = 0; i < 399; ++i) units.push_back(1 + i % 2);
  std::vector<int32_t> raw;
  for (int f = 0; f < 5; ++f) {
    for (int32_t d : nominalFrame(units, kTe)) raw.push_back(d);
    raw.push_back(-23600);
  }
  std::vector<int32_t> out;
  CHECK(learn::cleanRaw(raw, out));
  CHECK_EQ(out.size(), size_t{2000});  // 5 frames of 400
}

std::vector<int32_t> framesOf(const std::string& kinds) {
  std::vector<int> other = kUnits;
  std::swap(other[3], other[4]);
  std::vector<int32_t> raw;
  for (char kind : kinds) {
    for (int32_t d : nominalFrame(kind == 'A' ? kUnits : other, kTe)) raw.push_back(d);
    raw.push_back(-23600);
  }
  return raw;
}

// One frame in ten disturbed: the other nine decide.
TEST(one_odd_frame_is_ignored) {
  std::vector<int32_t> out;
  CHECK(learn::cleanRaw(framesOf("AAAABAAAAA"), out));
  if (out.size() < kUnits.size()) return;
  const std::vector<int32_t> a = nominalFrame(kUnits, kTe);
  for (size_t i = 0; i < kUnits.size(); ++i) CHECK_EQ(out[i], a[i]);
}

// Two kinds of frames, 5 to 2: under 80 % agree, kept as received.
TEST(two_kinds_of_frames_stay_unchanged) {
  std::vector<int32_t> out;
  CHECK(!learn::cleanRaw(framesOf("AABAABA"), out));
}

TEST(gaps_only_stay_unchanged) {
  std::vector<int32_t> out;
  CHECK(!learn::cleanRaw({-23600, -23600, -23600, -23600}, out));
}

// Frames of two kinds whose lengths differ by 2 (the listener's RAW run allows
// +-2): keeping only the more common length would drop the other frame.
TEST(two_lengths_of_frames_stay_unchanged) {
  std::vector<int> longer = kUnits;
  longer.push_back(1);
  longer.push_back(1);
  for (const char* kinds : {"ABABABAB", "AABAABAAB"}) {
    std::vector<int32_t> raw;
    for (const char* k = kinds; *k; ++k) {
      for (int32_t d : nominalFrame(*k == 'A' ? kUnits : longer, kTe)) raw.push_back(d);
      raw.push_back(-23600);
    }
    std::vector<int32_t> out;
    CHECK(!learn::cleanRaw(raw, out));
  }
}

// The protocol 3 shape received with HIGHs 48 µs longer: the measured offset
// (-184 + 48 = -136 µs) is 14.8 % of the shortest pair, but far more than a
// receiver's; lengths are kept.
TEST(keeps_unequal_level_classes_with_receiver_offset) {
  const std::vector<int> units{9, 6, 4, 11, 9, 6, 4, 11, 4, 11, 9, 6, 9, 6, 4, 11, 4, 11};
  std::vector<int32_t> raw;
  for (int f = 0; f < 5; ++f) {
    for (int32_t d : nominalFrame(units, 184)) raw.push_back(d + 48);
    raw.push_back(-13064);
  }
  std::vector<int32_t> out;
  CHECK(learn::cleanRaw(raw, out));
  if (out.size() < units.size()) return;
  for (size_t i = 0; i < units.size(); ++i) CHECK_EQ(out[i], raw[i]);
}
