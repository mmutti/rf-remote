// RF433R receiver on PIN_RF_RX: boot-time detection and edge capture.
#pragma once

#include <cstddef>
#include <cstdint>

// Edges seen on the receiver pin (pulled down) during `window_ms`, polled.
int receiverCountEdges(uint32_t window_ms);

void receiverStart();  // CHANGE interrupt into a 4096-entry ring buffer
void receiverStop();

// Moves up to `max` captured durations into `out`: signed µs, positive = a
// HIGH (carrier) level just ended. Returns how many were moved.
size_t receiverDrain(int32_t* out, size_t max);

// True once after the ring buffer overflowed (durations were lost).
bool receiverTakeOverflow();
