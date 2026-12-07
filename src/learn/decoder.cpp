#include "decoder.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace learn {
namespace {

struct HighLow {
  int high;
  int low;
};

struct RcSwitchProtocol {
  HighLow sync;
  HighLow zero;
  HighLow one;
  bool inverted;
};

// rc-switch protocol table (RCSwitch.cpp), protocols 1..12; the same table
// drives sig::encode, so every decoded code replays with these factors.
constexpr RcSwitchProtocol kProtocols[] = {
    {{1, 31}, {1, 3}, {3, 1}, false},     // 1
    {{1, 10}, {1, 2}, {2, 1}, false},     // 2
    {{30, 71}, {4, 11}, {9, 6}, false},   // 3
    {{1, 6}, {1, 3}, {3, 1}, false},      // 4
    {{6, 14}, {1, 2}, {2, 1}, false},     // 5
    {{23, 1}, {1, 2}, {2, 1}, true},      // 6
    {{2, 62}, {1, 6}, {6, 1}, false},     // 7
    {{3, 130}, {7, 16}, {3, 16}, false},  // 8
    {{130, 7}, {16, 7}, {16, 3}, true},   // 9
    {{18, 1}, {3, 1}, {1, 3}, true},      // 10
    {{36, 1}, {1, 2}, {2, 1}, true},      // 11
    {{36, 1}, {1, 2}, {2, 1}, true},      // 12
};
constexpr int kProtocolCount = sizeof(kProtocols) / sizeof(kProtocols[0]);

constexpr double kTolerance = 0.6;     // of the pulse, as rc-switch
// Matteo's CAME gap is 14 % long; a KeeLoq header (10 TE) read as the gap of
// an rc-switch protocol 6 preamble is 33 % short.
constexpr double kGapTolerance = 0.25;   // of the expected gap
constexpr double kMinSplitRatio = 1.25;  // long vs short group of one level
constexpr double kGroupTolerance = 0.35;  // of the group's mean
constexpr double kShapeTolerance = 0.5;   // group mean vs nominal length
constexpr int kMinBits = 8;
constexpr int kMaxBits = 64;
constexpr int kMaxNamedBits = 32;     // CAME and Nice FLO
constexpr double kNamedWindow = 0.15;  // CAME / Nice FLO pulse window
constexpr int kCamePulseUs = 320;
constexpr int kNiceFloPulseUs = 700;

struct Match {
  double score = 0;  // sum of |measured - expected| / pulse
  uint64_t key = 0;
  int bits = 0;
  int te_us = 0;
};

// Adds the relative error to `score` when `measured` is within tolerance.
bool near(double measured, double expected, double pulse, double& score) {
  double diff = std::fabs(measured - expected);
  if (diff >= pulse * kTolerance) return false;
  score += diff / pulse;
  return true;
}

// Splits one level's durations into short and long around the midpoint of
// their range; false when they are too close to form two groups.
bool splitLevel(const std::vector<double>& values, std::vector<bool>& is_long) {
  const auto [lo, hi] = std::minmax_element(values.begin(), values.end());
  if (*hi < *lo * kMinSplitRatio) return false;
  const double threshold = (*lo + *hi) / 2;
  is_long.resize(values.size());
  for (size_t i = 0; i < values.size(); ++i) is_long[i] = values[i] > threshold;
  return true;
}

// Bits of the pairs. A receiver distorts every pulse of a frame alike, so the
// durations of each level fall into two groups even when the nominal ratios no
// longer hold; levels that split must agree. When no level splits (all bits
// equal), the pair ratio decides.
bool classify(const std::vector<double>& firsts, const std::vector<double>& seconds, const RcSwitchProtocol& p,
              std::vector<bool>& bits) {
  const size_t count = firsts.size();
  bits.assign(count, false);
  bool decided = false;
  const struct {
    const std::vector<double>& values;
    int zero;
    int one;
  } levels[] = {{firsts, p.zero.high, p.one.high}, {seconds, p.zero.low, p.one.low}};
  for (const auto& level : levels) {
    std::vector<bool> isLong;
    if (level.zero == level.one || !splitLevel(level.values, isLong)) continue;
    for (size_t i = 0; i < count; ++i) {
      const bool one = isLong[i] == (level.one > level.zero);
      if (decided && bits[i] != one) return false;
      bits[i] = one;
    }
    decided = true;
  }
  if (decided) return true;
  const double zeroRatio = static_cast<double>(p.zero.high) / p.zero.low;
  const double oneRatio = static_cast<double>(p.one.high) / p.one.low;
  for (size_t i = 0; i < count; ++i) {
    const double ratio = firsts[i] / seconds[i];
    bits[i] = std::fabs(std::log(ratio / oneRatio)) < std::fabs(std::log(ratio / zeroRatio));
  }
  return true;
}

// Every duration of a group (bit value x level) within kGroupTolerance of the
// group's mean, and the mean within kShapeTolerance of its nominal length.
bool groupsHold(const std::vector<double>& values, const std::vector<bool>& bits, int zero_factor, int one_factor,
                double pulse) {
  for (const bool bit : {false, true}) {
    double sum = 0;
    int count = 0;
    for (size_t i = 0; i < values.size(); ++i) {
      if (bits[i] == bit) {
        sum += values[i];
        ++count;
      }
    }
    if (count == 0) continue;
    const double mean = sum / count;
    const double nominal = (bit ? one_factor : zero_factor) * pulse;
    if (std::fabs(mean - nominal) > nominal * kShapeTolerance) return false;
    for (size_t i = 0; i < values.size(); ++i) {
      if (bits[i] == bit && std::fabs(values[i] - mean) > mean * kGroupTolerance) return false;
    }
  }
  return true;
}

// Non-inverted: pairs (+high, -low), then +sync.high, then gap = -sync.low.
// Inverted:     +sync.low head, then pairs (-high, +low), then gap = -sync.high.
// The pulse comes from the frame's own durations: receivers distort pulses and
// some remotes' gaps are not exactly the protocol's multiple, so the gap is
// only checked within kGapTolerance.
bool tryProtocol(const std::vector<int32_t>& segment, const RcSwitchProtocol& p, Match& match) {
  if (segment.size() < 2) return false;
  const size_t n = segment.size() - 1;  // durations before the gap
  if (n % 2 == 0) return false;
  const int bits = static_cast<int>((n - 1) / 2);
  if (bits < kMinBits || bits > kMaxBits) return false;
  const int32_t gap = segment.back();
  if (gap > -kGapUs) return false;
  const int32_t extra = p.inverted ? segment[0] : segment[n - 1];
  if (extra <= 0) return false;

  const size_t first = p.inverted ? 1 : 0;
  std::vector<double> firsts(bits);
  std::vector<double> seconds(bits);
  for (int i = 0; i < bits; ++i) {
    const int32_t a = segment[first + 2 * i];
    const int32_t b = segment[first + 2 * i + 1];
    if (p.inverted ? (a >= 0 || b <= 0) : (a <= 0 || b >= 0)) return false;
    firsts[i] = std::abs(a);
    seconds[i] = std::abs(b);
  }
  std::vector<bool> values;
  if (!classify(firsts, seconds, p, values)) return false;

  const int extraFactor = p.inverted ? p.sync.low : p.sync.high;
  const int gapFactor = p.inverted ? p.sync.high : p.sync.low;
  double total = extra;
  double units = extraFactor;
  for (int i = 0; i < bits; ++i) {
    const HighLow& symbol = values[i] ? p.one : p.zero;
    units += symbol.high + symbol.low;
    total += firsts[i] + seconds[i];
  }
  const double pulse = total / units;
  if (!groupsHold(firsts, values, p.zero.high, p.one.high, pulse) ||
      !groupsHold(seconds, values, p.zero.low, p.one.low, pulse)) {
    return false;
  }

  Match m;
  if (!near(extra, extraFactor * pulse, pulse, m.score)) return false;
  for (int i = 0; i < bits; ++i) {
    const HighLow& symbol = values[i] ? p.one : p.zero;
    m.score += std::fabs(firsts[i] - symbol.high * pulse) / pulse;
    m.score += std::fabs(seconds[i] - symbol.low * pulse) / pulse;
    m.key = (m.key << 1) | (values[i] ? 1u : 0u);
  }
  const double expectedGap = gapFactor * pulse;
  const double gapDiff = std::fabs(-static_cast<double>(gap) - expectedGap);
  if (gapDiff > expectedGap * kGapTolerance) return false;
  m.score += gapDiff / pulse;
  m.bits = bits;
  m.te_us = static_cast<int>(std::lround(pulse));
  match = m;
  return true;
}

bool withinWindow(int te_us, int nominal_us) { return std::abs(te_us - nominal_us) <= nominal_us * kNamedWindow; }

}  // namespace

