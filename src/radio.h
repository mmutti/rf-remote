// Single-pin OOK transmitter (RF433T / SYN115 data line).
#pragma once

#include <cstdint>
#include <vector>

void radioBegin();  // data pin as output, carrier off

// Latches the data pin LOW through deep sleep (USB power keeps the RF unit
// powered; a floating line could key the transmitter).
void radioHoldLowForSleep();

// Plays signed microsecond durations (positive = carrier on, negative = off)
// with the red LED lit; the data pin is left LOW afterwards.
void radioTransmit(const std::vector<int32_t>& durations);
