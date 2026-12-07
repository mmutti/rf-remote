// Cleans a RAW capture that is one frame repeated: every duration becomes the
// length of its class, the receiver's offset between HIGH and LOW lengths is
// removed, and the frame is written kCleanFrames times with the usual gap.
// Pure C++17, host-tested.
#pragma once

#include <cstdint>
#include <vector>

namespace learn {

constexpr int kCleanFrames = 10;
constexpr double kClassSplit = 1.3;        // sorted lengths further apart start a new class
constexpr double kClassTolerance = 0.25;   // every length within this of its class mean
constexpr double kMinAgreement = 0.8;      // of all frames
constexpr double kMaxOffsetFraction = 0.15;  // receiver offset vs the shortest class pair
constexpr double kMaxOffsetUs = 60;          // RF433R measured 27-29 µs
constexpr double kOffsetSlackUs = 20;        // pairs agree on the offset within the larger of
constexpr double kOffsetAgreement = 0.5;     // these two

// `raw`: durations with their gaps (<= -kGapUs), as Listener captures them:
// every frame starts with a HIGH, so frames of one length have the same signs.
// Writes the cleaned signal to `out` and returns true, or returns false and
// leaves `out` untouched when `raw` is not clearly one frame repeated.
bool cleanRaw(const std::vector<int32_t>& raw, std::vector<int32_t>& out);

}  // namespace learn
