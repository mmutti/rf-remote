#include "sound.h"

#include <Arduino.h>
#include <LittleFS.h>

#include <algorithm>

#include "audio/tone.h"
#include "codes.h"
#include "config.h"
#include "input/new_press.h"
#include "power_key.h"

namespace {

constexpr uint8_t kResolutionBits = 8;
constexpr uint32_t kPollMs = 5;  // how often the buttons are read while a cue plays

SoundsFile active;
uint8_t releasedDuringCues = 0;  // see soundTakeReleases()

void silence() {
  ledcDetach(PIN_BUZZER);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
}

// Read straight from the pins (and the power key module): M5.update() would
// consume the press edge that the main loop needs once the cue has stopped.
uint8_t readButtons() {
  uint8_t pressed = 0;
  if (digitalRead(PIN_BTN_A) == LOW) pressed |= kBtnA;
  if (digitalRead(PIN_BTN_B) == LOW) pressed |= kBtnB;
  if (powerKeyDown(millis())) pressed |= kBtnPwr;
  return pressed;
}

// Waits `ms` while watching the buttons; false as soon as a new press is seen.
bool waitWatching(uint32_t ms, NewPressDetector& presses) {
  const uint32_t start = millis();
  while (true) {
    const uint32_t now = millis();
    if (presses.update(readButtons(), now)) return false;
    const uint32_t elapsed = now - start;
    if (elapsed >= ms) return true;
    delay(std::min(kPollMs, ms - elapsed));
  }
}

// Plays the notes; false as soon as a new press is seen.
bool playNotes(const std::vector<Note>& notes, NewPressDetector& presses) {
  const uint32_t duty = toneDuty(SOUND_VOLUME, kResolutionBits);
  for (const Note& note : notes) {
    // ledcAttach picks a free channel and timer. A fixed channel is unsafe:
    // under core 3.x M5GFX auto-assigns the backlight to channel 0 (256 Hz).
    bool attached = note.freq_hz != 0 && ledcAttach(PIN_BUZZER, note.freq_hz, kResolutionBits);
    if (attached) ledcWrite(PIN_BUZZER, duty);
    bool finished = waitWatching(note.ms, presses);
    if (attached) silence();
    if (!finished || !waitWatching(note.gap_ms, presses)) return false;
  }
  return true;
}

}  // namespace

void soundBegin() {
  pinMode(PIN_BTN_A, INPUT);
  pinMode(PIN_BTN_B, INPUT);
  silence();
}

bool soundsFilePresent() { return LittleFS.exists(SOUNDS_PATH); }

const SoundsFile& soundsActive() { return active; }

void soundsLoad() {
  active = SoundsFile();
  if (!soundsFilePresent()) {
    Serial.println("Sounds: no file, using built-in beeps");
    return;
  }
  std::string text;
  if (!fsReadText(SOUNDS_PATH, text)) {
    Serial.println("Sounds: cannot read the file, using built-in beeps");
    return;
  }
  SoundsParse parsed = parseSoundsFile(text);
  if (!parsed.ok) {
    Serial.printf("Sounds: %s, using built-in beeps\n", parsed.error.c_str());
    return;
  }
  active = std::move(parsed.file);
  Serial.printf("Sounds: %d custom cues\n", active.customCount());
}

bool soundPlay(Cue cue) {
  NewPressDetector presses;
  presses.begin(readButtons(), millis());
  const bool finished = playNotes(active.notes(cue), presses);
  releasedDuringCues |= presses.seenReleased();
  return finished;
}

uint8_t soundTakeReleases() {
  const uint8_t released = releasedDuringCues;
  releasedDuringCues = 0;
  return released;
}

