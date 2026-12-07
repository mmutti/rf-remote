#include "learn/listener.h"
#include "learn/raw_cleaner.h"
#include "learn/session.h"
#include "signal/encoders.h"
#include "test.h"

namespace {

using learn::Capture;

// Receiver noise: alternating-sign durations of 60-250 µs summing to `ms`.
std::vector<int32_t> noise(int ms, uint32_t seed) {
  std::vector<int32_t> out;
  int64_t left = static_cast<int64_t>(ms) * 1000;
  bool high = true;
  while (left > 0) {
    seed = seed * 1664525u + 1013904223u;
    int32_t d = 60 + static_cast<int32_t>((seed >> 16) % 191);
    out.push_back(high ? d : -d);
    high = !high;
    left -= d;
  }
  return out;
}

void append(std::vector<int32_t>& to, const std::vector<int32_t>& from) { to.insert(to.end(), from.begin(), from.end()); }

void feedAll(learn::Listener& listener, const std::vector<int32_t>& durations) {
  for (int32_t d : durations) listener.feed(d);
}

std::vector<int32_t> princeton(uint64_t key) {
  sig::SubFile file;
  file.frequency_hz = 433920000;
  file.protocol = sig::Protocol::Princeton;
  file.te_us = 350;
  file.keys.push_back({key, 24});
  return sig::encode(file);
}

// A frame no rc-switch protocol decodes: +1500 head, 15 pairs (-400 or -1200, +800), gap.
std::vector<int32_t> unknownFrame(const std::vector<bool>& pattern) {
  std::vector<int32_t> frame{1500};
  for (bool longLow : pattern) {
    frame.push_back(longLow ? -1200 : -400);
    frame.push_back(800);
  }
  frame.push_back(-15000);
  return frame;
}

const std::vector<bool> kPattern{true, false, false, true, true, false, true, false,
                                 false, false, true, true, true, false, true};

std::vector<int32_t> press(const std::vector<int32_t>& signal, uint32_t seed) {
  std::vector<int32_t> stream = noise(200, seed);
  append(stream, signal);
  append(stream, noise(400, seed + 1));
  return stream;
}

Capture keyCapture(uint64_t key, int te) {
  Capture c;
  c.kind = Capture::Kind::Key;
  c.code = {sig::Protocol::Princeton, 1, 24, key, te};
  return c;
}

Capture rawCapture(const std::vector<int32_t>& representative) {
  Capture c;
  c.kind = Capture::Kind::Raw;
  c.representative = representative;
  c.raw = representative;
  return c;
}

}  // namespace

TEST(princeton_press_yields_key) {
  learn::Listener listener;
  feedAll(listener, press(princeton(0x5A5A5A), 1));
  Capture c;
  CHECK(listener.takePress(c));
  CHECK(c.kind == Capture::Kind::Key);
  CHECK_EQ(c.code.key, uint64_t{0x5A5A5A});
  CHECK(c.segments >= 8);
  CHECK(!listener.takePress(c));
}

TEST(noise_yields_no_capture) {
  learn::Listener listener;
  feedAll(listener, noise(10000, 7));
  Capture c;
  CHECK(!listener.takePress(c));
}

TEST(long_hold_is_one_press) {
  std::vector<int32_t> signal;
  for (int i = 0; i < 12; ++i) append(signal, princeton(0x5A5A5A));
  learn::Listener listener;
  feedAll(listener, press(signal, 3));
  Capture c;
  CHECK(listener.takePress(c));
  CHECK(c.kind == Capture::Kind::Key);
  CHECK(!listener.takePress(c));
}

TEST(two_presses_are_separate) {
  std::vector<int32_t> stream = press(princeton(0x5A5A5A), 5);
  append(stream, noise(500, 9));
  append(stream, press(princeton(0x123456), 11));
  learn::Listener listener;
  feedAll(listener, stream);
  Capture first;
  Capture second;
  CHECK(listener.takePress(first));
  CHECK(listener.takePress(second));
  CHECK_EQ(first.code.key, uint64_t{0x5A5A5A});
  CHECK_EQ(second.code.key, uint64_t{0x123456});
}

TEST(split_pulse_is_merged) {
  std::vector<int32_t> split;
  for (int32_t d : princeton(0x5A5A5A)) {
    if (d > 0) {
      split.push_back(d / 2);
      split.push_back(d - d / 2);
    } else {
      split.push_back(d);
    }
  }
  learn::Listener listener;
  feedAll(listener, press(split, 13));
  Capture c;
  CHECK(listener.takePress(c));
  CHECK(c.kind == Capture::Kind::Key);
  CHECK_EQ(c.code.key, uint64_t{0x5A5A5A});
}

