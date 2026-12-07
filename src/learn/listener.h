// Turns the receiver's duration stream into presses: segments between gaps,
// decoded codes, RAW fallback. Pure C++17: no Arduino headers (host-tested).
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include "decoder.h"

namespace learn {

// Edges counted on the receiver pin in 100 ms at boot: the RF433R outputs
// continuous noise (~900 edges), the RF433T or nothing gives 0.
constexpr int kReceiverMinEdges = 50;
constexpr bool receiverPresent(int edges_in_100ms) { return edges_in_100ms >= kReceiverMinEdges; }

constexpr size_t kMinSegmentDurations = 8;   // before the gap
constexpr size_t kMaxOpenDurations = 512;    // noise never closes a segment
constexpr uint64_t kPressEndUs = 300000;     // fed time without a valid segment
constexpr size_t kMinRawSegments = 3;
constexpr size_t kMinRawDurations = 16;      // before the gap
constexpr int32_t kMinRawPulseUs = 80;       // a segment with a shorter pulse is noise
constexpr size_t kRawCountSlack = 2;
constexpr size_t kMaxRawDurations = 2000;
constexpr size_t kMaxStoredDurations = 4000;  // segments kept per press for RAW and the log

struct Capture {
  enum class Kind { None, Key, Raw } kind = Kind::None;
  Code code{};                          // Key
  std::vector<int32_t> raw;             // Raw: segments with their gaps
  bool raw_cleaned = false;             // Raw: one frame repeated, lengths cleaned (raw_cleaner.h)
  std::vector<int32_t> representative;  // a segment with the modal duration count, gap included
                                        // (from the RAW run for Raw, else from all valid segments)
  int segments = 0;                     // valid segments in the press (log)
};

class Listener {
 public:
  void feed(int32_t duration_us);  // signed; merges same-sign neighbours
  bool takePress(Capture& out);    // true once per finished press (kind may be None)
  void reset();                    // drop the open segment and the current press

 private:
  struct KeyGroup {
    Code code;
    int count;
    int64_t te_sum;
  };

  void commit(int32_t duration_us);
  void closeSegment(int32_t gap_us);
  void finishPress();

  int32_t pending_ = 0;
  std::vector<int32_t> open_;
  std::vector<std::vector<int32_t>> stored_;
  size_t stored_durations_ = 0;
  std::vector<KeyGroup> groups_;
  int segments_ = 0;
  uint64_t since_segment_us_ = 0;
  std::deque<Capture> ready_;
};

// Two presses carry the same code: same decoded key, or RAW representatives of
// equal length agreeing on >= 90 % of positions. A rolling remote fails this.
bool sameCode(const Capture& a, const Capture& b);

}  // namespace learn
