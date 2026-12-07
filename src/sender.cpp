#include "sender.h"

#include <string>

#include "codes.h"
#include "config.h"
#include "signal/encoders.h"
#include "signal/sub_file.h"

bool senderLoad(const String& file_name, std::vector<int32_t>& out, String& error) {
  std::string text;
  if (!codesRead(file_name, text)) {
    error = "Cannot read file";
    return false;
  }
  sig::ParseResult parsed = sig::parseSubFile(text);
  if (!parsed.ok) {
    error = parsed.error.c_str();
    return false;
  }
  out = sig::encode(parsed.file);
  if (out.empty()) {
    error = "Nothing to send";
    return false;
  }
  if (sig::totalMicros(out) > uint64_t{MAX_SEND_MS} * 1000) {
    out.clear();
    error = "Signal too long";
    return false;
  }
  return true;
}
