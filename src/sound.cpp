#include "sound.h"

#include <Arduino.h>

#include "audio/tone.h"
#include "config.h"

namespace {

constexpr uint8_t kResolutionBits = 8;

void silence() {
  ledcDetach(PIN_BUZZER);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
}

}  // namespace

void soundBegin() { silence(); }

void soundPlay(Cue cue) {
  const uint32_t duty = toneDuty(SOUND_VOLUME, kResolutionBits);
  for (const Note& note : cueNotes(cue)) {
    // ledcAttach picks a free channel and timer. A fixed channel is unsafe:
    // under core 3.x M5GFX auto-assigns the backlight to channel 0 (256 Hz).
    bool attached = ledcAttach(PIN_BUZZER, note.freq_hz, kResolutionBits);
    if (attached) {
      ledcWrite(PIN_BUZZER, duty);
      delay(note.ms);
      silence();
    }
    delay(kNoteGapMs);
  }
}