TEST(unknown_signal_yields_raw) {
  std::vector<int32_t> signal;
  for (int i = 0; i < 5; ++i) append(signal, unknownFrame(kPattern));
  learn::Listener listener;
  feedAll(listener, press(signal, 17));
  Capture c;
  CHECK(listener.takePress(c));
  CHECK(c.kind == Capture::Kind::Raw);
  CHECK_EQ(c.representative.size(), size_t{32});
  CHECK_EQ(c.raw.size() % 32, size_t{0});
  CHECK(c.raw.size() >= 96);
  CHECK(!c.raw.empty() && c.raw.back() <= -learn::kGapUs);
}

// The press's frames, with receiver jitter, come out as one clean frame
// repeated kCleanFrames times.
TEST(raw_press_is_cleaned) {
  std::vector<int32_t> signal;
  uint32_t seed = 61;
  for (int i = 0; i < 5; ++i) {
    for (int32_t d : unknownFrame(kPattern)) {
      seed = seed * 1664525u + 1013904223u;
      const int32_t jitter = static_cast<int32_t>((seed >> 16) % 41) - 20;
      signal.push_back(d <= -learn::kGapUs ? d : d + jitter);
    }
  }
  learn::Listener listener;
  feedAll(listener, press(signal, 59));
  Capture c;
  CHECK(listener.takePress(c));
  CHECK(c.kind == Capture::Kind::Raw);
  CHECK(c.raw_cleaned);
  CHECK_EQ(c.raw.size(), size_t{32 * learn::kCleanFrames});
  for (size_t i = 32; i < c.raw.size(); ++i) CHECK_EQ(c.raw[i], c.raw[i % 32]);
}

TEST(raw_capped_at_2000) {
  std::vector<int32_t> signal;
  for (int i = 0; i < 100; ++i) append(signal, unknownFrame(kPattern));
  learn::Listener listener;
  feedAll(listener, press(signal, 19));
  Capture c;
  CHECK(listener.takePress(c));
  CHECK(c.kind == Capture::Kind::Raw);
  CHECK(c.raw.size() <= 2000);
  CHECK(!c.raw.empty() && c.raw.back() <= -learn::kGapUs);
}

TEST(same_code_rules) {
  CHECK(learn::sameCode(keyCapture(0x5A5A5A, 350), keyCapture(0x5A5A5A, 330)));
  CHECK(!learn::sameCode(keyCapture(0x5A5A5A, 350), keyCapture(0x5A5A5B, 350)));
  const std::vector<int32_t> frame = unknownFrame(kPattern);
  CHECK(!learn::sameCode(keyCapture(0x5A5A5A, 350), rawCapture(frame)));
  CHECK(learn::sameCode(rawCapture(frame), rawCapture(frame)));

  std::vector<int32_t> jitter = frame;
  for (size_t i = 0; i < jitter.size(); ++i) jitter[i] = static_cast<int32_t>(jitter[i] * (i % 2 ? 1.1 : 0.9));
  CHECK(learn::sameCode(rawCapture(frame), rawCapture(jitter)));

  std::vector<bool> rolled = kPattern;
  for (int i = 0; i < 7; ++i) rolled[i] = !rolled[i];  // 7 of 32 positions differ
  CHECK(!learn::sameCode(rawCapture(frame), rawCapture(unknownFrame(rolled))));

  std::vector<int32_t> shorter(frame.begin() + 2, frame.end());
  CHECK(!learn::sameCode(rawCapture(frame), rawCapture(shorter)));
}

// Receiver noise has gaps of 4-6 ms now and then (seen on the device). Noise
// segments of equal length in a row must not pass for a RAW signal: they
// contain pulses far shorter than any remote's.
TEST(noise_segments_never_make_raw) {
  std::vector<int32_t> segment;
  const int32_t values[] = {20, 150, 45, 300, 12, 95, 210, 33};
  for (int i = 0; i < 40; ++i) segment.push_back(i % 2 ? -values[i % 8] : values[i % 8]);
  segment.push_back(-5000);
  std::vector<int32_t> signal;
  for (int i = 0; i < 5; ++i) append(signal, segment);
  learn::Listener listener;
  feedAll(listener, press(signal, 23));
  Capture c;
  CHECK(!listener.takePress(c));  // noise segments do not even make a press
}

