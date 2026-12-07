// Buzzer cues for eyes-free use. Pure C++17: no Arduino headers (host-tested).
#pragma once

#include <cstdint>
#include <vector>

enum class Cue {
  PowerOn, Up, Down, FirstGate, Sent, Error, PowerOff, WifiOn, WifiOff,
  LearnOn, Heard, Captured, Saved,  // learn mode
};

struct Note {
  uint16_t freq_hz;
  uint16_t ms;
};

// Silence between consecutive notes of a cue.
constexpr uint16_t kNoteGapMs = 30;

const std::vector<Note>& cueNotes(Cue cue);

// Cue for a selection move: FirstGate whenever the selection lands on the
// first gate (the landmark to count from), otherwise Up or Down.
Cue navigationCue(bool moved_up, int new_index);
