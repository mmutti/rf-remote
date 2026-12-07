#include "save.h"

#include <algorithm>
#include <cctype>

namespace learn {
namespace {

std::string lower(std::string text) {
  for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return text;
}

}  // namespace

sig::SubFile toSubFile(const Capture& c) {
  sig::SubFile file;
  file.frequency_hz = kLearnFrequencyHz;
  if (c.kind == Capture::Kind::Raw) {
    file.protocol = sig::Protocol::Raw;
    file.raw = c.raw;
    return file;
  }
  file.protocol = c.code.protocol;
  file.rcswitch_protocol = c.code.rcswitch_protocol;
  file.te_us = c.code.te_us;
  file.keys.push_back({c.code.key, c.code.bits});
  return file;
}

std::string nextNewName(const std::vector<std::string>& existing) {
  std::vector<std::string> taken;
  for (const std::string& name : existing) taken.push_back(lower(name));
  for (int n = 1;; ++n) {
    std::string candidate = "New " + std::to_string(n) + ".sub";
    if (std::find(taken.begin(), taken.end(), lower(candidate)) == taken.end()) return candidate;
  }
}

std::string renameTarget(const std::string& typed) {
  size_t begin = 0;
  size_t end = typed.size();
  while (begin < end && std::isspace(static_cast<unsigned char>(typed[begin]))) ++begin;
  while (end > begin && std::isspace(static_cast<unsigned char>(typed[end - 1]))) --end;
  std::string name = typed.substr(begin, end - begin);
  if (name.empty()) return name;
  if (name.size() < 4 || lower(name.substr(name.size() - 4)) != ".sub") name += ".sub";
  return name;
}

}  // namespace learn
