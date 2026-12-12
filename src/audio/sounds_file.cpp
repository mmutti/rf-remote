#include "sounds_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../config.h"
#include "octave_fit.h"

namespace {

// RTTTL defaults when a melody line leaves a setting out.
constexpr int kDefaultDuration = 4;
constexpr int kDefaultOctave = 6;
constexpr int kDefaultBpm = 63;
constexpr uint16_t kMaxGapMs = 15;  // silence that keeps repeated notes distinct

struct Settings {
  int duration = kDefaultDuration;
  int octave = kDefaultOctave;
  int bpm = kDefaultBpm;
};

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

std::string lowered(std::string text) {
  for (char& c : text) c = lower(c);
  return text;
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

// Drops spaces, tabs and carriage returns: hand-written lines may have them anywhere.
std::string compact(const std::string& line) {
  std::string out;
  for (char c : line) {
    if (c != ' ' && c != '\t' && c != '\r') out += c;
  }
  return out;
}

std::vector<std::string> splitCommas(const std::string& text) {
  std::vector<std::string> items;
  size_t start = 0;
  while (start <= text.size()) {
    size_t comma = text.find(',', start);
    if (comma == std::string::npos) comma = text.size();
    if (comma > start) items.push_back(text.substr(start, comma - start));  // skips empty items
    start = comma + 1;
  }
  return items;
}

// Parses a whole non-negative number; false unless `text` is only digits.
bool parseNumber(const std::string& text, int& value) {
  if (text.empty() || text.size() > 4) return false;
  value = 0;
  for (char c : text) {
    if (!isDigit(c)) return false;
    value = value * 10 + (c - '0');
  }
  return true;
}

bool validDuration(int d) { return d == 1 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32; }

bool parseSetting(const std::string& item, Settings& settings) {
  size_t eq = item.find('=');
  if (eq != 1) return false;
  int value = 0;
  if (!parseNumber(item.substr(2), value)) return false;
  switch (lower(item[0])) {
    case 'd':
      if (!validDuration(value)) return false;
      settings.duration = value;
      return true;
    case 'o':
      if (value < 1 || value > 8) return false;
      settings.octave = value;
      return true;
    case 'b':
      if (value < 25 || value > 900) return false;
      settings.bpm = value;
      return true;
    default:
      return false;
  }
}

// Semitone of a note letter within its octave (c = 0); -1 for a rest, -2 if invalid.
int semitone(char letter) {
  switch (letter) {
    case 'c': return 0;
    case 'd': return 2;
    case 'e': return 4;
    case 'f': return 5;
    case 'g': return 7;
    case 'a': return 9;
    case 'b':
    case 'h': return 11;
    case 'p': return -1;
    default: return -2;
  }
}

// One note item: [duration]letter[#][.][octave][.]
bool parseNote(const std::string& item, const Settings& settings, Note& note) {
  size_t i = 0;
  int duration = settings.duration;
  if (i < item.size() && isDigit(item[i])) {
    size_t start = i;
    while (i < item.size() && isDigit(item[i])) ++i;
    if (!parseNumber(item.substr(start, i - start), duration) || !validDuration(duration)) return false;
  }
  if (i >= item.size()) return false;
  const int step = semitone(lower(item[i++]));
  if (step == -2) return false;
  const bool rest = step == -1;
  bool sharp = false;
  if (!rest && i < item.size() && item[i] == '#') {
    sharp = true;
    ++i;
  }
  bool dotted = false;
  if (i < item.size() && item[i] == '.') {
    dotted = true;
    ++i;
  }
  int octave = settings.octave;
  if (!rest && i < item.size() && isDigit(item[i])) {
    octave = item[i++] - '0';
    if (octave < 1 || octave > 8) return false;
  }
  if (!dotted && i < item.size() && item[i] == '.') {
    dotted = true;
    ++i;
  }
  if (i != item.size()) return false;

  const double whole_ms = 240000.0 / settings.bpm;
  const long value = std::lround(whole_ms * (dotted ? 1.5 : 1.0) / duration);
  if (rest) {
    note = Note{0, static_cast<uint16_t>(value), 0};
    return true;
  }
  const int midi = (octave + 1) * 12 + step + (sharp ? 1 : 0);
  const long freq = std::lround(440.0 * std::pow(2.0, (midi - 69) / 12.0));
  const uint16_t gap = static_cast<uint16_t>(std::min<long>(kMaxGapMs, value / 4));
  note = Note{static_cast<uint16_t>(freq), static_cast<uint16_t>(value - gap), gap};
  return true;
}

std::string quoted(const std::string& text) { return "\"" + text + "\""; }

// Checks a parsed melody against the limits; returns the error, empty if fine.
std::string checkLimits(Cue cue, const std::vector<Note>& notes) {
  if (notes.empty()) return "no notes";
  if (notes.size() > MAX_CUE_NOTES) {
    return std::to_string(notes.size()) + " notes, more than " + std::to_string(MAX_CUE_NOTES);
  }
  for (const Note& note : notes) {
    if (note.ms + note.gap_ms < MIN_NOTE_MS) return "note shorter than " + std::to_string(MIN_NOTE_MS) + " ms";
  }
  const uint32_t total = notesDurationMs(notes);
  const uint32_t limit = cue == Cue::Heard ? MAX_HEARD_MS : MAX_CUE_MS;
  if (total > limit) {
    char text[48];
    snprintf(text, sizeof(text), "%.1f s, longer than %g s", total / 1000.0, limit / 1000.0);
    return text;
  }
  return "";
}

}  // namespace

const std::vector<Note>& SoundsFile::notes(Cue cue) const {
  const std::vector<Note>& melody = custom[static_cast<int>(cue)];
  return melody.empty() ? cueNotes(cue) : melody;
}

bool SoundsFile::isCustom(Cue cue) const { return !custom[static_cast<int>(cue)].empty(); }

int SoundsFile::customCount() const {
  int count = 0;
  for (const std::vector<Note>& melody : custom) count += melody.empty() ? 0 : 1;
  return count;
}

SoundsParse parseSoundsFile(const std::string& text) {
  SoundsParse result;
  if (text.size() > MAX_SOUNDS_BYTES) {
    result.error = "file larger than " + std::to_string(MAX_SOUNDS_BYTES / 1024) + " KB";
    return result;
  }
  SoundsFile file;
  bool fitSeen = false;
  size_t start = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;  // UTF-8 BOM
  for (int lineNo = 1; start <= text.size(); ++lineNo) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    const std::string line = compact(text.substr(start, end - start));
    start = end + 1;
    if (line.empty() || line[0] == '#') continue;
    const std::string where = "line " + std::to_string(lineNo);

    const size_t first = line.find(':');
    const size_t second = first == std::string::npos ? first : line.find(':', first + 1);
    if (first == std::string::npos && lowered(line).compare(0, 4, "fit=") == 0) {
      const std::string value = lowered(line.substr(4));
      if (fitSeen) {
        result.error = where + ": fit given twice";
        return result;
      }
      if (value != "on" && value != "off") {
        result.error = where + ": bad setting " + quoted(line);
        return result;
      }
      file.fit = value == "on";
      fitSeen = true;
      continue;
    }
    if (second == std::string::npos) {
      result.error = where + ": expected Name:settings:notes";
      return result;
    }

    const std::string name = line.substr(0, first);
    Cue cue;
    if (!cueFromName(name, cue)) {
      result.error = where + ": unknown cue " + quoted(name);
      return result;
    }
    if (file.isCustom(cue)) {
      result.error = where + ": duplicate cue " + quoted(name);
      return result;
    }
    const std::string melodyWhere = where + " (" + cueName(cue) + ")";

    Settings settings;
    for (const std::string& item : splitCommas(line.substr(first + 1, second - first - 1))) {
      if (!parseSetting(item, settings)) {
        result.error = melodyWhere + ": bad setting " + quoted(item);
        return result;
      }
    }
    std::vector<Note> notes;
    for (const std::string& item : splitCommas(line.substr(second + 1))) {
      Note note{0, 0, 0};
      if (!parseNote(item, settings, note)) {
        result.error = melodyWhere + ": bad note " + quoted(item);
        return result;
      }
      notes.push_back(note);
    }
    const std::string limit = checkLimits(cue, notes);
    if (!limit.empty()) {
      result.error = melodyWhere + ": " + limit;
      return result;
    }
    file.custom[static_cast<int>(cue)] = std::move(notes);
  }
  if (file.fit) {
    for (std::vector<Note>& melody : file.custom) shiftOctaves(melody, fitOctaves(melody));
  }
  result.ok = true;
  result.file = std::move(file);
  return result;
}
