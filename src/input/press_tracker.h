// Short/long press detection for one button, fed with raw pressed state.
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <cstdint>

enum class PressEvent { None, Short, Long };

class PressTracker {
 public:
  // long_ms: hold time that fires Long. armed=false ignores everything until
  // the button has been seen released once (e.g. the press that powered on).
  PressTracker(uint32_t long_ms, bool armed);

  // Short fires on release before long_ms; Long fires once when the hold
  // reaches long_ms, and its release then produces nothing.
  PressEvent update(bool pressed, uint32_t now_ms);

  // How long the current press has lasted; 0 when not held or not armed.
  uint32_t heldMs(uint32_t now_ms) const;

 private:
  uint32_t long_ms_;
  bool armed_;
  bool held_ = false;
  bool long_fired_ = false;
  uint32_t pressed_at_ = 0;
};
