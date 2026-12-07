// Encodes a parsed .sub file into signed microsecond durations
// (positive = carrier on, negative = carrier off), Flipper's RAW convention.
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <cstdint>
#include <vector>

#include "sub_file.h"

namespace sig {

// Frames sent per key for key-based protocols (RAW/BinRAW are sent once).
constexpr int kKeyRepeats = 10;
// Longest single RAW duration played; longer ones (Bruce writes gaps of up to
// ~65 s) are shortened so a send cannot block the device.
constexpr int32_t kMaxDurationUs = 100000;

// Returns one complete "send" for the file, repeats included.
std::vector<int32_t> encode(const SubFile& f);

// Total playing time of a duration list, in microseconds.
uint64_t totalMicros(const std::vector<int32_t>& durations);

}  // namespace sig
