// The power key, for the main loop (through M5.BtnPWR) and for sounds.
// Plus2: GPIO35, which M5Unified also reads into M5.BtnPWR.
// Plus: the AXP192 key. The chip reports a press only once released, and
// reading the report clears it, so this module is its only reader
// (M5.config().pmic_button = false) and turns each short press into a
// synthetic press (ClickPulse) that both users see.
#pragma once

#include <cstdint>

void powerKeyBegin(uint32_t now_ms);   // right after M5.begin()
void powerKeyUpdate(uint32_t now_ms);  // right after every M5.update() in loop()
bool powerKeyDown(uint32_t now_ms);    // level for readButtons()
