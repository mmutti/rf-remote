#include <utility>

#include "learn/decoder.h"
#include "signal/encoders.h"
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

// The second piece of a transmission split after every gap: one clean frame
// followed by its closing gap.
std::vector<int32_t> secondSegment(const std::vector<int32_t>& stream) {
  std::vector<std::vector<int32_t>> pieces(1);
  for (int32_t d : stream) {
    pieces.back().push_back(d);
    if (d <= -learn::kGapUs) pieces.emplace_back();
  }
  return pieces.size() > 2 ? pieces[1] : std::vector<int32_t>{};
}

std::vector<int32_t> frameOf(const sig::SubFile& file) { return secondSegment(sig::encode(file)); }

// The code as a file, to check that it replays the same waveform.
sig::SubFile fileFrom(const learn::Code& code) {
  return keyFile(code.protocol, code.rcswitch_protocol, code.bits, code.key, code.te_us);
}

std::vector<int32_t> jittered(std::vector<int32_t> segment) {
  const double factors[] = {1.08, 0.92, 1.03};
  for (size_t i = 0; i < segment.size(); ++i) segment[i] = static_cast<int32_t>(segment[i] * factors[i % 3]);
  return segment;
}

}  // namespace

TEST(decodes_princeton_round_trip) {
  learn::Code code{};
  CHECK(learn::decodeSegment(frameOf(keyFile(Protocol::Princeton, 0, 24, 0x5A5A5A, 350)), code));
  CHECK(code.protocol == Protocol::Princeton);
  CHECK_EQ(code.rcswitch_protocol, 1);
  CHECK_EQ(code.bits, 24);
  CHECK_EQ(code.key, uint64_t{0x5A5A5A});
  CHECK(code.te_us >= 340 && code.te_us <= 360);
}

TEST(decodes_came_and_nice_flo) {
  learn::Code came{};
  CHECK(learn::decodeSegment(frameOf(keyFile(Protocol::Came, 0, 12, 0x5A3, 0)), came));
  CHECK(came.protocol == Protocol::Came);
  CHECK_EQ(came.bits, 12);
  CHECK_EQ(came.key, uint64_t{0x5A3});
  learn::Code nice{};
  CHECK(learn::decodeSegment(frameOf(keyFile(Protocol::NiceFlo, 0, 24, 0xABCDEF, 0)), nice));
  CHECK(nice.protocol == Protocol::NiceFlo);
  CHECK_EQ(nice.bits, 24);
  CHECK_EQ(nice.key, uint64_t{0xABCDEF});
}

// The decoded code must replay the received waveform. Protocol numbers may
// differ only where two protocols produce the same waveform (protocol 9 with
// a trailing 1 bit is protocol 8 read from another start).
TEST(decodes_rcswitch_protocols) {
  const std::pair<int, int> cases[] = {{2, 650}, {3, 100}, {5, 500}, {6, 450}, {7, 150},
                                       {8, 200}, {9, 200}, {10, 365}, {11, 270}};
  for (const auto& [protocol, pulse] : cases) {
    const std::vector<int32_t> frame = frameOf(keyFile(Protocol::RcSwitch, protocol, 16, 0xA5A5, pulse));
    learn::Code code{};
    CHECK_EQ(learn::decodeSegment(frame, code) ? protocol : 0, protocol);
    CHECK(code.protocol == Protocol::RcSwitch);
    CHECK_EQ(frameOf(fileFrom(code)), frame);
    if (protocol != 9) CHECK_EQ(code.rcswitch_protocol, protocol);
  }
}

TEST(decodes_with_jitter) {
  learn::Code princeton{};
  CHECK(learn::decodeSegment(jittered(frameOf(keyFile(Protocol::Princeton, 0, 24, 0x5A5A5A, 350))), princeton));
  CHECK_EQ(princeton.key, uint64_t{0x5A5A5A});
  learn::Code came{};
  CHECK(learn::decodeSegment(jittered(frameOf(keyFile(Protocol::Came, 0, 12, 0x5A3, 0))), came));
  CHECK(came.protocol == Protocol::Came);
  CHECK_EQ(came.key, uint64_t{0x5A3});
}

TEST(princeton_with_receiver_bias) {
  std::vector<int32_t> segment = frameOf(keyFile(Protocol::Princeton, 0, 24, 0x5A5A5A, 350));
  for (size_t i = 0; i + 1 < segment.size(); ++i) segment[i] += 100;  // highs longer, lows shorter
  learn::Code code{};
  CHECK(learn::decodeSegment(segment, code));
  CHECK_EQ(code.key, uint64_t{0x5A5A5A});
  CHECK(code.te_us >= 330 && code.te_us <= 370);
}

TEST(rejects_noise) {
  std::vector<int32_t> noise;
  for (int i = 0; i < 20; ++i) noise.push_back(i % 2 ? -110 : 110);
  noise.push_back(-9000);
  learn::Code code{};
  CHECK(!learn::decodeSegment(noise, code));
  std::vector<int32_t> prefixed{110, -110, 110, -110, 110, -110};
  std::vector<int32_t> frame = frameOf(keyFile(Protocol::Princeton, 0, 24, 0x5A5A5A, 350));
  prefixed.insert(prefixed.end(), frame.begin(), frame.end());
  CHECK(!learn::decodeSegment(prefixed, code));
}

