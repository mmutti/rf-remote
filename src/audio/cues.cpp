#include "cues.h"

const std::vector<Note>& cueNotes(Cue cue) {
  static const std::vector<Note> kPowerOn{{1500, 80}, {3000, 80}};
  static const std::vector<Note> kUp{{3500, 40}};
  static const std::vector<Note> kDown{{2000, 40}};
  static const std::vector<Note> kFirstGate{{2700, 40}, {2700, 40}};
  static const std::vector<Note> kSent{{2000, 60}, {2700, 60}, {3500, 100}};
  static const std::vector<Note> kError{{1200, 200}, {800, 300}};
  static const std::vector<Note> kPowerOff{{3000, 80}, {1500, 120}};
  static const std::vector<Note> kWifiOn{{2500, 50}, {3500, 50}, {2500, 50}, {3500, 50}};
  static const std::vector<Note> kWifiOff{{3500, 50}, {2500, 250}};
  static const std::vector<Note> kLearnOn{{3000, 80}, {1500, 80}, {3000, 80}};
  static const std::vector<Note> kHeard{{2700, 120}};
  static const std::vector<Note> kCaptured{{3500, 60}, {3500, 60}, {3500, 60}};
  static const std::vector<Note> kSaved{{2000, 60}, {3500, 200}};
  switch (cue) {
    case Cue::PowerOn: return kPowerOn;
    case Cue::Up: return kUp;
    case Cue::Down: return kDown;
    case Cue::FirstGate: return kFirstGate;
    case Cue::Sent: return kSent;
    case Cue::Error: return kError;
    case Cue::PowerOff: return kPowerOff;
    case Cue::WifiOn: return kWifiOn;
    case Cue::WifiOff: return kWifiOff;
    case Cue::LearnOn: return kLearnOn;
    case Cue::Heard: return kHeard;
    case Cue::Captured: return kCaptured;
    case Cue::Saved: return kSaved;
  }
  return kError;
}

Cue navigationCue(bool moved_up, int new_index) {
  if (new_index == 0) return Cue::FirstGate;
  return moved_up ? Cue::Up : Cue::Down;
}
