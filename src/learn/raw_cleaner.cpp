#include "raw_cleaner.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>

#include "decoder.h"
#include "listener.h"

namespace learn {
namespace {

struct Frame {
  std::vector<int32_t> durations;  // before the gap, HIGH first
  int32_t gap;
};

// Durations after the last gap belong to no complete frame and are dropped.
std::vector<Frame> splitFrames(const std::vector<int32_t>& raw) {
  std::vector<Frame> frames;
  std::vector<int32_t> current;
  for (int32_t d : raw) {
    if (d <= -kGapUs) {
      frames.push_back({current, d});
      current.clear();
    } else {
      current.push_back(d);
    }
  }
  return frames;
}

int32_t median(std::vector<int32_t> values) {
  std::nth_element(values.begin(), values.begin() + values.size() / 2, values.end());
  return values[values.size() / 2];
}

// The lengths one level uses, ascending.
struct Classes {
  std::vector<double> means;
  bool valid = true;  // every length within kClassTolerance of its class mean

  int classOf(double length) const {  // nearest by ratio
    int best = 0;
    double bestDistance = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < means.size(); ++i) {
      const double distance = std::fabs(std::log(length / means[i]));
      if (distance < bestDistance) {
        best = static_cast<int>(i);
        bestDistance = distance;
      }
    }
    return best;
  }
};

Classes classify(std::vector<double> lengths) {
  Classes classes;
  if (lengths.empty()) return classes;
  std::sort(lengths.begin(), lengths.end());
  std::vector<std::vector<double>> groups{{lengths[0]}};
  for (size_t i = 1; i < lengths.size(); ++i) {
    if (lengths[i] > lengths[i - 1] * kClassSplit) groups.emplace_back();
    groups.back().push_back(lengths[i]);
  }
  for (const std::vector<double>& group : groups) {
    double sum = 0;
    for (double length : group) sum += length;
    const double mean = sum / group.size();
    for (double length : group) {
      if (std::fabs(length - mean) > mean * kClassTolerance) classes.valid = false;
    }
    classes.means.push_back(mean);
  }
  return classes;
}

// The receiver lengthens every HIGH and shortens every LOW by about the same
// amount, and most codes use the same lengths on both levels: half the
// difference of HIGH and LOW classes paired by rank. 0 when the levels have a
// different number of classes, the pairs disagree, or the offset is too large
// to be the receiver's (rc-switch protocol 3 uses 4/9 TE HIGHs, 6/11 TE LOWs).
double receiverOffset(const Classes& highs, const Classes& lows) {
  const size_t n = highs.means.size();
  if (n == 0 || n != lows.means.size()) return 0;
  double sum = 0;
  for (size_t i = 0; i < n; ++i) sum += (highs.means[i] - lows.means[i]) / 2;
  const double offset = sum / n;
  for (size_t i = 0; i < n; ++i) {
    const double own = (highs.means[i] - lows.means[i]) / 2;
    if (std::fabs(own - offset) > std::max(kOffsetSlackUs, std::fabs(offset) * kOffsetAgreement)) return 0;
  }
  const double shortest = (highs.means[0] + lows.means[0]) / 2;
  const bool receivers = std::fabs(offset) <= kMaxOffsetUs && std::fabs(offset) <= shortest * kMaxOffsetFraction;
  return receivers ? offset : 0;
}

}  // namespace

bool cleanRaw(const std::vector<int32_t>& raw, std::vector<int32_t>& out) {
  const std::vector<Frame> frames = splitFrames(raw);
  std::map<size_t, size_t> counts;
  for (const Frame& frame : frames) ++counts[frame.durations.size()];
  size_t length = 0;
  size_t most = 0;
  for (const auto& [size, count] : counts) {
    if (count > most) {
      length = size;
      most = count;
    }
  }
  if (length == 0) return false;

  std::vector<const Frame*> candidates;
  for (const Frame& frame : frames) {
    if (frame.durations.size() == length) candidates.push_back(&frame);
  }
  // The middle frame, position by position: drift and jitter average out.
  std::vector<int32_t> middle(length);
  for (size_t i = 0; i < length; ++i) {
    std::vector<int32_t> column;
    for (const Frame* frame : candidates) column.push_back(frame->durations[i]);
    middle[i] = median(column);
  }

  std::vector<double> highLengths;
  std::vector<double> lowLengths;
  for (int32_t d : middle) (d > 0 ? highLengths : lowLengths).push_back(std::abs(d));
  const Classes highs = classify(highLengths);
  const Classes lows = classify(lowLengths);
  if (!highs.valid || !lows.valid) return false;
  auto classesOf = [&](int32_t d) -> const Classes& { return d > 0 ? highs : lows; };
  std::vector<int> classAt(length);
  for (size_t i = 0; i < length; ++i) classAt[i] = classesOf(middle[i]).classOf(std::abs(middle[i]));

  // Frames with another class anywhere (another frame, a glitch) disagree.
  std::vector<int32_t> gaps;
  for (const Frame* frame : candidates) {
    bool agrees = true;
    for (size_t i = 0; i < length && agrees; ++i) {
      const int32_t d = frame->durations[i];
      agrees = classesOf(d).classOf(std::abs(d)) == classAt[i];
    }
    if (agrees) gaps.push_back(frame->gap);
  }
  // Measured over all frames: frames of another length are another frame too.
  if (gaps.size() < kMinRawSegments || gaps.size() < kMinAgreement * frames.size()) return false;

  const double offset = receiverOffset(highs, lows);
  std::vector<int32_t> frame;
  for (size_t i = 0; i < length; ++i) {
    const double mean = classesOf(middle[i]).means[classAt[i]];
    frame.push_back(middle[i] > 0 ? static_cast<int32_t>(std::lround(mean - offset))
                                  : -static_cast<int32_t>(std::lround(mean + offset)));
  }
  frame.push_back(median(gaps));
  const size_t repeats = std::min<size_t>(kCleanFrames, kMaxRawDurations / frame.size());
  if (repeats == 0) return false;
  out.clear();
  for (size_t r = 0; r < repeats; ++r) out.insert(out.end(), frame.begin(), frame.end());
  return true;
}

}  // namespace learn
