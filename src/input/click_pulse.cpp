#include "click_pulse.h"

ClickPulse::ClickPulse(uint32_t press_ms, uint32_t gap_ms) : press_ms_(press_ms), gap_ms_(gap_ms) {}

void ClickPulse::click(uint32_t now_ms) {
  (void)now_ms;  // a press starts when pressed() is called, not when the click is read
  ++queued_;
}

bool ClickPulse::pressed(uint32_t now_ms) {
  switch (state_) {
    case State::Pressing:
      if (now_ms - started_ms_ < press_ms_) return true;
      state_ = State::Gap;  // the gap starts at the first call that sees the release
      started_ms_ = now_ms;
      return false;
    case State::Gap:
      if (now_ms - started_ms_ < gap_ms_) return false;
      state_ = State::Idle;
      break;
    case State::Idle:
      break;
  }
  if (queued_ == 0) return false;
  --queued_;
  state_ = State::Pressing;
  started_ms_ = now_ms;
  return true;
}
