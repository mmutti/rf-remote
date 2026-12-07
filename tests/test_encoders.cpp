#include <algorithm>

#include "signal/encoders.h"
#include "test.h"

namespace {

using Durations = std::vector<int32_t>;

sig::SubFile keyFile(sig::Protocol protocol, std::vector<sig::KeyEntry> keys, int te = 0, int rcswitch = 2) {
  sig::SubFile f;
  f.frequency_hz = 433920000;
  f.protocol = protocol;
  f.keys = std::move(keys);
  f.te_us = te;
  f.rcswitch_protocol = rcswitch;
  return f;
}

Durations head(const Durations& values, size_t n) {
  return Durations(values.begin(), values.begin() + std::min(n, values.size()));
}

}  // namespace

TEST(princeton_one_frame) {
  auto out = sig::encode(keyFile(sig::Protocol::Princeton, {{0xA, 4}}, 400));
  CHECK_EQ(head(out, 10), (Durations{1200, -400, 400, -1200, 1200, -400, 400, -1200, 400, -12400}));
  CHECK_EQ(out.size(), 100u);
}

TEST(princeton_default_te) {
  auto out = sig::encode(keyFile(sig::Protocol::Princeton, {{0xA, 4}}, 0));
  CHECK_EQ(head(out, 2), (Durations{1050, -350}));
}

TEST(rcswitch_inverted_protocol_11) {
  auto out = sig::encode(keyFile(sig::Protocol::RcSwitch, {{0b10, 2}}, 0, 11));
  CHECK_EQ(head(out, 6), (Durations{-540, 270, -270, 540, -9720, 270}));
  CHECK_EQ(out.size(), 60u);
}

TEST(rcswitch_te_overrides_pulse) {
  auto out = sig::encode(keyFile(sig::Protocol::RcSwitch, {{1, 1}}, 300, 1));
  CHECK_EQ(head(out, 4), (Durations{900, -300, 300, -9300}));
}

TEST(came_frame) {
  auto out = sig::encode(keyFile(sig::Protocol::Came, {{0b1001, 4}}));
  CHECK_EQ(head(out, 10), (Durations{-11520, 320, -640, 320, -320, 640, -320, 640, -640, 320}));
  CHECK_EQ(out.size(), 100u);
}

TEST(nice_flo_frame) {
  auto out = sig::encode(keyFile(sig::Protocol::NiceFlo, {{0b01, 2}}));
  CHECK_EQ(head(out, 6), (Durations{-25200, 700, -700, 1400, -1400, 700}));
  CHECK_EQ(out.size(), 60u);
}

TEST(raw_passthrough) {
  sig::SubFile f;
  f.protocol = sig::Protocol::Raw;
  f.raw = {100, -200, 300};
  CHECK_EQ(sig::encode(f), (Durations{100, -200, 300}));
}

TEST(binraw_merges_levels) {
  sig::SubFile f;
  f.protocol = sig::Protocol::BinRaw;
  f.te_us = 100;
  f.binraw = {{10, {0xF0, 0xC0}}};
  CHECK_EQ(sig::encode(f), (Durations{400, -400, 200}));
}

TEST(multiple_keys_in_order) {
  auto out = sig::encode(keyFile(sig::Protocol::Princeton, {{0xA, 4}, {0x5, 4}}, 400));
  CHECK_EQ(out.size(), 200u);
  if (out.size() == 200) {
    CHECK_EQ(out[0], 1200);
    CHECK_EQ(out[100], 400);
  }
}

TEST(key_masked_to_bit_count) {
  auto masked = sig::encode(keyFile(sig::Protocol::Princeton, {{0xFFF5, 4}}, 400));
  auto plain = sig::encode(keyFile(sig::Protocol::Princeton, {{0x5, 4}}, 400));
  CHECK_EQ(head(masked, 10), head(plain, 10));
}

TEST(raw_durations_clamped) {
  sig::SubFile f;
  f.protocol = sig::Protocol::Raw;
  f.raw = {100, -65535000, 250000, -300};
  CHECK_EQ(sig::encode(f), (Durations{100, -sig::kMaxDurationUs, sig::kMaxDurationUs, -300}));
}

TEST(total_micros_sums_absolute_values) {
  CHECK_EQ(sig::totalMicros(Durations{100, -200, 300}), uint64_t{600});
}
