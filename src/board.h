// Board-specific facts, picked by the arduino-cli board (the Makefile's BOARD).
// Firmware only: host tests include config.h, never this file.
#pragma once

#if defined(ARDUINO_M5STACK_STICKC_PLUS2)
constexpr bool BOARD_POWER_KEY_ON_PMIC = false;  // power key on GPIO35
constexpr const char* BOARD_NAME = "M5StickC Plus2";
#elif defined(ARDUINO_M5STACK_STICKC_PLUS)
constexpr bool BOARD_POWER_KEY_ON_PMIC = true;  // power key on the AXP192
constexpr const char* BOARD_NAME = "M5StickC Plus";
#else
#error "Unsupported board: build with BOARD=plus2 or BOARD=plus (see Makefile)"
#endif
