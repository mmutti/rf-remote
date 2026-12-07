// Square-wave buzzer volume. Pure C++17 (host-tested).
#pragma once

#include <cstdint>

// LEDC duty (out of 2^bits) whose fundamental has `volume`/255 of the
// amplitude of a 50% square wave: amplitude = sin(pi * duty).
uint32_t toneDuty(uint8_t volume, uint8_t bits);
