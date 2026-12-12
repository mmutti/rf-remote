#include <cmath>
#include <fstream>
#include <sstream>

#include "audio/sounds_file.h"
#include "test.h"

namespace {

SoundsParse parseExample(const std::string& name) {
  std::ifstream in("sounds/" + name, std::ios::binary);
  std::stringstream buffer;
  buffer << in.rdbuf();
  return parseSoundsFile(buffer.str());
}

}  // namespace

TEST(default_example_parses) {
  SoundsParse r = parseExample("default.txt");
  CHECK_EQ(r.error, std::string());
  CHECK_EQ(r.file.customCount(), kCueCount);
  CHECK(!r.file.fit);
}

TEST(default_example_matches_builtin) {
  SoundsParse r = parseExample("default.txt");
  for (int i = 0; i < kCueCount; ++i) {
    const Cue cue = static_cast<Cue>(i);
    const std::vector<Note>& file = r.file.notes(cue);
    const std::vector<Note>& builtin = cueNotes(cue);
    CHECK_EQ(file.size(), builtin.size());
    for (size_t n = 0; n < file.size() && n < builtin.size(); ++n) {
      const double off = std::fabs(file[n].freq_hz - builtin[n].freq_hz) / builtin[n].freq_hz;
      if (off > 0.03) CHECK_EQ(std::string(cueName(cue)) + " note " + std::to_string(n), std::string("within 3%"));
    }
  }
}

TEST(eightbit_example_parses) {
  SoundsParse r = parseExample("8bit.txt");
  CHECK_EQ(r.error, std::string());
  CHECK_EQ(r.file.customCount(), kCueCount);
}

TEST(eightbit_example_is_loud) {
  SoundsParse r = parseExample("8bit.txt");
  for (int i = 0; i < kCueCount; ++i) {
    for (const Note& note : r.file.notes(static_cast<Cue>(i))) {
      if (note.freq_hz != 0 && (note.freq_hz < 1500 || note.freq_hz > 3500)) {
        CHECK_EQ(std::string(cueName(static_cast<Cue>(i))) + " " + std::to_string(note.freq_hz), std::string("1500..3500 Hz"));
      }
    }
  }
}

TEST(eightbit_example_navigation_short) {
  SoundsParse r = parseExample("8bit.txt");
  for (Cue cue : {Cue::Up, Cue::Down}) {
    const std::vector<Note>& notes = r.file.notes(cue);
    CHECK_EQ(notes.size(), 1u);
    CHECK(notesDurationMs(notes) <= 100);
  }
  const std::vector<Note>& first = r.file.notes(Cue::FirstGate);
  CHECK_EQ(first.size(), 2u);
  CHECK(first.size() == 2 && first[0].freq_hz == first[1].freq_hz);
}

TEST(eightbit_example_error_descends) {
  SoundsParse r = parseExample("8bit.txt");
  uint16_t previous = 0xFFFF;
  for (const Note& note : r.file.notes(Cue::Error)) {
    if (note.freq_hz == 0) continue;
    CHECK(note.freq_hz < previous);
    previous = note.freq_hz;
  }
}

TEST(eightbit_example_fanfares_short) {
  SoundsParse r = parseExample("8bit.txt");
  for (Cue cue : {Cue::PowerOn, Cue::Sent, Cue::Saved}) CHECK(notesDurationMs(r.file.notes(cue)) <= 1500);
}
