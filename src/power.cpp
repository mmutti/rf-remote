#include "power.h"

#include <M5Unified.h>

#include "config.h"
#include "radio.h"

void powerOffNow() {
  Serial.println("Power off");
  Serial.flush();
  radioHoldLowForSleep();
  M5.Power.powerOff();
}

int batteryPercent() { return M5.Power.getBatteryLevel(); }

bool batteryLow() { return M5.Power.getBatteryVoltage() < static_cast<int>(LOW_BATTERY_MV); }
