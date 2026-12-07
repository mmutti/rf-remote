#include "session.h"

namespace learn {

Event Session::toListening(Event event) {
  state_ = State::Listening;
  first_ = Capture{};
  return event;
}

Event Session::onPress(const Capture& press, uint32_t now_ms) {
  if (press.kind == Capture::Kind::None) return Event::None;
  if (state_ == State::Listening) {
    first_ = press;
    state_ = State::Heard;
    since_ms_ = now_ms;
    return Event::Heard;
  }
  if (state_ == State::Heard) {
    state_ = sameCode(first_, press) ? State::Captured : State::Rolling;
    since_ms_ = now_ms;
    return state_ == State::Captured ? Event::Captured : Event::Rolling;
  }
  return Event::None;  // Captured, Rolling, Saved: waiting for a button or the timer
}

Event Session::onButtonA(uint32_t /*now_ms*/) {
  if (state_ == State::Captured) return Event::SaveRequested;
  if (state_ == State::Rolling) return toListening(Event::BackToListening);
  return Event::None;
}

Event Session::onButtonB(uint32_t /*now_ms*/) {
  if (state_ == State::Captured) return toListening(Event::Discarded);
  if (state_ == State::Heard || state_ == State::Rolling) return toListening(Event::BackToListening);
  return Event::None;
}

void Session::markSaved(uint32_t now_ms) {
  if (state_ != State::Captured) return;
  state_ = State::Saved;
  since_ms_ = now_ms;
}

Event Session::tick(uint32_t now_ms) {
  const uint32_t elapsed = now_ms - since_ms_;  // wrap-safe for now_ms >= since_ms_
  if (state_ == State::Heard && elapsed >= kHeardTimeoutMs) return toListening(Event::BackToListening);
  if (state_ == State::Saved && elapsed >= kSavedShowMs) return toListening(Event::BackToListening);
  return Event::None;
}

}  // namespace learn
