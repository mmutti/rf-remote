#include "idle.h"

uint32_t elapsedSince(uint32_t now, uint32_t then) {
  int32_t diff = static_cast<int32_t>(now - then);
  return diff > 0 ? static_cast<uint32_t>(diff) : 0;
}

bool holdIsActivity(uint32_t held_ms, uint32_t long_ms) { return held_ms > 0 && held_ms <= long_ms + kHoldGraceMs; }

bool shouldRepeatSend(bool held, uint32_t elapsed_ms) { return held && elapsed_ms < kMaxHoldSendMs; }
