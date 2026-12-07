#include "press_tracker.h"

PressTracker::PressTracker(uint32_t long_ms, bool armed) : long_ms_(long_ms), armed_(armed) {}

PressEvent PressTracker::update(bool pressed, uint32_t now_ms) {
  if (!armed_) {
    if (!pressed) armed_ = true;
    return PressEvent::None;
  }
  if (pressed) {
    if (!held_) {
      held_ = true;
      long_fired_ = false;
      pressed_at_ = now_ms;
      return PressEvent::None;
    }
    if (!long_fired_ && now_ms - pressed_at_ >= long_ms_) {
      long_fired_ = true;
      return PressEvent::Long;
    }
    return PressEvent::None;
  }
  if (!held_) return PressEvent::None;
  held_ = false;
  return long_fired_ ? PressEvent::None : PressEvent::Short;
}

uint32_t PressTracker::heldMs(uint32_t now_ms) const { return held_ ? now_ms - pressed_at_ : 0; }
