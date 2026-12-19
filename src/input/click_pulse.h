// Turns key events reported after release (the AXP192 power key on the
// M5StickC Plus) into a pressed level for PressTracker and NewPressDetector.
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <cstdint>

class ClickPulse {
 public:
  // press_ms: how long each synthetic press lasts; gap_ms: the release
  // between two of them.
  ClickPulse(uint32_t press_ms, uint32_t gap_ms);

  // One more press to play back.
  void click(uint32_t now_ms);

  // The level now; advances the playback. A queued press starts at the first
  // call made while no press or gap is running and lasts press_ms from that
  // call. After a press, the gap starts at the first call that returns false
  // and lasts gap_ms. Every click becomes exactly one press, however late the
  // calls. Wrap-safe: only differences of now_ms values are used.
  bool pressed(uint32_t now_ms);

 private:
  enum class State { Idle, Pressing, Gap };

  uint32_t press_ms_;
  uint32_t gap_ms_;
  uint32_t queued_ = 0;  // clicks whose press has not started yet
  State state_ = State::Idle;
  uint32_t started_ms_ = 0;  // when the current press or gap started
};
