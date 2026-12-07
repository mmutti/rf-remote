#include "learn/session.h"
#include "test.h"

namespace {

using learn::Capture;
using learn::Event;
using learn::State;

Capture key(uint64_t value) {
  Capture c;
  c.kind = Capture::Kind::Key;
  c.code = {sig::Protocol::Princeton, 1, 24, value, 350};
  return c;
}

Capture none() { return Capture{}; }

// A session that has captured `value` at time 1000.
learn::Session captured(uint64_t value) {
  learn::Session session;
  session.onPress(key(value), 0);
  session.onPress(key(value), 1000);
  return session;
}

}  // namespace

TEST(first_press_is_heard) {
  learn::Session session;
  CHECK(session.state() == State::Listening);
  CHECK(session.onPress(key(1), 0) == Event::Heard);
  CHECK(session.state() == State::Heard);
}

TEST(same_second_press_captures) {
  learn::Session session;
  session.onPress(key(0x5A5A5A), 0);
  CHECK(session.onPress(key(0x5A5A5A), 2000) == Event::Captured);
  CHECK(session.state() == State::Captured);
  CHECK_EQ(session.captured().code.key, uint64_t{0x5A5A5A});
}

TEST(different_second_press_is_rolling) {
  learn::Session session;
  session.onPress(key(1), 0);
  CHECK(session.onPress(key(2), 2000) == Event::Rolling);
  CHECK(session.state() == State::Rolling);
}

TEST(heard_times_out_after_15s) {
  learn::Session session;
  session.onPress(key(1), 1000);
  CHECK(session.tick(15999) == Event::None);
  CHECK(session.state() == State::Heard);
  CHECK(session.tick(16000) == Event::BackToListening);
  CHECK(session.state() == State::Listening);
}

TEST(none_press_ignored) {
  learn::Session session;
  CHECK(session.onPress(none(), 0) == Event::None);
  CHECK(session.state() == State::Listening);
  session.onPress(key(1), 0);
  CHECK(session.onPress(none(), 100) == Event::None);
  CHECK(session.state() == State::Heard);
}

TEST(presses_ignored_while_captured) {
  learn::Session session = captured(1);
  CHECK(session.onPress(key(2), 2000) == Event::None);
  CHECK(session.state() == State::Captured);
  CHECK_EQ(session.captured().code.key, uint64_t{1});
}

TEST(captured_save_flow) {
  learn::Session session = captured(1);
  CHECK(session.onButtonA(2000) == Event::SaveRequested);
  CHECK(session.state() == State::Captured);
  session.markSaved(5000);
  CHECK(session.state() == State::Saved);
  CHECK(session.tick(6499) == Event::None);
  CHECK(session.tick(6500) == Event::BackToListening);
  CHECK(session.state() == State::Listening);
}

TEST(captured_b_discards) {
  learn::Session session = captured(1);
  CHECK(session.onButtonB(2000) == Event::Discarded);
  CHECK(session.state() == State::Listening);
}

TEST(rolling_dismissed_by_a_or_b) {
  learn::Session a;
  a.onPress(key(1), 0);
  a.onPress(key(2), 100);
  CHECK(a.onButtonA(200) == Event::BackToListening);
  CHECK(a.state() == State::Listening);
  learn::Session b;
  b.onPress(key(1), 0);
  b.onPress(key(2), 100);
  CHECK(b.onButtonB(200) == Event::BackToListening);
  CHECK(b.state() == State::Listening);
}

TEST(b_cancels_heard) {
  learn::Session session;
  session.onPress(key(1), 0);
  CHECK(session.onButtonA(100) == Event::None);
  CHECK(session.state() == State::Heard);
  CHECK(session.onButtonB(200) == Event::BackToListening);
  CHECK(session.state() == State::Listening);
}

TEST(receiver_present_threshold) {
  CHECK(!learn::receiverPresent(0));
  CHECK(!learn::receiverPresent(49));
  CHECK(learn::receiverPresent(50));
  CHECK(learn::receiverPresent(900));
}
