// Loads a code file and turns it into a transmittable duration list.
#pragma once

#include <Arduino.h>

#include <cstdint>
#include <vector>

// Reads, validates and encodes `file_name`; on failure sets a user-facing `error`.
bool senderLoad(const String& file_name, std::vector<int32_t>& out, String& error);