TEST(rejects_short_codes) {
  learn::Code code{};
  CHECK(!learn::decodeSegment(frameOf(keyFile(Protocol::Princeton, 0, 4, 0x5, 350)), code));
}

TEST(same_key_ignores_te) {
  learn::Code a{Protocol::Princeton, 1, 24, 0x5A5A5A, 350};
  learn::Code b = a;
  b.te_us = 330;
  CHECK(learn::sameKey(a, b));
  b.key = 0x5A5A5B;
  CHECK(!learn::sameKey(a, b));
}

// Protocol 5 with lows 350 µs longer fails protocol 5 but would pass as
// protocol 2 (other timings) without the sync check: it must not decode.
TEST(rejects_wrong_protocol_by_sync) {
  std::vector<int32_t> frame = frameOf(keyFile(Protocol::RcSwitch, 5, 16, 0xA5A5, 500));
  for (size_t i = 0; i + 1 < frame.size(); ++i) {
    if (frame[i] < 0) frame[i] -= 350;
  }
  learn::Code code{};
  CHECK(!learn::decodeSegment(frame, code));
}

// A CAME 12-bit remote through the RF433R (serial [seg] lines, 2026-12-07),
// its bits changed to a made-up key by moving pairs of the received timings:
// long highs arrive ~500 µs instead of 640, and the gap is 36 x 357 µs while
// the pulses average ~313 µs.
TEST(decodes_real_came_remote) {
  const std::vector<int32_t> captures[] = {
      {366, -342, 522, -342, 522, -645, 351, -650, 348, -650, 348, -360, 504,
       -660, 337, -376, 492, -669, 330, -379, 489, -379, 489, -670, 328,
       -12847},
      {364, -344, 518, -344, 518, -645, 353, -654, 340, -654, 340, -366, 501,
       -663, 333, -381, 488, -666, 329, -382, 486, -382, 486, -676, 321,
       -12852},
  };
  for (const std::vector<int32_t>& segment : captures) {
    learn::Code code{};
    CHECK(learn::decodeSegment(segment, code));
    CHECK(code.protocol == Protocol::Came);
    CHECK_EQ(code.bits, 12);
    CHECK_EQ(code.key, uint64_t{0x3A9});
    CHECK(code.te_us >= 290 && code.te_us <= 340);
  }
}

// CAME bits with a 30 ms gap match no protocol's gap: it must stay RAW (which
// replays it exactly) rather than become CAME with an 11.5 ms gap.
TEST(rejects_frame_with_foreign_gap) {
  std::vector<int32_t> frame = frameOf(keyFile(Protocol::Came, 0, 12, 0x5A3, 0));
  frame.back() = -30000;
  learn::Code code{};
  CHECK(!learn::decodeSegment(frame, code));
}

// The same remote later in a long press (device log, 2026-12-07, made-up key
// as above): the receiver
// shortens the long highs to ~430-470 µs and lengthens the short lows to
// ~390-450, so zero pairs are nearly symmetric. Pairs still fall into two clear
// groups per level.
TEST(decodes_distorted_came_frames) {
  const std::vector<int32_t> captures[] = {
      {317, -392, 470, -392, 470, -692, 300, -707, 287, -707, 287, -434, 432,
       -721, 276, -430, 437, -722, 276, -438, 429, -438, 429, -728, 268,
       -12880},
      {315, -395, 470, -395, 470, -694, 301, -708, 292, -708, 292, -419, 443,
       -718, 280, -432, 436, -719, 278, -438, 429, -438, 429, -729, 268,
       -12880},
      {317, -393, 469, -393, 469, -690, 308, -702, 295, -702, 295, -416, 446,
       -713, 279, -433, 431, -729, 270, -442, 425, -442, 425, -735, 259,
       -12899},
      {315, -392, 473, -392, 473, -690, 302, -707, 288, -707, 288, -415, 450,
       -719, 275, -434, 437, -724, 274, -436, 432, -436, 432, -729, 266,
       -12881},
  };
  for (const std::vector<int32_t>& segment : captures) {
    learn::Code code{};
    CHECK(learn::decodeSegment(segment, code));
    CHECK(code.protocol == Protocol::Came);
    CHECK_EQ(code.key, uint64_t{0x3A9});
  }
}

// One short high corrupted to 650 µs (between 350 and 1050): interference, not
// a remote. Other frames of the press decode; this one must not.
TEST(rejects_inconsistent_pulse) {
  std::vector<int32_t> frame = frameOf(keyFile(Protocol::Princeton, 0, 24, 0x5A5A5A, 350));
  for (size_t i = 0; i + 1 < frame.size(); i += 2) {
    if (frame[i] == 350) {
      frame[i] = 650;
      break;
    }
  }
  learn::Code code{};
  CHECK(!learn::decodeSegment(frame, code));
}

// Pairs of 1:20 (1:8 would pass as protocol 7's 1:6): the groups are
// consistent but far from any protocol's bit shape.
TEST(rejects_wrong_bit_shape) {
  std::vector<int32_t> frame;
  for (int i = 0; i < 24; ++i) {
    frame.push_back(i % 3 ? 350 : 7000);
    frame.push_back(i % 3 ? -7000 : -350);
  }
  frame.push_back(1837);
  frame.push_back(-31 * 1837);
  learn::Code code{};
  CHECK(!learn::decodeSegment(frame, code));
}
