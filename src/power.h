// Power control and battery status for the M5StickC Plus2.
#pragma once

// Cuts power via the hold pin (G4); on USB power it deep-sleeps instead,
// waking on the power button. Does not return on battery.
void powerOffNow();

int batteryPercent();
bool batteryLow();
