// Two-press learning session: hear a code, confirm it with a second press,
// then save or discard. Pure C++17: no Arduino headers (host-tested).
#pragma once

#include <cstdint>

#include "listener.h"

namespace learn {

constexpr uint32_t kHeardTimeoutMs = 15000;  // wait for the confirming press
constexpr uint32_t kSavedShowMs = 1500;      // "Saved" screen before listening again

enum class State { Listening, Heard, Captured, Rolling, Saved };
enum class Event { None, Heard, Captured, Rolling, SaveRequested, Discarded, BackToListening };

class Session {
 public:
  State state() const { return state_; }
  const Capture& captured() const { return first_; }  // valid in Captured / Saved

  Event onPress(const Capture& press, uint32_t now_ms);
  Event onButtonA(uint32_t now_ms);  // Captured -> SaveRequested (state unchanged); Rolling -> BackToListening
  Event onButtonB(uint32_t now_ms);  // Captured -> Discarded; Heard/Rolling -> BackToListening
  void markSaved(uint32_t now_ms);   // Captured -> Saved
  Event tick(uint32_t now_ms);       // Heard timeout, end of Saved -> BackToListening

 private:
  Event toListening(Event event);

  State state_ = State::Listening;
  Capture first_;
  uint32_t since_ms_ = 0;
};

}  // namespace learn
