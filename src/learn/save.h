// From a learned capture to a stored code file. Pure C++17 (host-tested).
#pragma once

#include <string>
#include <vector>

#include "listener.h"
#include "../signal/sub_file.h"

namespace learn {

constexpr uint32_t kLearnFrequencyHz = 433920000;  // the RF433R is fixed on 433.92 MHz

// The capture as a file (Key or RAW) for sig::writeSubFile().
sig::SubFile toSubFile(const Capture& c);

// First "New N.sub" (N from 1) not in `existing`, compared case-insensitively.
std::string nextNewName(const std::vector<std::string>& existing);

// A name typed on the web page: trimmed, ".sub" added when missing.
std::string renameTarget(const std::string& typed);

}  // namespace learn
