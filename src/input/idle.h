// Idle-time arithmetic and stuck-button guards. Pure C++17 (host-tested).
#pragma once

#include <cstdint>

// Extra time a held button keeps counting as activity after the long-press threshold.
constexpr uint32_t kHoldGraceMs = 3000;
// Longest time holding the send button keeps repeating a code.
constexpr uint32_t kMaxHoldSendMs = 30000;

// Milliseconds from `then` to `now`, wrap-safe; 0 when `then` is after `now`.
uint32_t elapsedSince(uint32_t now, uint32_t then);

// A held button counts as activity only up to long_ms + kHoldGraceMs, so a
// button stuck in a pocket cannot keep the device on.
bool holdIsActivity(uint32_t held_ms, uint32_t long_ms);

// Whether a held send button should transmit again.
bool shouldRepeatSend(bool held, uint32_t elapsed_ms);