bool sameKey(const Code& a, const Code& b) {
  return a.protocol == b.protocol && a.rcswitch_protocol == b.rcswitch_protocol && a.bits == b.bits &&
         a.key == b.key;
}

bool decodeSegment(const std::vector<int32_t>& segment, Code& out) {
  int bestProtocol = 0;
  Match best;
  for (int i = 0; i < kProtocolCount; ++i) {
    Match match;
    if (tryProtocol(segment, kProtocols[i], match) && (bestProtocol == 0 || match.score < best.score)) {
      bestProtocol = i + 1;
      best = match;
    }
  }
  if (bestProtocol == 0) return false;

  Code code{sig::Protocol::RcSwitch, bestProtocol, best.bits, best.key, best.te_us};
  if (bestProtocol == 1) {
    code.protocol = sig::Protocol::Princeton;
  } else if ((bestProtocol == 11 || bestProtocol == 12) && best.bits <= kMaxNamedBits) {
    // The inverted 36:1 pattern is exactly CAME and Nice FLO.
    if (withinWindow(best.te_us, kCamePulseUs)) {
      code.protocol = sig::Protocol::Came;
      code.rcswitch_protocol = 0;
    } else if (withinWindow(best.te_us, kNiceFloPulseUs)) {
      code.protocol = sig::Protocol::NiceFlo;
      code.rcswitch_protocol = 0;
    }
  }
  out = code;
  return true;
}

}  // namespace learn
