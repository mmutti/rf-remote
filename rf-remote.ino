// RF Remote: gate opener firmware for M5StickC Plus2 or Plus + M5 RF433T (SYN115).
// With the M5 RF433R attached instead, it boots into learn mode.

#include <M5Unified.h>

#include <algorithm>

#include "src/board.h"
#include "src/codes.h"
#include "src/config.h"
#include "src/input/idle.h"
#include "src/input/menu_model.h"
#include "src/input/new_press.h"
#include "src/input/press_tracker.h"
#include "src/learn/listener.h"
#include "src/learn_mode.h"
#include "src/portal.h"
#include "src/power.h"
#include "src/power_key.h"
#include "src/radio.h"
#include "src/receiver.h"
#include "src/sender.h"
#include "src/sound.h"
#include "src/ui.h"

enum class Mode { Remote, Ap, Learn };

static Mode mode = Mode::Remote;
static Mode homeMode = Mode::Remote;  // where leaving Wi-Fi setup returns
static PressTracker upButton(LONG_PRESS_MS, false);
static PressTracker downButton(LONG_PRESS_MS, false);
static MenuModel menu(UI_VISIBLE_ROWS);
static std::vector<String> fileNames;
static std::vector<String> displayNames;
static uint32_t lastActivityMs = 0;

// Reloads the code list, keeping `preferred` selected when present, else the
// last sent gate (for example when `preferred` was deleted).
static void reloadCodes(const String& preferred) {
  fileNames = codesList();
  displayNames.clear();
  for (const String& name : fileNames) displayNames.push_back(codesDisplayName(name));
  menu.setItems(static_cast<int>(fileNames.size()), preferredIndex(fileNames, preferred, codesLastSent()));
}

static String selectedFileName() {
  return menu.count() > 0 ? fileNames[menu.selected()] : codesLastSent();
}

static void drawAp() { uiDrawAp(portalSsid(), portalPassword(), portalUrl(), portalClientCount()); }

static void enterAp() {
  if (mode == Mode::Learn) learnLeave();
  codesForgetRenames();
  portalStart();
  mode = Mode::Ap;
  drawAp();
  soundPlay(Cue::WifiOn);
}

static void exitAp(uint32_t now) {
  String keep = codesRenamedName(selectedFileName());  // the page may have renamed it
  portalStop();
  soundPlay(Cue::WifiOff);
  if (homeMode == Mode::Learn) {
    learnEnter();
    mode = Mode::Learn;
  } else {
    reloadCodes(keep);
    mode = Mode::Remote;
  }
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

// Learn mode: B long press opens Wi-Fi setup; A and B short drive the session.
static void loopLearn(PressEvent down, bool aPressed, uint32_t now) {
  if (down == PressEvent::Long) {
    enterAp();
    return;
  }
  if (learnStep(aPressed, down == PressEvent::Short, now)) lastActivityMs = millis();
  now = millis();  // after any blocking sound
  uint32_t idle = elapsedSince(now, lastActivityMs);
  if (idle >= LEARN_IDLE_MS) {
    if (soundPlay(Cue::PowerOff)) {
      learnLeave();
      powerOffNow();
    }
    now = lastActivityMs = millis();  // a press stopped the power-off sound: stay on
    idle = 0;
  }
  static uint32_t lastDrawMs = 0;
  if (now - lastDrawMs >= 100) {
    lastDrawMs = now;
    learnDraw(idle < LEARN_IDLE_MS ? LEARN_IDLE_MS - idle : 0, downButton.heldMs(now));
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
    if (soundPlay(Cue::Error)) delay(1500);  // a press stops the sound and skips the wait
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
  if (soundPlay(Cue::Sent)) delay(250);  // a press stops the sound and skips the wait
}

// A button released and pressed again while a sound blocked the loop looks to
// M5 (and so to the trackers) like one long hold. Report the release: the new
// press is then seen one update later and acts as usual.
static void catchUpReleases() {
  const uint8_t released = soundTakeReleases();
  const uint32_t now = millis();
  if ((released & kBtnA) && M5.BtnA.isPressed()) M5.BtnA.setRawState(now, false);
  if ((released & kBtnB) && M5.BtnB.isPressed()) M5.BtnB.setRawState(now, false);
  if ((released & kBtnPwr) && M5.BtnPWR.isPressed()) M5.BtnPWR.setRawState(now, false);
}

void setup() {
  radioBegin();  // first: keep the RF data line low from the earliest moment
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  cfg.internal_imu = false;
  cfg.internal_mic = false;
  cfg.internal_spk = false;  // the buzzer is driven directly by src/sound.cpp
  cfg.pmic_button = !BOARD_POWER_KEY_ON_PMIC;  // Plus: src/power_key.cpp is the only reader
  M5.begin(cfg);
  powerKeyBegin(millis());
  radioBegin();  // again: M5.begin() may reconfigure the Grove pins
  M5.update();
  const int edges = receiverCountEdges(RECEIVER_PROBE_MS);
  const bool learnMode = learn::receiverPresent(edges) || M5.BtnA.isPressed();  // A held: manual
  if (!learnMode) radioBegin();  // the probe made PIN_RF_RX an input: it is PIN_RF_TX if set to 33
  soundBegin();
  uiBegin();
  codesBegin();
  soundsLoad();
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
  // Arm the trackers now, from the buttons read above, so a press that stops
  // the start-up sound counts. No new M5.update() here: it would use up the
  // edge of an A press made during start-up. A button still held (the
  // power-on press) is caught up by catchUpReleases() once released.
  upButton.update(M5.BtnPWR.isPressed(), millis());
  downButton.update(M5.BtnB.isPressed(), millis());
  if (learnMode) {
    homeMode = mode = Mode::Learn;
    learnEnter();
    Serial.printf("RF Remote started on %s in learn mode (%d edges)\n", BOARD_NAME, edges);
    soundPlay(Cue::LearnOn);
  } else {
    Serial.printf("RF Remote started on %s, %u codes\n", BOARD_NAME, static_cast<unsigned>(fileNames.size()));
    soundPlay(Cue::PowerOn);
  }
  lastActivityMs = millis();
}

void loop() {
  catchUpReleases();
  M5.update();
  powerKeyUpdate(millis());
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
  if (mode == Mode::Learn) {
    loopLearn(down, sendPressed, now);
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
    if (soundPlay(Cue::PowerOff)) powerOffNow();
    now = lastActivityMs = millis();  // a press stopped the power-off sound: stay on
    idle = 0;
    changed = true;
  }

  static uint32_t lastDrawMs = 0;
  if (changed || now - lastDrawMs >= 100) {
    lastDrawMs = now;
    uiDrawRemote(displayNames, menu, idle < REMOTE_IDLE_MS ? REMOTE_IDLE_MS - idle : 0, downButton.heldMs(now), batteryPercent(), batteryLow());
  }
  delay(10);
}
