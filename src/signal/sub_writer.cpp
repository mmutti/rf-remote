#include "sub_writer.h"

#include <cstdio>

namespace sig {
namespace {

constexpr const char* kOokPreset = "FuriHalSubGhzPresetOok650Async";
constexpr size_t kRawValuesPerLine = 512;  // Flipper's RAW_Data line length

const char* protocolName(Protocol protocol) {
  switch (protocol) {
    case Protocol::Princeton: return "Princeton";
    case Protocol::RcSwitch: return "RcSwitch";
    case Protocol::Came: return "CAME";
    case Protocol::NiceFlo: return "Nice FLO";
    case Protocol::Raw: return "RAW";
    case Protocol::BinRaw: return "BinRAW";
  }
  return "";
}

std::string keyHex(uint64_t key) {
  std::string out;
  char byte[4];
  for (int shift = 56; shift >= 0; shift -= 8) {
    std::snprintf(byte, sizeof(byte), shift ? "%02X " : "%02X", static_cast<unsigned>((key >> shift) & 0xFF));
    out += byte;
  }
  return out;
}

}  // namespace

std::string writeSubFile(const SubFile& f) {
  if (f.protocol == Protocol::BinRaw) return "";
  const bool raw = f.protocol == Protocol::Raw;
  std::string text = raw ? "Filetype: Flipper SubGhz RAW File\n" : "Filetype: Flipper SubGhz Key File\n";
  text += "Version: 1\n";
  text += "Frequency: " + std::to_string(f.frequency_hz) + "\n";
  text += "Preset: ";
  text += f.protocol == Protocol::RcSwitch ? std::to_string(f.rcswitch_protocol) : std::string(kOokPreset);
  text += "\n";
  text += std::string("Protocol: ") + protocolName(f.protocol) + "\n";

  if (raw) {
    for (size_t i = 0; i < f.raw.size(); ++i) {
      text += i % kRawValuesPerLine == 0 ? (i ? "\nRAW_Data: " : "RAW_Data: ") : " ";
      text += std::to_string(f.raw[i]);
    }
    if (!f.raw.empty()) text += "\n";
    return text;
  }

  for (const KeyEntry& entry : f.keys) {
    text += "Bit: " + std::to_string(entry.bits) + "\n";
    text += "Key: " + keyHex(entry.key) + "\n";
  }
  // CAME and Nice FLO replay with fixed timings: no TE.
  if ((f.protocol == Protocol::Princeton || f.protocol == Protocol::RcSwitch) && f.te_us > 0) {
    text += "TE: " + std::to_string(f.te_us) + "\n";
  }
  return text;
}

}  // namespace sig
