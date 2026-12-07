#include "sub_file.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace sig {
namespace {

constexpr size_t kMaxNameLength = 31;
constexpr int kMaxRcSwitchProtocol = 12;
constexpr int kMaxNumericPreset = 29;  // Bruce accepts numeric presets 0..29 (all OOK)
constexpr int kMaxTeUs = 10000;

const char* const kFskPresets[] = {
    "FuriHalSubGhzPreset2FSKDev238Async",
    "FuriHalSubGhzPreset2FSKDev476Async",
    "FuriHalSubGhzPresetMSK99_97KbAsync",
    "FuriHalSubGhzPresetGFSK9_99KbAsync",
};

std::string trim(const std::string& text) {
  size_t begin = 0;
  size_t end = text.size();
  while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) ++begin;
  while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
  return text.substr(begin, end - begin);
}

std::vector<std::string> splitWhitespace(const std::string& text) {
  std::vector<std::string> tokens;
  std::string current;
  for (char c : text) {
    if (std::isspace(static_cast<unsigned char>(c))) {
      if (!current.empty()) tokens.push_back(current);
      current.clear();
    } else {
      current += c;
    }
  }
  if (!current.empty()) tokens.push_back(current);
  return tokens;
}

bool isDigits(const std::string& text) {
  if (text.empty()) return false;
  for (char c : text) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

bool parseLong(const std::string& text, long long& out) {
  if (text.empty()) return false;
  errno = 0;
  char* end = nullptr;
  out = std::strtoll(text.c_str(), &end, 10);
  return errno == 0 && end != nullptr && *end == '\0';
}

bool parsePositiveInt(const std::string& text, int maxValue, int& out) {
  long long value = 0;
  if (!parseLong(text, value) || value <= 0 || value > maxValue) return false;
  out = static_cast<int>(value);
  return true;
}

bool parseKeyHex(const std::string& text, uint64_t& out) {
  std::string digits;
  for (char c : text) {
    if (c == ' ') continue;
    if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    digits += c;
  }
  if (digits.empty() || digits.size() > 16) return false;
  out = std::strtoull(digits.c_str(), nullptr, 16);
  return true;
}

bool parseHexBytes(const std::string& text, std::vector<uint8_t>& out) {
  out.clear();
  for (const std::string& token : splitWhitespace(text)) {
    if (token.size() != 2 || !std::isxdigit(static_cast<unsigned char>(token[0])) ||
        !std::isxdigit(static_cast<unsigned char>(token[1]))) {
      return false;
    }
    out.push_back(static_cast<uint8_t>(std::strtoul(token.c_str(), nullptr, 16)));
  }
  return !out.empty();
}

// Empty lines and 0 values are skipped: Bruce's recorder writes both.
bool parseRawDurations(const std::string& text, std::vector<int32_t>& out) {
  for (const std::string& token : splitWhitespace(text)) {
    long long value = 0;
    if (!parseLong(token, value) || value > std::numeric_limits<int32_t>::max() ||
        value < -std::numeric_limits<int32_t>::max()) {
      return false;
    }
    if (value != 0) out.push_back(static_cast<int32_t>(value));
  }
  return true;
}

bool protocolFromName(const std::string& name, Protocol& out) {
  if (name == "RAW") out = Protocol::Raw;
  else if (name == "BinRAW") out = Protocol::BinRaw;
  else if (name == "Princeton") out = Protocol::Princeton;
  else if (name == "RcSwitch") out = Protocol::RcSwitch;
  else if (name == "CAME") out = Protocol::Came;
  else if (name == "Nice FLO") out = Protocol::NiceFlo;
  else return false;
  return true;
}

bool isKeyProtocol(Protocol protocol) {
  return protocol == Protocol::Princeton || protocol == Protocol::RcSwitch ||
         protocol == Protocol::Came || protocol == Protocol::NiceFlo;
}

ParseResult fail(const std::string& error) { return ParseResult{false, error, SubFile{}}; }

std::string toLower(std::string text) {
  for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return text;
}

}  // namespace

