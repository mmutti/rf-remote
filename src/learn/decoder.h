// Decodes one received frame into a fixed code (rc-switch, Princeton, CAME, Nice FLO).
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <cstdint>
#include <vector>

#include "../signal/sub_file.h"

namespace learn {

// A LOW at least this long separates frames (rc-switch uses 4300 µs; data lows
// of rc-switch protocols 8/9 reach 3200 µs).
constexpr int32_t kGapUs = 4000;

struct Code {
  sig::Protocol protocol;  // Princeton, RcSwitch, Came or NiceFlo
  int rcswitch_protocol;   // 1..12 (Princeton 1); 0 for Came/NiceFlo
  int bits;
  uint64_t key;
  int te_us;               // measured pulse
};

// Same code regardless of the measured pulse.
bool sameKey(const Code& a, const Code& b);

// `segment`: the durations between two gaps (positive = carrier), then the
// closing gap as the last element. Returns false when no protocol matches.
bool decodeSegment(const std::vector<int32_t>& segment, Code& out);

}  // namespace learn
