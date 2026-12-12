// Custom sounds file: one RTTTL melody per cue, written by hand. Pure C++17
// (host-tested). Format: docs/superpowers/specs/2026-12-12-custom-sounds-design.md
#pragma once

#include <array>
#include <string>
#include <vector>

#include "cues.h"

struct SoundsFile {
  bool fit = false;                                 // "fit=on": melodies moved into the loud band
  std::array<std::vector<Note>, kCueCount> custom;  // empty: the cue keeps its built-in beeps

  const std::vector<Note>& notes(Cue cue) const;    // custom melody, else cueNotes(cue)
  bool isCustom(Cue cue) const;
  int customCount() const;
};

struct SoundsParse {
  bool ok = false;
  std::string error;  // "line N: ..." or "line N (Cue): ..."; empty when ok
  SoundsFile file;    // empty unless ok
};

SoundsParse parseSoundsFile(const std::string& text);