ParseResult parseSubFile(const std::string& text) {
  SubFile file;
  bool hasFrequency = false;
  int currentBit = 0;
  int currentBitRaw = 0;

  size_t start = 0;
  while (start <= text.size()) {
    size_t newline = text.find('\n', start);
    if (newline == std::string::npos) newline = text.size();
    std::string line = trim(text.substr(start, newline - start));
    start = newline + 1;

    if (line.empty() || line[0] == '#') continue;
    size_t colon = line.find(':');
    if (colon == std::string::npos) continue;
    std::string field = trim(line.substr(0, colon));
    std::string value = trim(line.substr(colon + 1));

    if (field == "Frequency") {
      long long hz = 0;
      if (!parseLong(value, hz) || hz <= 0 || hz > std::numeric_limits<uint32_t>::max()) {
        return fail("Malformed Frequency");
      }
      file.frequency_hz = static_cast<uint32_t>(hz);
      hasFrequency = true;
    } else if (field == "Preset") {
      file.preset = value;
    } else if (field == "Protocol") {
      file.protocol_name = value;
    } else if (field == "TE") {
      if (!parsePositiveInt(value, kMaxTeUs, file.te_us)) return fail("Malformed TE");
    } else if (field == "Bit") {
      if (!parsePositiveInt(value, 64, currentBit)) return fail("Malformed Bit");
    } else if (field == "Key") {
      uint64_t key = 0;
      if (!parseKeyHex(value, key)) return fail("Malformed Key");
      file.keys.push_back(KeyEntry{key, currentBit});
    } else if (field == "RAW_Data") {
      if (!parseRawDurations(value, file.raw)) return fail("Malformed RAW_Data");
    } else if (field == "Bit_RAW") {
      if (!parsePositiveInt(value, 1 << 20, currentBitRaw)) return fail("Malformed Bit_RAW");
    } else if (field == "Data_RAW") {
      BinRawEntry entry{currentBitRaw, {}};
      if (!parseHexBytes(value, entry.data) || entry.bits <= 0 ||
          static_cast<size_t>(entry.bits) > entry.data.size() * 8) {
        return fail("Malformed Data_RAW");
      }
      file.binraw.push_back(entry);
    }
  }

  if (!hasFrequency) return fail("Missing Frequency");
  if (file.frequency_hz < kFreqMinHz || file.frequency_hz > kFreqMaxHz) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "Unsupported frequency %.2f MHz", file.frequency_hz / 1e6);
    return fail(buffer);
  }

  if (file.preset.empty()) return fail("Missing Preset");
  for (const char* fsk : kFskPresets) {
    if (file.preset == fsk) return fail("FSK not supported");
  }
  if (file.preset == "FuriHalSubGhzPresetOok270Async") {
    file.rcswitch_protocol = 1;
  } else if (file.preset == "FuriHalSubGhzPresetOok650Async") {
    file.rcswitch_protocol = 2;
  } else if (isDigits(file.preset) && file.preset.size() <= 2 &&
             std::atoi(file.preset.c_str()) <= kMaxNumericPreset) {
    file.rcswitch_protocol = std::atoi(file.preset.c_str());
  } else {
    return fail("Unsupported preset " + file.preset);
  }

  if (file.protocol_name.empty()) return fail("Missing Protocol");
  if (!protocolFromName(file.protocol_name, file.protocol)) {
    return fail("Unsupported protocol " + file.protocol_name);
  }

  if (file.protocol == Protocol::RcSwitch &&
      (file.rcswitch_protocol < 1 || file.rcswitch_protocol > kMaxRcSwitchProtocol)) {
    return fail("Unsupported preset " + file.preset);
  }

  if (isKeyProtocol(file.protocol)) {
    if (file.keys.empty()) return fail("No signal data");
    for (const KeyEntry& entry : file.keys) {
      if (entry.bits <= 0) return fail("Missing Bit");
    }
  } else if (file.protocol == Protocol::Raw) {
    if (file.raw.empty()) return fail("No signal data");
  } else if (file.protocol == Protocol::BinRaw) {
    if (file.binraw.empty()) return fail("No signal data");
    if (file.te_us <= 0) return fail("Missing TE");
  }

  return ParseResult{true, "", file};
}

std::string checkFileName(const std::string& name) {
  if (name.empty() || name[0] == '.') return "Invalid name";
  for (char c : name) {
    if (c == '/' || c == '\\' || static_cast<unsigned char>(c) < 0x20) return "Invalid name";
  }
  if (name.size() < 5 || toLower(name.substr(name.size() - 4)) != ".sub") return "Only .sub files";
  if (name.size() > kMaxNameLength) return "Name too long";
  return "";
}

}  // namespace sig
