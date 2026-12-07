#include "audio/cues.h"
#include "test.h"

namespace {

bool sameNotes(const std::vector<Note>& actual, const std::vector<Note>& expected) {
  if (actual.size() != expected.size()) return false;
  for (size_t i = 0; i < actual.size(); ++i) {
    if (actual[i].freq_hz != expected[i].freq_hz || actual[i].ms != expected[i].ms) return false;
  }
  return true;
}

}  // namespace

TEST(navigation_up_and_down) {
  CHECK(navigationCue(true, 3) == Cue::Up);
  CHECK(navigationCue(false, 4) == Cue::Down);
}

TEST(up_to_first_is_first_gate) { CHECK(navigationCue(true, 0) == Cue::FirstGate); }

TEST(wrap_down_is_first_gate) { CHECK(navigationCue(false, 0) == Cue::FirstGate); }

TEST(single_gate_always_first) {
  CHECK(navigationCue(true, 0) == Cue::FirstGate);
  CHECK(navigationCue(false, 0) == Cue::FirstGate);
}

TEST(cue_table_matches_spec) {
  CHECK(sameNotes(cueNotes(Cue::PowerOn), {{1500, 80}, {3000, 80}}));
  CHECK(sameNotes(cueNotes(Cue::Up), {{3500, 40}}));
  CHECK(sameNotes(cueNotes(Cue::Down), {{2000, 40}}));
  CHECK(sameNotes(cueNotes(Cue::FirstGate), {{2700, 40}, {2700, 40}}));
  CHECK(sameNotes(cueNotes(Cue::Sent), {{2000, 60}, {2700, 60}, {3500, 100}}));
  CHECK(sameNotes(cueNotes(Cue::Error), {{1200, 200}, {800, 300}}));
  CHECK(sameNotes(cueNotes(Cue::PowerOff), {{3000, 80}, {1500, 120}}));
}

TEST(wifi_cues_match_spec) {
  CHECK(sameNotes(cueNotes(Cue::WifiOn), {{2500, 50}, {3500, 50}, {2500, 50}, {3500, 50}}));
  CHECK(sameNotes(cueNotes(Cue::WifiOff), {{3500, 50}, {2500, 250}}));
}

TEST(learn_cues_match_spec) {
  CHECK(sameNotes(cueNotes(Cue::LearnOn), {{3000, 80}, {1500, 80}, {3000, 80}}));
  CHECK(sameNotes(cueNotes(Cue::Heard), {{2700, 120}}));
  CHECK(sameNotes(cueNotes(Cue::Captured), {{3500, 60}, {3500, 60}, {3500, 60}}));
  CHECK(sameNotes(cueNotes(Cue::Saved), {{2000, 60}, {3500, 200}}));
}
