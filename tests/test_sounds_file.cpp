#include <string>

#include "audio/sounds_file.h"
#include "test.h"

namespace {

std::string describe(const std::vector<Note>& notes) {
  std::string out = "{";
  for (const Note& n : notes) {
    out += "{" + std::to_string(n.freq_hz) + "," + std::to_string(n.ms) + "," + std::to_string(n.gap_ms) + "}";
  }
  return out + "}";
}

// Compares as text so a failure prints both note lists.
#define CHECK_NOTES(actual, ...) CHECK_EQ(describe(actual), describe(std::vector<Note>{__VA_ARGS__}))

SoundsParse parse(const std::string& text) { return parseSoundsFile(text); }

void checkError(const std::string& text, const std::string& expected) {
  SoundsParse result = parse(text);
  CHECK(!result.ok);
  CHECK_EQ(result.error, expected);
  CHECK_EQ(result.file.customCount(), 0);
}

}  // namespace

TEST(cue_names_round_trip) {
  for (int i = 0; i < kCueCount; ++i) {
    Cue cue = static_cast<Cue>(i);
    Cue back = Cue::Error;
    CHECK(cueFromName(cueName(cue), back));
    CHECK(back == cue);
  }
  Cue cue = Cue::Error;
  CHECK(cueFromName("firstgate", cue));
  CHECK(cue == Cue::FirstGate);
  CHECK(!cueFromName("Nope", cue));
}

TEST(parses_basic_line) {
  SoundsParse r = parse("Up:d=8,o=6,b=120:a");
  CHECK(r.ok);
  CHECK_NOTES(r.file.notes(Cue::Up), {1760, 235, 15});
  CHECK_EQ(r.file.customCount(), 1);
}

TEST(defaults_d4_o6_b63) { CHECK_NOTES(parse("Sent::c").file.notes(Cue::Sent), {1047, 937, 15}); }

TEST(duration_sharp_octave_dot) {
  CHECK_NOTES(parse("Sent:d=4,o=5,b=100:16c#7.").file.notes(Cue::Sent), {2217, 210, 15});
  CHECK_NOTES(parse("Sent:d=4,o=5,b=100:16c#.7").file.notes(Cue::Sent), {2217, 210, 15});
}

TEST(h_is_b_and_p_is_rest) {
  CHECK_NOTES(parse("Sent:d=4,o=6,b=120:h,p").file.notes(Cue::Sent), {1976, 485, 15}, {0, 500, 0});
}

TEST(short_note_gap_is_quarter) { CHECK_NOTES(parse("Up:d=32,o=7,b=400:a").file.notes(Cue::Up), {3520, 15, 4}); }

TEST(case_insensitive) {
  CHECK_NOTES(parse("powerON:D=8,O=6,B=120:A").file.notes(Cue::PowerOn), {1760, 235, 15});
}

TEST(comments_blank_crlf_bom) {
  SoundsParse r = parse("\xEF\xBB\xBF# hi\r\n\r\nUp:d=8,o=6,b=120:a\r\n");
  CHECK(r.ok);
  CHECK_NOTES(r.file.notes(Cue::Up), {1760, 235, 15});
}

TEST(spaces_anywhere) {
  SoundsParse r = parse(" Up : d = 8, o = 6, b = 120 : a , a ");
  CHECK(r.ok);
  CHECK_EQ(r.file.notes(Cue::Up).size(), 2u);
}

TEST(trailing_comma_ok) {
  SoundsParse r = parse("Up:d=8,o=6,b=120:a,a,");
  CHECK(r.ok);
  CHECK_EQ(r.file.notes(Cue::Up).size(), 2u);
}

TEST(fit_on_shifts_melody) {
  SoundsParse r = parse("fit=on\nUp:d=8,o=4,b=120:a");
  CHECK(r.ok);
  CHECK(r.file.fit);
  CHECK_EQ(r.file.notes(Cue::Up)[0].freq_hz, 1760);
}

TEST(fit_off_by_default) {
  SoundsParse r = parse("Up:d=8,o=4,b=120:a");
  CHECK(!r.file.fit);
  CHECK_EQ(r.file.notes(Cue::Up)[0].freq_hz, 440);
  SoundsParse off = parse("FIT=off\nUp:d=8,o=4,b=120:a");
  CHECK(off.ok);
  CHECK(!off.file.fit);
  CHECK_EQ(off.file.notes(Cue::Up)[0].freq_hz, 440);
}

TEST(missing_cues_use_builtin) {
  SoundsParse r = parse("Up::a");
  CHECK(r.file.isCustom(Cue::Up));
  CHECK(!r.file.isCustom(Cue::Down));
  CHECK(&r.file.notes(Cue::Down) == &cueNotes(Cue::Down));
}

TEST(notes_duration) { CHECK_EQ(notesDurationMs({{1000, 100, 15}, {0, 50, 0}}), 165u); }

TEST(error_unknown_cue) { checkError("Sendt:d=4:c", "line 1: unknown cue \"Sendt\""); }

TEST(error_duplicate_cue) { checkError("Up::a\nup::b", "line 2: duplicate cue \"up\""); }

TEST(error_bad_note) { checkError("\nSent::c,x", "line 2 (Sent): bad note \"x\""); }

TEST(error_bad_setting) {
  checkError("Up:d=3,o=6,b=120:a", "line 1 (Up): bad setting \"d=3\"");
  checkError("Up:d=4,o=9,b=120:a", "line 1 (Up): bad setting \"o=9\"");
  checkError("Up:d=4,o=6,b=901:a", "line 1 (Up): bad setting \"b=901\"");
}

TEST(error_missing_parts) { checkError("Up=a", "line 1: expected Name:settings:notes"); }

TEST(error_no_notes) { checkError("Up:d=4:", "line 1 (Up): no notes"); }

TEST(error_too_long) { checkError("Sent:d=1,o=6,b=25:c,c", "line 1 (Sent): 19.2 s, longer than 10 s"); }

TEST(error_too_many_notes) {
  std::string line = "Sent:d=32,o=6,b=600:";
  for (int i = 0; i < 257; ++i) line += "c,";
  checkError(line, "line 1 (Sent): 257 notes, more than 256");
}

TEST(error_note_too_short) { checkError("Up:d=32,o=6,b=900:a", "line 1 (Up): note shorter than 10 ms"); }

TEST(error_bad_fit) {
  checkError("fit=maybe", "line 1: bad setting \"fit=maybe\"");
  checkError("fit=on\nfit=on", "line 2: fit given twice");
}

TEST(error_file_too_large) { checkError(std::string(8193, '#'), "file larger than 8 KB"); }

// Learn mode keeps listening while Heard plays; the receiver buffer holds
// about 0.45 s, so a longer Heard would lose the second press.
TEST(error_heard_too_long) { checkError("Heard:d=4,o=7,b=120:e", "line 1 (Heard): 0.5 s, longer than 0.4 s"); }

TEST(heard_up_to_limit_ok) { CHECK(parse("Heard:d=8,o=7,b=150:e,e").ok); }
