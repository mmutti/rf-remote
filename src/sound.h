// Plays buzzer cues on the on-board buzzer (G2) as LEDC square waves.
// (M5Unified's speaker drives the buzzer with 1-bit delta-sigma audio, which
// crackles; a plain square wave, as Bruce uses, sounds clean.)
// Cues come from the custom sounds file when it has them, else built-in beeps.
#pragma once

#include "audio/cues.h"
#include "audio/sounds_file.h"

void soundBegin();  // buzzer pin low, silent

// Reads SOUNDS_PATH (LittleFS must be mounted); built-in beeps when the file
// is missing or invalid.
void soundsLoad();
bool soundsFilePresent();          // SOUNDS_PATH exists
const SoundsFile& soundsActive();  // what soundPlay() uses

// Plays the cue, blocking. A new button press stops it: returns true when it
// played to the end, false when a press stopped it. Never call while the
// radio is transmitting.
bool soundPlay(Cue cue);

// Buttons (kBtnA | kBtnB | kBtnPwr) seen released during the cues played since
// the last call. M5 reads the buttons only at M5.update(), so a release and a
// new press inside a cue look to it like one long hold: the main loop uses
// this to tell M5 about the release.
uint8_t soundTakeReleases();
