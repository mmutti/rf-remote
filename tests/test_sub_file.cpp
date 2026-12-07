#include <fstream>
#include <sstream>

#include "signal/sub_file.h"
#include "test.h"

namespace {

std::string readFixture(const std::string& name) {
  std::ifstream in("tests/fixtures/" + name, std::ios::binary);
  std::stringstream buffer;
  buffer << in.rdbuf();
  return buffer.str();
}

std::string replaceAll(std::string text, const std::string& from, const std::string& to) {
  size_t pos = 0;
  while ((pos = text.find(from, pos)) != std::string::npos) {
    text.replace(pos, from.size(), to);
    pos += to.size();
  }
  return text;
}

const char* kHeader =
    "Filetype: Flipper SubGhz Key File\n"
    "Version: 1\n"
    "Frequency: 433920000\n"
    "Preset: FuriHalSubGhzPresetOok650Async\n";

void checkPrinceton(const sig::ParseResult& r) {
  CHECK(r.ok);
  CHECK_EQ(r.error, std::string(""));
  CHECK_EQ(r.file.frequency_hz, 433920000u);
  CHECK(r.file.protocol == sig::Protocol::Princeton);
  CHECK_EQ(r.file.keys.size(), 1u);
  if (r.file.keys.size() == 1) {
    CHECK_EQ(r.file.keys[0].key, 0x95D5D4ull);
    CHECK_EQ(r.file.keys[0].bits, 24);
  }
  CHECK_EQ(r.file.te_us, 400);
  CHECK_EQ(r.file.rcswitch_protocol, 2);
}

}  // namespace

TEST(parses_princeton) { checkPrinceton(sig::parseSubFile(readFixture("princeton.sub"))); }

TEST(parses_raw_multiline) {
  auto r = sig::parseSubFile(readFixture("raw.sub"));
  CHECK(r.ok);
  CHECK(r.file.protocol == sig::Protocol::Raw);
  CHECK_EQ(r.file.raw, (std::vector<int32_t>{100, -200, 300, -400, 500}));
}

TEST(parses_binraw) {
  auto r = sig::parseSubFile(readFixture("binraw.sub"));
  CHECK(r.ok);
  CHECK(r.file.protocol == sig::Protocol::BinRaw);
  CHECK_EQ(r.file.te_us, 100);
  CHECK_EQ(r.file.binraw.size(), 1u);
  if (r.file.binraw.size() == 1) {
    CHECK_EQ(r.file.binraw[0].bits, 10);
    CHECK_EQ(r.file.binraw[0].data, (std::vector<uint8_t>{0xF0, 0xC0}));
  }
}

TEST(parses_rcswitch_numeric_preset) {
  auto r = sig::parseSubFile(
      "Frequency: 433920000\nPreset: 11\nProtocol: RcSwitch\nBit: 12\nKey: 00 00 00 00 00 00 0A 5C\n");
  CHECK(r.ok);
  CHECK(r.file.protocol == sig::Protocol::RcSwitch);
  CHECK_EQ(r.file.rcswitch_protocol, 11);
}

TEST(parses_crlf_and_spaces) {
  std::string text = replaceAll(readFixture("princeton.sub"), "\n", "  \r\n");
  text = "# Captured at the main gate\r\n" + text;
  checkPrinceton(sig::parseSubFile(text));
}

TEST(rejects_868) {
  auto r = sig::parseSubFile(readFixture("868.sub"));
  CHECK(!r.ok);
  CHECK_EQ(r.error, std::string("Unsupported frequency 868.35 MHz"));
}

TEST(rejects_fsk) {
  auto r = sig::parseSubFile(readFixture("fsk.sub"));
  CHECK(!r.ok);
  CHECK_EQ(r.error, std::string("FSK not supported"));
}

TEST(rejects_unknown_preset) {
  auto custom = sig::parseSubFile(
      "Frequency: 433920000\nPreset: FuriHalSubGhzPresetCustom\nProtocol: Princeton\nBit: 24\nKey: 01\n");
  CHECK(!custom.ok);
  CHECK_EQ(custom.error, std::string("Unsupported preset FuriHalSubGhzPresetCustom"));

  auto numeric =
      sig::parseSubFile("Frequency: 433920000\nPreset: 13\nProtocol: RcSwitch\nBit: 24\nKey: 01\n");
  CHECK(!numeric.ok);
  CHECK_EQ(numeric.error, std::string("Unsupported preset 13"));
}

TEST(rejects_unknown_protocol) {
  auto r = sig::parseSubFile(std::string(kHeader) + "Protocol: Nice FloR-S\nBit: 52\nKey: 01\n");
  CHECK(!r.ok);
  CHECK_EQ(r.error, std::string("Unsupported protocol Nice FloR-S"));
}

TEST(rejects_missing_fields) {
  auto noFreq = sig::parseSubFile(
      "Preset: FuriHalSubGhzPresetOok650Async\nProtocol: Princeton\nBit: 24\nKey: 01\n");
  CHECK_EQ(noFreq.error, std::string("Missing Frequency"));

  auto noPreset = sig::parseSubFile("Frequency: 433920000\nProtocol: Princeton\nBit: 24\nKey: 01\n");
  CHECK_EQ(noPreset.error, std::string("Missing Preset"));

  auto noProtocol = sig::parseSubFile(std::string(kHeader) + "Bit: 24\nKey: 01\n");
  CHECK_EQ(noProtocol.error, std::string("Missing Protocol"));

  auto noData = sig::parseSubFile(std::string(kHeader) + "Protocol: Princeton\nBit: 24\nTE: 400\n");
  CHECK(!noData.ok);
  CHECK_EQ(noData.error, std::string("No signal data"));
}

TEST(rejects_bad_raw_token) {
  auto bad = sig::parseSubFile(std::string(kHeader) + "Protocol: RAW\nRAW_Data: 100 -2x0 300\n");
  CHECK(!bad.ok);
  CHECK_EQ(bad.error, std::string("Malformed RAW_Data"));

}

TEST(accepts_bruce_raw_file) {
  // Bruce writes "Preset: 0", "0" gap tokens and an empty trailing RAW_Data line.
  auto r = sig::parseSubFile(readFixture("bruce_raw.sub"));
  CHECK(r.ok);
  CHECK_EQ(r.error, std::string(""));
  CHECK_EQ(r.file.raw, (std::vector<int32_t>{350, -700, 350, -65535000, 700}));
}

TEST(rcswitch_needs_known_protocol_number) {
  auto r = sig::parseSubFile("Frequency: 433920000\nPreset: 0\nProtocol: RcSwitch\nBit: 12\nKey: 01\n");
  CHECK(!r.ok);
  CHECK_EQ(r.error, std::string("Unsupported preset 0"));
}

TEST(rejects_huge_te) {
  auto r = sig::parseSubFile(std::string(kHeader) + "Protocol: Princeton\nBit: 24\nKey: 01\nTE: 20000\n");
  CHECK(!r.ok);
  CHECK_EQ(r.error, std::string("Malformed TE"));
}

TEST(file_names) {
  CHECK_EQ(sig::checkFileName("Garage.sub"), std::string(""));
  CHECK_EQ(sig::checkFileName("1 Main gate.SUB"), std::string(""));
  CHECK_EQ(sig::checkFileName("x.txt"), std::string("Only .sub files"));
  CHECK_EQ(sig::checkFileName("a/b.sub"), std::string("Invalid name"));
  CHECK_EQ(sig::checkFileName(".x.sub"), std::string("Invalid name"));
  CHECK_EQ(sig::checkFileName(std::string(28, 'a') + ".sub"), std::string("Name too long"));
}
