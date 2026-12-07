// Plays buzzer cues on the Plus2 buzzer (G2) as LEDC square waves.
// (M5Unified's speaker drives the buzzer with 1-bit delta-sigma audio, which
// crackles; a plain square wave, as Bruce uses, sounds clean.)
#pragma once

#include "audio/cues.h"

void soundBegin();  // buzzer pin low, silent

// Plays the cue to completion. Never call while the radio is transmitting.
void soundPlay(Cue cue);
