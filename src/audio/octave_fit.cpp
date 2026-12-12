#include "octave_fit.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int kMaxShift = 4;  // octaves tried each way

// Frequency of a note shifted by k octaves.
double shifted(uint16_t freq_hz, int k) { return std::ldexp(static_cast<double>(freq_hz), k); }

}  // namespace

int fitOctaves(const std::vector<Note>& notes) {
  // The k that puts the most sounding time inside the loud band; trying k in
  // order of growing |k| (0, -1, 1, -2, 2, ...) and keeping only a strictly
  // better total makes ties go to the smallest shift.
  int best_k = 0;
  uint32_t best_ms = 0;
  for (int step = 0; step <= 2 * kMaxShift; ++step) {
    const int k = step % 2 == 0 ? step / 2 : -(step + 1) / 2;
    uint32_t loud_ms = 0;
    for (const Note& note : notes) {
      if (note.freq_hz == 0) continue;
      const double freq = shifted(note.freq_hz, k);
      if (freq >= kLoudMinHz && freq <= kLoudMaxHz) loud_ms += note.ms;
    }
    if (loud_ms > best_ms) {
      best_ms = loud_ms;
      best_k = k;
    }
  }
  return best_k;
}

void shiftOctaves(std::vector<Note>& notes, int k) {
  for (Note& note : notes) {
    if (note.freq_hz == 0) continue;
    const long freq = std::lround(shifted(note.freq_hz, k));
    note.freq_hz = static_cast<uint16_t>(std::max(1L, std::min(65535L, freq)));
  }
}
