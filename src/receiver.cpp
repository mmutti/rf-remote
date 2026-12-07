#include "receiver.h"

#include <Arduino.h>
#include <esp_timer.h>
#include <soc/gpio_reg.h>

#include "config.h"

static_assert(PIN_RF_RX >= 32 && PIN_RF_RX <= 39, "the ISR reads GPIO_IN1_REG");

namespace {

constexpr uint32_t kBufferSize = 4096;  // power of two; ~0.45 s of receiver noise
constexpr int64_t kMaxDurationUs = 1000000;

int32_t buffer[kBufferSize];  // DRAM, written only by the ISR
volatile uint32_t head = 0;   // next write (ISR)
volatile uint32_t tail = 0;   // next read (loop)
volatile bool overflowed = false;
volatile int64_t lastEdgeUs = 0;
volatile uint32_t lastLevel = 0;  // level since the last edge

// In IRAM: it keeps running while the flash is busy.
void IRAM_ATTR onEdge() {
  const int64_t now = esp_timer_get_time();
  const uint32_t level = (REG_READ(GPIO_IN1_REG) >> (PIN_RF_RX - 32)) & 1u;
  int64_t duration = now - lastEdgeUs;
  if (duration > kMaxDurationUs) duration = kMaxDurationUs;
  const int32_t value = lastLevel ? static_cast<int32_t>(duration) : -static_cast<int32_t>(duration);
  lastEdgeUs = now;
  lastLevel = level;
  const uint32_t next = (head + 1) & (kBufferSize - 1);
  if (next == tail) {
    overflowed = true;
    return;
  }
  buffer[head] = value;
  head = next;
}

}  // namespace

int receiverCountEdges(uint32_t window_ms) {
  pinMode(PIN_RF_RX, INPUT_PULLDOWN);
  delay(2);
  int edges = 0;
  int last = digitalRead(PIN_RF_RX);
  const uint32_t start = millis();
  while (millis() - start < window_ms) {
    const int level = digitalRead(PIN_RF_RX);
    if (level != last) ++edges;
    last = level;
  }
  return edges;
}

void receiverStart() {
  pinMode(PIN_RF_RX, INPUT_PULLDOWN);
  tail = head;
  overflowed = false;
  lastLevel = digitalRead(PIN_RF_RX);
  lastEdgeUs = esp_timer_get_time();
  attachInterrupt(digitalPinToInterrupt(PIN_RF_RX), onEdge, CHANGE);
}

void receiverStop() { detachInterrupt(digitalPinToInterrupt(PIN_RF_RX)); }

size_t receiverDrain(int32_t* out, size_t max) {
  size_t count = 0;
  const uint32_t end = head;
  while (tail != end && count < max) {
    out[count++] = buffer[tail];
    tail = (tail + 1) & (kBufferSize - 1);
  }
  return count;
}

bool receiverTakeOverflow() {
  if (!overflowed) return false;
  overflowed = false;
  return true;
}
