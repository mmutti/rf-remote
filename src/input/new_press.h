// Detects a new button press while a sound plays, so it can stop the sound.
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <cstdint>

// Button bits of the `pressed` masks.
constexpr uint8_t kBtnA = 1;
constexpr uint8_t kBtnB = 2;
constexpr uint8_t kBtnPwr = 4;
constexpr int kButtonCount = 3;

// A press must last this long to count (shorter ones are contact bounce).
constexpr uint32_t kNewPressMs = 10;

class NewPressDetector {
 public:
  // Starts watching. Buttons pressed now (the press that started the sound)
  // count only after they have been released.
  void begin(uint8_t pressed, uint32_t now_ms);

  // True once a new press has lasted kNewPressMs.
  bool update(uint8_t pressed, uint32_t now_ms);

  // Buttons seen released at any moment since begin(), as a mask.
  uint8_t seenReleased() const;

 private:
  bool armed_[kButtonCount] = {};
  bool down_[kButtonCount] = {};
  uint32_t down_since_[kButtonCount] = {};
};
