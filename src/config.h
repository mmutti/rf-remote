// Pins, timeouts and limits for the RF Remote firmware.
#pragma once

#include <cstddef>
#include <cstdint>

// RF433T (SYN115) data line on the Grove port (yellow wire).
constexpr int PIN_RF_TX = 32;

constexpr uint32_t REMOTE_IDLE_MS = 10000;  // power off after this long without input
constexpr uint32_t AP_IDLE_MS = 600000;     // leave Wi-Fi setup after 10 minutes idle
constexpr uint32_t LONG_PRESS_MS = 2000;    // side button B hold toggling Wi-Fi setup
constexpr uint32_t HOLD_HINT_MS = 500;      // show the hold progress bar after this
constexpr uint32_t LOW_BATTERY_MV = 3450;
constexpr int PIN_BUZZER = 2;               // Plus2 on-board buzzer
constexpr uint8_t SOUND_VOLUME = 204;       // 80% of a full square wave

constexpr uint32_t MAX_SEND_MS = 30000;     // reject codes whose single send lasts longer

constexpr size_t MAX_UPLOAD_BYTES = 200 * 1024;
constexpr const char* CODES_DIR = "/codes";
