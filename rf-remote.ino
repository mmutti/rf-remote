// RF Remote: gate opener firmware for M5StickC Plus2 + M5 RF433T (SYN115).

#include <M5Unified.h>

#include <algorithm>

#include "src/codes.h"
#include "src/config.h"
#include "src/input/idle.h"
#include "src/input/menu_model.h"
#include "src/input/press_tracker.h"
#include "src/portal.h"
#include "src/power.h"
#include "src/radio.h"
#include "src/sender.h"
#include "src/sound.h"
#include "src/ui.h"

enum class Mode { Remote, Ap };

static Mode mode = Mode::Remote;
static PressTracker upButton(LONG_PRESS_MS, false);
static PressTracker downButton(LONG_PRESS_MS, false);
static MenuModel menu(UI_VISIBLE_ROWS);
static std::vector<String> fileNames;
static std::vector<String> displayNames;
static uint32_t lastActivityMs = 0;

// Reloads the code list, keeping `preferred` selected when present.
static void reloadCodes(const String& preferred) {
  fileNames = codesList();
  displayNames.clear();
  int selected = 0;
  for (size_t i = 0; i < fileNames.size(); ++i) {
    displayNames.push_back(codesDisplayName(fileNames[i]));
    if (fileNames[i] == preferred) selected = static_cast<int>(i);
  }
  menu.setItems(static_cast<int>(fileNames.size()), selected);
}

static String selectedFileName() {
  return menu.count() > 0 ? fileNames[menu.selected()] : codesLastSent();
}

static void drawAp() { uiDrawAp(portalSsid(), portalPassword(), portalUrl(), portalClientCount()); }

static void enterAp() {
  portalStart();
  mode = Mode::Ap;
  drawAp();
  soundPlay(Cue::WifiOn);
}

static void exitAp(uint32_t now) {
  String keep = selectedFileName();
  portalStop();
  soundPlay(Cue::WifiOff);
  reloadCodes(keep);
  mode = Mode::Remote;
  lastActivityMs = now;
}

// Wi-Fi setup: only the B long press (exit) and the idle timeout matter.
// Holding B does not count as activity here: a button stuck in a pocket must
// not keep Wi-Fi on.
static void loopAp(PressEvent down) {
  portalLoop();
  uint32_t now = millis();  // after portalLoop: request handlers update their activity time
  uint32_t idle = std::min(elapsedSince(now, lastActivityMs), elapsedSince(now, portalLastActivityMs()));
  if (down == PressEvent::Long || idle >= AP_IDLE_MS) {
    exitAp(now);
    return;
  }
  static int lastClients = -1;
  int clients = portalClientCount();
  if (clients != lastClients) {
    lastClients = clients;
    drawAp();
  }
}

// Sends the selected gate once, then again for as long as A stays held.
static void sendSelected() {
  if (menu.count() == 0) return;
  const String name = fileNames[menu.selected()];
  const String label = displayNames[menu.selected()];
  std::vector<int32_t> signal;
  String error;
  if (!senderLoad(name, signal, error)) {
    Serial.printf("Cannot send %s: %s\n", name.c_str(), error.c_str());
    uiDrawMessage("ERROR", error, TFT_RED);
    soundPlay(Cue::Error);
    delay(1500);
    return;
  }
  uiDrawMessage("SENDING", label, TFT_CYAN);
  uint32_t started = millis();
  do {
    radioTransmit(signal);
    M5.update();
  } while (shouldRepeatSend(M5.BtnA.isPressed(), millis() - started));
  codesSetLastSent(name);
  uiDrawMessage("SENT", label, TFT_GREEN);
  soundPlay(Cue::Sent);
  delay(250);
}

void setup() {
  radioBegin();  // first: keep the RF data line low from the earliest moment
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  cfg.internal_imu = false;
  cfg.internal_mic = false;
  cfg.internal_spk = false;  // the buzzer is driven directly by src/sound.cpp
  M5.begin(cfg);
  radioBegin();  // again: M5.begin() may reconfigure the Grove pins
  soundBegin();
  uiBegin();
  codesBegin();
  reloadCodes(codesLastSent());
  portalSetSendHandler([](const String& name, String& error) {
    std::vector<int32_t> signal;
    if (!senderLoad(name, signal, error)) {
      soundPlay(Cue::Error);
      return false;
    }
    radioTransmit(signal);
    soundPlay(Cue::Sent);
    return true;
  });
  lastActivityMs = millis();
  Serial.printf("RF Remote started, %u codes\n", static_cast<unsigned>(fileNames.size()));
  soundPlay(Cue::PowerOn);
  lastActivityMs = millis();
}

void loop() {
  M5.update();
  uint32_t now = millis();

  PressEvent up = upButton.update(M5.BtnPWR.isPressed(), now);
  PressEvent down = downButton.update(M5.BtnB.isPressed(), now);
  bool sendPressed = M5.BtnA.wasPressed();
  bool changed = false;

  bool event = up != PressEvent::None || down != PressEvent::None || sendPressed;
  bool briefHold = holdIsActivity(upButton.heldMs(now), LONG_PRESS_MS) ||
                   holdIsActivity(downButton.heldMs(now), LONG_PRESS_MS);
  if (event || (mode == Mode::Remote && briefHold)) lastActivityMs = now;

  if (mode == Mode::Ap) {
    loopAp(down);
    delay(2);
    return;
  }
  if (down == PressEvent::Long) {
    enterAp();
    return;
  }
  if (up == PressEvent::Short && menu.count() > 0) {
    menu.up();
    changed = true;
    soundPlay(navigationCue(true, menu.selected()));
  }
  if (down == PressEvent::Short && menu.count() > 0) {
    menu.down();
    changed = true;
    soundPlay(navigationCue(false, menu.selected()));
  }

  if (sendPressed) {
    sendSelected();
    now = millis();
    lastActivityMs = now;
    changed = true;
  }

  uint32_t idle = elapsedSince(now, lastActivityMs);
  if (idle >= REMOTE_IDLE_MS) {
    soundPlay(Cue::PowerOff);
    powerOffNow();
  }

  static uint32_t lastDrawMs = 0;
  if (changed || now - lastDrawMs >= 100) {
    lastDrawMs = now;
    uiDrawRemote(displayNames, menu, idle < REMOTE_IDLE_MS ? REMOTE_IDLE_MS - idle : 0, downButton.heldMs(now), batteryPercent(), batteryLow());
  }
  delay(10);
}
