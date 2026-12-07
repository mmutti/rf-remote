#include "signal/encoders.h"
#include "signal/sub_writer.h"
#include "test.h"

namespace {

using sig::Protocol;

sig::SubFile keyFile(Protocol protocol, int rcswitch_protocol, int bits, uint64_t key, int te_us) {
  sig::SubFile file;
  file.frequency_hz = 433920000;
  file.protocol = protocol;
  file.rcswitch_protocol = rcswitch_protocol;
  file.te_us = te_us;
  file.keys.push_back({key, bits});
  return file;
}

sig::SubFile rawFile(size_t count) {
  sig::SubFile file;
  file.frequency_hz = 433920000;
  file.protocol = Protocol::Raw;
  for (size_t i = 0; i < count; ++i) {
    int32_t d = 300 + static_cast<int32_t>(i % 7) * 100;
    file.raw.push_back(i % 2 ? -d : d);
  }
  return file;
}

bool contains(const std::string& text, const std::string& line) { return text.find(line + "\n") != std::string::npos; }

size_t occurrences(const std::string& text, const std::string& what) {
  size_t count = 0;
  for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) ++count;
  return count;
}

}  // namespace

TEST(writes_princeton_key_file) {
  const std::string text = sig::writeSubFile(keyFile(Protocol::Princeton, 1, 24, 0x5A5A5A, 350));
  CHECK(contains(text, "Frequency: 433920000"));
  CHECK(contains(text, "Preset: FuriHalSubGhzPresetOok650Async"));
  CHECK(contains(text, "Protocol: Princeton"));
  CHECK(contains(text, "Bit: 24"));
  CHECK(contains(text, "Key: 00 00 00 00 00 5A 5A 5A"));
  CHECK(contains(text, "TE: 350"));
}

TEST(written_files_round_trip) {
  const sig::SubFile files[] = {
      keyFile(Protocol::Princeton, 1, 24, 0x5A5A5A, 350), keyFile(Protocol::RcSwitch, 11, 16, 0xA5A5, 270),
      keyFile(Protocol::Came, 0, 12, 0x5A3, 0),           keyFile(Protocol::NiceFlo, 0, 24, 0xABCDEF, 0),
      rawFile(1200),
  };
  for (const sig::SubFile& file : files) {
    const std::string text = sig::writeSubFile(file);
    sig::ParseResult parsed = sig::parseSubFile(text);
    CHECK(parsed.ok);
    CHECK_EQ(sig::encode(parsed.file), sig::encode(file));
  }
  CHECK(contains(sig::writeSubFile(files[1]), "Preset: 11"));
  CHECK_EQ(occurrences(sig::writeSubFile(files[2]), "TE:"), size_t{0});
}

TEST(raw_lines_hold_at_most_512_values) {
  CHECK_EQ(occurrences(sig::writeSubFile(rawFile(1200)), "RAW_Data:"), size_t{3});
}
