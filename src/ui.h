// Screens drawn on the 135x240 portrait display, tricorder style.
#pragma once

#include <Arduino.h>

#include <vector>

#include "input/menu_model.h"

constexpr int UI_VISIBLE_ROWS = 8;

void uiBegin();  // portrait, full-screen canvas, moderate brightness

void uiDrawRemote(const std::vector<String>& names, const MenuModel& menu, uint32_t ms_left, uint32_t hold_b_ms,
                  int battery_pct, bool battery_low);

// Full-screen status: title in `color`, body word-wrapped below.
void uiDrawMessage(const char* title, const String& body, uint16_t color);

// Learn mode screen: status title in `color`, body (lines split on '\n',
// word-wrapped), a button hint, and the idle countdown on LEARN_IDLE_MS.
struct LearnScreen {
  const char* title;
  uint16_t color;
  String body;
  String hint;
};
void uiDrawLearn(const LearnScreen& screen, uint32_t ms_left, uint32_t hold_b_ms, int battery_pct, bool battery_low);

// Wi-Fi setup screen: QR to join the network while no phone is connected,
// QR of the page URL once one is.
void uiDrawAp(const String& ssid, const String& pass, const String& url, int clients);
