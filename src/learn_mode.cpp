#include "learn_mode.h"

#include <M5Unified.h>

#include <string>
#include <vector>

#include "codes.h"
#include "learn/save.h"
#include "learn/session.h"
#include "power.h"
#include "receiver.h"
#include "signal/sub_writer.h"
#include "sound.h"
#include "ui.h"

namespace {

constexpr size_t kDrainChunk = 256;
constexpr uint32_t kErrorShowMs = 1500;

learn::Listener listener;
learn::Session session;
String savedName;
String lastPress;  // last press worth reporting, shown while listening

const char* protocolLabel(const learn::Code& code) {
  switch (code.protocol) {
    case sig::Protocol::Princeton: return "Princeton";
    case sig::Protocol::Came: return "CAME";
    case sig::Protocol::NiceFlo: return "Nice FLO";
    default: return "RcSwitch";
  }
}

String keyHex(const learn::Code& code) {
  char text[20];
  snprintf(text, sizeof(text), "%0*llX", (code.bits + 3) / 4, static_cast<unsigned long long>(code.key));
  return text;
}

// One line describing a press, for the screen and the serial log.
String describe(const learn::Capture& c) {
  switch (c.kind) {
    case learn::Capture::Kind::Key: {
      String text = protocolLabel(c.code);
      if (c.code.protocol == sig::Protocol::RcSwitch) text += " " + String(c.code.rcswitch_protocol);
      return text + " " + String(c.code.bits) + " bit key " + keyHex(c.code) + " TE " + String(c.code.te_us);
    }
    case learn::Capture::Kind::Raw:
      return "RAW " + String(static_cast<unsigned>(c.raw.size())) + " durations" + (c.raw_cleaned ? " cleaned" : "");
    default:
      return "nothing";
  }
}

// A press made only of receiver noise (pulses far shorter than any remote's).
bool noiseOnly(const learn::Capture& c) {
  if (c.kind != learn::Capture::Kind::None) return false;
  for (int32_t d : c.representative) {
    if (std::abs(d) < learn::kMinRawPulseUs) return true;
  }
  return c.representative.empty();
}

void logPress(const learn::Capture& c) {
  if (noiseOnly(c)) return;  // receiver noise closes a segment every few seconds
  lastPress = String(c.segments) + " frames, " + describe(c);
  Serial.printf("[learn] press: %d segments, %s\n", c.segments, describe(c).c_str());
  if (c.representative.empty()) return;
  String line = "[seg]";
  for (int32_t d : c.representative) line += " " + String(d);
  Serial.println(line);
}

void save(uint32_t now_ms) {
  std::vector<std::string> names;
  for (const String& name : codesList()) names.push_back(name.c_str());
  const std::string name = learn::nextNewName(names);
  const std::string text = sig::writeSubFile(learn::toSubFile(session.captured()));
  bool ok = !text.empty() && sig::parseSubFile(text).ok;
  if (ok) {
    receiverStop();  // no edge capture while the flash is written
    ok = codesWrite(name.c_str(), text);
    listener = learn::Listener();
    receiverStart();
  }
  if (!ok) {
    Serial.printf("[learn] cannot save %s\n", name.c_str());
    const bool played = soundPlay(Cue::Error);
    uiDrawMessage("ERROR", "Cannot save", TFT_RED);
    if (played) delay(kErrorShowMs);  // a press stops the sound and skips the wait
    return;
  }
  savedName = codesDisplayName(name.c_str());
  session.markSaved(now_ms);
  Serial.printf("[learn] saved %s\n", name.c_str());
  soundPlay(Cue::Saved);
}

// Sounds and side effects of a session event; true when something happened.
bool handle(learn::Event event, uint32_t now_ms) {
  switch (event) {
    case learn::Event::None: return false;
    case learn::Event::Heard: soundPlay(Cue::Heard); break;
    case learn::Event::Captured: soundPlay(Cue::Captured); break;
    case learn::Event::Rolling: soundPlay(Cue::Error); break;
    case learn::Event::SaveRequested: save(now_ms); break;
    case learn::Event::Discarded:
    case learn::Event::BackToListening: break;
  }
  return true;
}

}  // namespace


void learnEnter() {
  listener = learn::Listener();
  session = learn::Session();
  receiverStart();
}

void learnLeave() { receiverStop(); }

bool learnStep(bool a_pressed, bool b_short, uint32_t now_ms) {
  int32_t chunk[kDrainChunk];
  if (receiverTakeOverflow()) {
    while (receiverDrain(chunk, kDrainChunk) > 0) {
    }
    listener.reset();
    Serial.println("[learn] receiver buffer overflow");
  }
  for (size_t n = receiverDrain(chunk, kDrainChunk); n > 0; n = receiverDrain(chunk, kDrainChunk)) {
    for (size_t i = 0; i < n; ++i) listener.feed(chunk[i]);
  }

  bool activity = false;
  learn::Capture press;
  while (listener.takePress(press)) {
    logPress(press);
    activity |= handle(session.onPress(press, now_ms), now_ms);
  }
  if (a_pressed) activity |= handle(session.onButtonA(now_ms), now_ms);
  if (b_short) activity |= handle(session.onButtonB(now_ms), now_ms);
  activity |= handle(session.tick(now_ms), now_ms);
  return activity;
}

void learnDraw(uint32_t ms_left, uint32_t hold_b_ms) {
  const String last = lastPress.isEmpty() ? String("") : "\nLast: " + lastPress;
  LearnScreen screen{"LISTENING", TFT_CYAN, "Press a button on the remote near the receiver." + last, ""};
  switch (session.state()) {
    case learn::State::Listening: break;
    case learn::State::Heard:
      screen = {"PRESS AGAIN", TFT_YELLOW, "Got it. Press the same button again." + last, "[B] Cancel"};
      break;
    case learn::State::Captured: {
      const learn::Capture& c = session.captured();
      String body;
      if (c.kind == learn::Capture::Kind::Key) {
        body = String(protocolLabel(c.code)) + "\n" + String(c.code.bits) + " bit\nKey " + keyHex(c.code) + "\nTE " +
               String(c.code.te_us) + " us";
      } else {
        body = String(c.raw_cleaned ? "RAW cleaned" : "RAW as received") + "\n" +
               String(static_cast<unsigned>(c.raw.size())) + " pulses";
      }
      screen = {"CAPTURED", TFT_GREEN, body, "[A] Save [B] Discard"};
      break;
    }
    case learn::State::Rolling:
      screen = {"CODES DIFFER", TFT_RED, "Rolling code (cannot be copied) or another button.", "[A/B] OK"};
      break;
    case learn::State::Saved:
      screen = {"SAVED", TFT_GREEN, "Saved as\n" + savedName, ""};
      break;
  }
  uiDrawLearn(screen, ms_left, hold_b_ms, batteryPercent(), batteryLow());
}
