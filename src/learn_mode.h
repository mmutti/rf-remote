// Learn mode: receiver -> listener -> two-press session -> sounds, screen, storage.
#pragma once

#include <cstdint>

void learnEnter();  // start capturing; session back to listening
void learnLeave();  // stop capturing (Wi-Fi setup, power off)

// One loop step. a_pressed: A was pressed; b_short: B short press.
// Returns true when something happened (counts as activity).
bool learnStep(bool a_pressed, bool b_short, uint32_t now_ms);

void learnDraw(uint32_t ms_left, uint32_t hold_b_ms);
