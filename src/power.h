// Power control and battery status (M5Unified handles both boards).
#pragma once

// Plus2: cuts power via the hold pin (G4); on USB power it deep-sleeps
// instead, waking on the power button. Plus: the AXP192 cuts power.
// Does not return on battery.
void powerOffNow();

int batteryPercent();
bool batteryLow();