namespace {

// Receiver noise as seen on the device: besides the short pulses, a LOW of
// 5 ms closes a noise "frame" every `every_ms` (6 per second on USB power).
std::vector<int32_t> noiseWithGaps(int ms, int every_ms, uint32_t seed) {
  std::vector<int32_t> out;
  for (int done = 0; done < ms; done += every_ms) {
    append(out, noise(every_ms, seed++));
    if (out.back() < 0) out.push_back(90);
    out.push_back(-5000);
  }
  return out;
}

}  // namespace

TEST(noise_frames_do_not_hold_a_press) {
  std::vector<int32_t> stream = noiseWithGaps(500, 150, 29);
  append(stream, princeton(0x5A5A5A));
  append(stream, noiseWithGaps(1000, 150, 31));
  learn::Listener listener;
  feedAll(listener, stream);
  Capture c;
  CHECK(listener.takePress(c));
  CHECK(c.kind == Capture::Kind::Key);
  CHECK_EQ(c.code.key, uint64_t{0x5A5A5A});
}

TEST(noise_frames_alone_make_no_press) {
  learn::Listener listener;
  feedAll(listener, noiseWithGaps(5000, 150, 37));
  feedAll(listener, noise(1000, 41));  // would end any press
  Capture c;
  CHECK(!listener.takePress(c));
}

namespace {

// HCS301-style rolling-code frame: 23 TE preamble, 10 TE low header, 66 PWM
// bits (one = TE high + 2 TE low), 39 TE guard. From TE 400 µs the header
// closes a segment and the preamble alone looks like an 11-bit rc-switch frame.
std::vector<int32_t> keeloqFrame(int te, uint64_t hopping) {
  const uint64_t fixed = 0x2A5A5A5A5ull;
  std::vector<int32_t> frame;
  for (int i = 0; i < 23; ++i) frame.push_back(i % 2 ? -te : te);
  frame.push_back(-10 * te);
  for (int i = 0; i < 66; ++i) {
    const bool one = i < 32 ? (hopping >> i) & 1 : (fixed >> (i - 32)) & 1;
    frame.push_back(one ? te : 2 * te);
    frame.push_back(one ? -2 * te : -te);
  }
  frame.back() = -39 * te;
  return frame;
}

Capture keeloqPress(int te, uint64_t hopping, uint32_t seed) {
  std::vector<int32_t> signal;
  for (int i = 0; i < 4; ++i) append(signal, keeloqFrame(te, hopping));
  learn::Listener listener;
  feedAll(listener, press(signal, seed));
  Capture c;
  listener.takePress(c);
  return c;
}

}  // namespace

TEST(keeloq_presses_are_never_captured) {
  for (int te : {380, 400, 420, 450}) {
    learn::Session session;
    session.onPress(keeloqPress(te, 0x12345678, 43), 0);
    session.onPress(keeloqPress(te, 0x9ABCDEF0, 47), 2000);
    CHECK(session.state() != learn::State::Captured);
  }
}

// Minutes of noise whose LOWs reach the gap length and whose pulses are all
// 80-400 µs, so the noise filter never fires. Three bursts of similar length
// in a row make a RAW press now and then (spec: >= 3 segments, counts +-2);
// two presses never match, so nothing is ever captured.
TEST(long_noise_with_gaps_is_never_captured) {
  learn::Listener listener;
  learn::Session session;
  uint32_t seed = 53;
  auto next = [&seed](uint32_t range) {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<int32_t>((seed >> 8) % range);
  };
  int presses = 0;
  for (int second = 0; second < 180; ++second) {
    for (int burst = 0; burst < 6; ++burst) {
      std::vector<int32_t> chunk{-(4000 + next(2000))};
      for (int n = 8 + next(60); n > 0; --n) {
        const int32_t d = 80 + next(321);
        chunk.push_back(chunk.size() % 2 ? d : -d);
      }
      if (chunk.back() < 0) chunk.push_back(80 + next(321));
      chunk.push_back(-(4000 + next(2000)));
      feedAll(listener, chunk);
      feedAll(listener, noise(100, seed));
    }
    feedAll(listener, noise(400, seed));
    Capture c;
    while (listener.takePress(c)) {
      ++presses;
      const uint32_t now = static_cast<uint32_t>(second) * 1000;
      CHECK(c.kind != Capture::Kind::Key);
      session.onPress(c, now);
      CHECK(session.state() != learn::State::Captured);
      if (session.state() == learn::State::Rolling) session.onButtonB(now);
    }
  }
  CHECK(presses >= 100);  // the bursts did reach the press logic
}
