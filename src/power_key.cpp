#include "power_key.h"

#include <M5Unified.h>

#include "board.h"
#include "config.h"
#include "input/click_pulse.h"

namespace {

constexpr uint8_t kShortPress = 0x02;  // AXP192 reg 0x46 bit: short press since the last read

ClickPulse pulse(POWER_KEY_PULSE_MS, POWER_KEY_GAP_MS);
uint32_t beginMs = 0;
uint32_t lastReadMs = 0;

// Reads (and so clears) the AXP192 key report; a short press becomes a click
// unless it is discarded or comes too soon after start (the power-on press).
void readPmicKey(uint32_t now_ms, bool discard) {
  lastReadMs = now_ms;
  const uint8_t state = M5.Power.getKeyState();
  if (state == 0) return;
  const bool isShort = (state & kShortPress) != 0;
  const bool counted = !discard && isShort && now_ms - beginMs >= POWER_KEY_BOOT_IGNORE_MS;
  if (counted) pulse.click(now_ms);
  Serial.printf("Power key: %s at %lu ms%s\n", isShort ? "short" : "long",
                static_cast<unsigned long>(now_ms), counted ? "" : " (ignored)");
}

void poll(uint32_t now_ms) {
  if (now_ms - lastReadMs >= POWER_KEY_POLL_MS) readPmicKey(now_ms, false);
}

}  // namespace

void powerKeyBegin(uint32_t now_ms) {
  beginMs = now_ms;
  if (BOARD_POWER_KEY_ON_PMIC) {
    readPmicKey(now_ms, true);
  } else {
    pinMode(PIN_BTN_PWR, INPUT);
  }
}

void powerKeyUpdate(uint32_t now_ms) {
  if (!BOARD_POWER_KEY_ON_PMIC) return;  // M5Unified drives M5.BtnPWR from GPIO35
  poll(now_ms);
  M5.BtnPWR.setRawState(now_ms, pulse.pressed(now_ms));
}

bool powerKeyDown(uint32_t now_ms) {
  if (!BOARD_POWER_KEY_ON_PMIC) return digitalRead(PIN_BTN_PWR) == LOW;
  poll(now_ms);
  return pulse.pressed(now_ms);
}
