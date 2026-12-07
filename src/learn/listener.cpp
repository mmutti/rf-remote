#include "listener.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <utility>

#include "raw_cleaner.h"

namespace learn {
namespace {

constexpr double kRawMatchFraction = 0.9;
constexpr int32_t kRawMatchMinUs = 150;
constexpr double kRawMatchRelative = 0.35;

size_t countOf(const std::vector<int32_t>& segment) { return segment.size() - 1; }  // without the gap

size_t diff(size_t a, size_t b) { return a > b ? a - b : b - a; }

// Receiver noise has 5-50 µs pulses; frames of a remote, once the receiver
// has locked, do not.
bool clean(const std::vector<int32_t>& durations) {
  for (int32_t d : durations) {
    if (std::abs(d) < kMinRawPulseUs) return false;
  }
  return true;
}

// First segment in [begin, end) whose length is the most common one.
std::vector<int32_t> modalSegment(const std::vector<std::vector<int32_t>>& segments, size_t begin, size_t end) {
  std::map<size_t, int> counts;
  for (size_t i = begin; i < end; ++i) ++counts[segments[i].size()];
  size_t bestIndex = begin;
  int bestCount = 0;
  for (size_t i = begin; i < end; ++i) {
    int count = counts[segments[i].size()];
    if (count > bestCount) {
      bestCount = count;
      bestIndex = i;
    }
  }
  return begin < end ? segments[bestIndex] : std::vector<int32_t>{};
}

bool durationsMatch(int32_t a, int32_t b) {
  if ((a > 0) != (b > 0)) return false;
  const int32_t longer = std::max(std::abs(a), std::abs(b));
  const int32_t allowed = std::max(kRawMatchMinUs, static_cast<int32_t>(longer * kRawMatchRelative));
  return std::abs(a - b) <= allowed;
}

}  // namespace

void Listener::feed(int32_t duration_us) {
  if (duration_us == 0) return;
  if (pending_ != 0 && (pending_ > 0) == (duration_us > 0)) {
    pending_ += duration_us;  // a missed edge: same level continues
    return;
  }
  if (pending_ != 0) commit(pending_);
  pending_ = duration_us;
}

void Listener::commit(int32_t duration_us) {
  if (duration_us <= -kGapUs) {
    closeSegment(duration_us);
  } else {
    since_segment_us_ += static_cast<uint64_t>(std::abs(duration_us));
    open_.push_back(duration_us);
    if (open_.size() > kMaxOpenDurations) open_.clear();
  }
  if (segments_ > 0 && since_segment_us_ >= kPressEndUs) finishPress();
}

void Listener::closeSegment(int32_t gap_us) {
  // Noise closes a "segment" several times per second: it must neither start
  // nor prolong a press.
  if (open_.size() < kMinSegmentDurations || !clean(open_)) {
    since_segment_us_ += static_cast<uint64_t>(-static_cast<int64_t>(gap_us));
    open_.clear();
    return;
  }
  open_.push_back(gap_us);
  ++segments_;
  since_segment_us_ = 0;

  Code code{};
  if (decodeSegment(open_, code)) {
    auto group = std::find_if(groups_.begin(), groups_.end(), [&](const KeyGroup& g) { return sameKey(g.code, code); });
    if (group == groups_.end()) {
      groups_.push_back({code, 1, code.te_us});
    } else {
      ++group->count;
      group->te_sum += code.te_us;
    }
  }
  if (stored_durations_ + open_.size() <= kMaxStoredDurations) {
    stored_durations_ += open_.size();
    stored_.push_back(open_);
  }
  open_.clear();
}

void Listener::finishPress() {
  Capture capture;
  capture.segments = segments_;

  auto best = std::max_element(groups_.begin(), groups_.end(),
                               [](const KeyGroup& a, const KeyGroup& b) { return a.count < b.count; });
  if (best != groups_.end() && best->count >= 2) {
    capture.kind = Capture::Kind::Key;
    capture.code = best->code;
    capture.code.te_us = static_cast<int>(std::lround(static_cast<double>(best->te_sum) / best->count));
  }

  // Longest run of consecutive segments whose counts stay within the slack of the run's first.
  size_t runBegin = 0;
  size_t runEnd = 0;
  for (size_t begin = 0; begin < stored_.size();) {
    size_t end = begin;
    const size_t first = countOf(stored_[begin]);
    while (end < stored_.size() && countOf(stored_[end]) >= kMinRawDurations &&
           diff(countOf(stored_[end]), first) <= kRawCountSlack) {
      ++end;
    }
    if (end - begin > runEnd - runBegin) {
      runBegin = begin;
      runEnd = end;
    }
    begin = std::max(end, begin + 1);
  }

  if (capture.kind == Capture::Kind::None && runEnd - runBegin >= kMinRawSegments) {
    capture.kind = Capture::Kind::Raw;
    std::vector<int32_t> run;
    for (size_t i = runBegin; i < runEnd; ++i) {
      if (run.size() + stored_[i].size() > kMaxRawDurations) break;
      run.insert(run.end(), stored_[i].begin(), stored_[i].end());
    }
    capture.raw_cleaned = cleanRaw(run, capture.raw);
    if (!capture.raw_cleaned) capture.raw = std::move(run);
    capture.representative = modalSegment(stored_, runBegin, runEnd);
  } else {
    capture.representative = modalSegment(stored_, 0, stored_.size());
  }

  ready_.push_back(std::move(capture));
  stored_.clear();
  stored_durations_ = 0;
  groups_.clear();
  segments_ = 0;
  since_segment_us_ = 0;
}

bool Listener::takePress(Capture& out) {
  if (ready_.empty()) return false;
  out = std::move(ready_.front());
  ready_.pop_front();
  return true;
}

void Listener::reset() {
  pending_ = 0;
  open_.clear();
  stored_.clear();
  stored_durations_ = 0;
  groups_.clear();
  segments_ = 0;
  since_segment_us_ = 0;
}

bool sameCode(const Capture& a, const Capture& b) {
  if (a.kind != b.kind || a.kind == Capture::Kind::None) return false;
  if (a.kind == Capture::Kind::Key) return sameKey(a.code, b.code);
  const std::vector<int32_t>& x = a.representative;
  const std::vector<int32_t>& y = b.representative;
  if (x.empty() || x.size() != y.size()) return false;
  size_t matching = 0;
  for (size_t i = 0; i < x.size(); ++i) matching += durationsMatch(x[i], y[i]) ? 1 : 0;
  return matching >= kRawMatchFraction * x.size();
}

}  // namespace learn
