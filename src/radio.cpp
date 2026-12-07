#include "radio.h"

#include <M5Unified.h>

#include "config.h"

void radioBegin() {
  gpio_hold_dis(static_cast<gpio_num_t>(PIN_RF_TX));  // released from the power-off hold
  pinMode(PIN_RF_TX, OUTPUT);
  digitalWrite(PIN_RF_TX, LOW);
}

void radioHoldLowForSleep() {
  digitalWrite(PIN_RF_TX, LOW);
  gpio_hold_en(static_cast<gpio_num_t>(PIN_RF_TX));  // G32 is an RTC pad: held through deep sleep
}

void radioTransmit(const std::vector<int32_t>& durations) {
  M5.Power.setLed(255);
  uint32_t started = micros();
  for (int32_t duration : durations) {
    digitalWrite(PIN_RF_TX, duration > 0 ? HIGH : LOW);
    delayMicroseconds(duration > 0 ? duration : -duration);
  }
  digitalWrite(PIN_RF_TX, LOW);
  M5.Power.setLed(0);
  Serial.printf("TX %u durations, %lu ms\n", static_cast<unsigned>(durations.size()),
                static_cast<unsigned long>((micros() - started) / 1000));
}
