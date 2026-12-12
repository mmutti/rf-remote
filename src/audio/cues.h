// Buzzer cues for eyes-free use. Pure C++17: no Arduino headers (host-tested).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class Cue {
  PowerOn, Up, Down, FirstGate, Sent, Error, PowerOff, WifiOn, WifiOff,
  LearnOn, Heard, Captured, Saved,  // learn mode
};

// Number of cues; Cue values are 0 .. kCueCount - 1 in declaration order.
constexpr int kCueCount = 13;

// The cue's name as written in the sounds file, e.g. "PowerOn".
const char* cueName(Cue cue);

// Finds a cue by name, ignoring case; false when no cue has that name.
bool cueFromName(const std::string& name, Cue& cue);

// Silence after each note of the built-in cues.
constexpr uint16_t kNoteGapMs = 30;

// One note: sounds for `ms` (silent when freq_hz is 0, a rest), then `gap_ms`
// of silence.
struct Note {
  uint16_t freq_hz;
  uint16_t ms;
  uint16_t gap_ms = kNoteGapMs;
};

const std::vector<Note>& cueNotes(Cue cue);

// Total playing time of a note list: every note's ms plus its gap.
uint32_t notesDurationMs(const std::vector<Note>& notes);

// Cue for a selection move: FirstGate whenever the selection lands on the
// first gate (the landmark to count from), otherwise Up or Down.
Cue navigationCue(bool moved_up, int new_index);
