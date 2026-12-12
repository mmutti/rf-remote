#include "new_press.h"

void NewPressDetector::begin(uint8_t pressed, uint32_t now_ms) {
  for (int i = 0; i < kButtonCount; ++i) {
    armed_[i] = (pressed & (1u << i)) == 0;
    down_[i] = false;
    down_since_[i] = now_ms;
  }
}

uint8_t NewPressDetector::seenReleased() const {
  uint8_t mask = 0;
  for (int i = 0; i < kButtonCount; ++i) {
    if (armed_[i]) mask |= static_cast<uint8_t>(1u << i);
  }
  return mask;
}

bool NewPressDetector::update(uint8_t pressed, uint32_t now_ms) {
  bool fired = false;
  for (int i = 0; i < kButtonCount; ++i) {
    if ((pressed & (1u << i)) == 0) {
      armed_[i] = true;
      down_[i] = false;
      continue;
    }
    if (!armed_[i]) continue;
    if (!down_[i]) {
      down_[i] = true;
      down_since_[i] = now_ms;
    }
    if (now_ms - down_since_[i] >= kNewPressMs) fired = true;
  }
  return fired;
}
