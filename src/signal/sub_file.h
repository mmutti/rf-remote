// Parser and validator for Flipper SubGhz ".sub" files (the format Bruce uses).
// Pure C++17: no Arduino headers, so it also builds in host tests.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sig {

// Frequency window accepted for the SYN115 (fixed 433.92 MHz crystal), in Hz.
constexpr uint32_t kFreqMinHz = 433050000;
constexpr uint32_t kFreqMaxHz = 434790000;

enum class Protocol { Raw, BinRaw, Princeton, RcSwitch, Came, NiceFlo };

struct KeyEntry {
  uint64_t key;
  int bits;
};

struct BinRawEntry {
  int bits;
  std::vector<uint8_t> data;
};

struct SubFile {
  uint32_t frequency_hz = 0;
  std::string preset;
  std::string protocol_name;
  Protocol protocol = Protocol::Raw;
  int te_us = 0;              // 0 = absent
  int rcswitch_protocol = 0;  // Ook270 -> 1, Ook650 -> 2, numeric preset -> n
  std::vector<KeyEntry> keys;
  std::vector<int32_t> raw;
  std::vector<BinRawEntry> binraw;
};

struct ParseResult {
  bool ok;
  std::string error;
  SubFile file;
};

// Parses and validates a .sub file. On failure `error` holds a short,
// user-facing reason and nothing must be transmitted.
ParseResult parseSubFile(const std::string& text);

// Validates an uploaded file name. Returns "" when valid, else the reason.
std::string checkFileName(const std::string& name);

}  // namespace sig
