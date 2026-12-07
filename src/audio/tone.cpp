#include "tone.h"

#include <cmath>

uint32_t toneDuty(uint8_t volume, uint8_t bits) {
  const double pi = std::acos(-1.0);
  double fraction = std::asin(volume / 255.0) / pi;  // 0 .. 0.5
  return static_cast<uint32_t>(std::lround(fraction * (1u << bits)));
}
