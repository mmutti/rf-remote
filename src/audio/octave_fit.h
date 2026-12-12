// Octave shift that moves a melody into the buzzer's loud band. Pure C++17
// (host-tested).
#pragma once

#include <cstdint>
#include <vector>

#include "cues.h"

// The small piezo is loud only between these frequencies (inclusive).
constexpr uint16_t kLoudMinHz = 1500;
constexpr uint16_t kLoudMaxHz = 3500;

// The octave shift k (the melody then plays at freq × 2^k) that best fits the
// loud band. The same k applies to every note, so the tune stays intact.
int fitOctaves(const std::vector<Note>& notes);

// Multiplies every note's frequency by 2^k; rests and durations are untouched.
void shiftOctaves(std::vector<Note>& notes, int k);
