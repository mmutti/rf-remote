// Writes Flipper SubGhz ".sub" text that parseSubFile() reads back.
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <string>

#include "sub_file.h"

namespace sig {

// Key protocols (Princeton, RcSwitch, CAME, Nice FLO) and RAW, from
// protocol, rcswitch_protocol, te_us, keys, raw and frequency_hz; "" for BinRAW.
std::string writeSubFile(const SubFile& f);

}  // namespace sig
