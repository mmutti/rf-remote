// Pins, timeouts and limits for the RF Remote firmware.
#pragma once

#include <cstddef>
#include <cstdint>

// RF433T (SYN115) data line on the Grove port (yellow wire).
constexpr int PIN_RF_TX = 32;
// RF433R data output on the Grove port (white wire); also used to detect the
// receiver at boot (it outputs continuous noise).
constexpr int PIN_RF_RX = 33;
constexpr uint32_t RECEIVER_PROBE_MS = 100;

constexpr uint32_t REMOTE_IDLE_MS = 10000;  // power off after this long without input
constexpr uint32_t AP_IDLE_MS = 600000;     // leave Wi-Fi setup after 10 minutes idle
constexpr uint32_t LEARN_IDLE_MS = 120000;  // learn mode: power off after 2 minutes without activity
constexpr uint32_t LONG_PRESS_MS = 2000;    // side button B hold toggling Wi-Fi setup
constexpr uint32_t HOLD_HINT_MS = 500;      // show the hold progress bar after this
constexpr uint32_t LOW_BATTERY_MV = 3450;
constexpr int PIN_BUZZER = 2;               // on-board buzzer, both boards
constexpr uint8_t SOUND_VOLUME = 204;       // 80% of a full square wave
constexpr int PIN_BTN_A = 37;               // front button, active low
constexpr int PIN_BTN_B = 39;               // side button, active low
// Power button, active low. Plus2 only: on the Plus the power key is on the AXP192.
constexpr int PIN_BTN_PWR = 35;

// Power key on the Plus (AXP192, see src/power_key.h).
constexpr uint32_t POWER_KEY_POLL_MS = 5;            // AXP192 read interval
constexpr uint32_t POWER_KEY_PULSE_MS = 100;         // synthetic press per click
constexpr uint32_t POWER_KEY_GAP_MS = 50;            // release between two synthetic presses
// Clicks read this soon after start would be the power-on press. 0: measured on
// the Plus (2026-12-19), the power-on press leaves no event in the AXP192.
constexpr uint32_t POWER_KEY_BOOT_IGNORE_MS = 0;

// Custom sounds file (RTTTL) and its limits.
constexpr const char* SOUNDS_PATH = "/sounds.txt";
constexpr size_t MAX_SOUNDS_BYTES = 8 * 1024;
constexpr uint32_t MAX_CUE_MS = 10000;      // per cue, rests included
// Heard plays while learn mode waits for the second press; the receiver buffer
// holds about 0.45 s of noise, so a longer Heard would lose that press.
constexpr uint32_t MAX_HEARD_MS = 400;
constexpr size_t MAX_CUE_NOTES = 256;
constexpr uint32_t MIN_NOTE_MS = 10;

constexpr uint32_t MAX_SEND_MS = 30000;     // reject codes whose single send lasts longer

constexpr size_t MAX_UPLOAD_BYTES = 200 * 1024;
constexpr const char* CODES_DIR = "/codes";
