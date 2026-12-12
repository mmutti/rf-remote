# Custom Sounds File Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Any buzzer cue can be replaced by an RTTTL melody from `/sounds.txt`, managed from the Wi-Fi page, and a new button press interrupts a playing melody.

**Architecture:** Pure, host-tested parts in `src/audio/` (cue names, RTTTL parser, octave fit) and `src/input/` (new-press detector). `src/sound.*` loads the file from LittleFS and plays notes with an interruptible wait. The portal gets a Sounds section and five routes. Two example files live in `sounds/`.

**Tech Stack:** C++17, ESP32 Arduino core 3.3.3, M5Unified 0.2.11, LittleFS, WebServer, arduino-cli, g++ host tests (`tests/test.h`).

**Spec:** `docs/superpowers/specs/2026-12-12-custom-sounds-design.md`

## Global Constraints

- All code, comments, logs and UI text in English. No new libraries.
- No git commands: Matteo runs git. One commit at the end (Task 7).
- No melody from any existing game anywhere in the repo.
- Never play a cue while `radioTransmit()` runs (unchanged).
- Built-in cue table and its tests stay exactly as they are.
- Limits: file ≤ 8 KB; per cue ≤ 256 notes and ≤ 10 s; note value ≥ 10 ms; `d` ∈ {1,2,4,8,16,32}; `o` 1–8; `b` 25–900.
- Pitch: equal temperament, A4 = 440 Hz, rounded to the nearest Hz. Value = round(240000 / (b × d)), ×1.5 when dotted. Gap = min(15, value / 4) (integer), sound = value − gap; rests silent for the whole value with gap 0.
- Loud band: 1500–3500 Hz inclusive.
- Buttons, active low: A = GPIO37, B = GPIO39, PWR = GPIO35 (M5Unified reads `~GPIO.in1.data` for the Plus2).

## Review Focus

1. A hand-edited line with spaces (`d = 8, o = 6`) or a trailing comma (`a,b,`) must parse. Task 2 tests `spaces_anywhere`, `trailing_comma_ok`.
2. A file saved by Windows Notepad (BOM + CRLF) must parse. Task 2 test `comments_blank_crlf_bom`.
3. The button still held when a cue starts (A after the 30 s send cap, B after a long press, PWR at boot) must not cut the cue. Task 3 test `held_at_start_is_ignored`.
4. An invalid upload must keep the previous `/sounds.txt` and the sounds in use. Task 5 Step 3 (temp file, rename only when valid) and device check in Task 7.
5. PowerOff interrupted in learn mode must leave learn mode working. Task 4 Step 4 plays the cue before `learnLeave()`; device check in Task 7.

---

### Task 1: Octave fit (Matteo writes `fitOctaves`)

**Files:**
- Create: `src/audio/octave_fit.h`, `src/audio/octave_fit.cpp`, `tests/test_octave_fit.cpp`
- Modify: `src/audio/cues.h` (move `kNoteGapMs` above `Note`, add `gap_ms`)

**Interfaces:**
- Produces:
  ```cpp
  // cues.h
  constexpr uint16_t kNoteGapMs = 30;
  struct Note { uint16_t freq_hz; uint16_t ms; uint16_t gap_ms = kNoteGapMs; };  // freq_hz 0 = rest
  // octave_fit.h
  constexpr uint16_t kLoudMinHz = 1500;
  constexpr uint16_t kLoudMaxHz = 3500;
  int fitOctaves(const std::vector<Note>& notes);      // k: the melody plays at freq × 2^k
  void shiftOctaves(std::vector<Note>& notes, int k);  // rests untouched
  ```

- [ ] **Step 1: Write failing tests in `tests/test_octave_fit.cpp`:**
  - `fit_keeps_melody_in_band`: `{{2000,100},{3000,100}}` → 0.
  - `fit_raises_low_melody`: `{{440,100},{554,100},{659,100}}` → 2.
  - `fit_lowers_high_melody`: `{{7040,100}}` → -1.
  - `fit_ignores_rests`: `{{0,500},{440,100}}` → 2.
  - `fit_all_rests_is_zero`: `{{0,100}}` → 0.
  - `fit_weights_by_time` (pins the proposed rule): `{{1000,100},{1600,900}}` → 1.
  - `shift_doubles_and_halves`: shifting `{{440,100},{0,50}}` by 2 gives freqs `{1760,0}`, ms unchanged; `{{3520,100}}` by -1 gives 1760.
- [ ] **Step 2: Run `make test`.** Expected: compile failure, `audio/octave_fit.h` missing.
- [ ] **Step 3: Claude writes the header, `shiftOctaves`, and a `fitOctaves` stub returning 0 with a TODO.** Run `make test`: only the `fit_*` tests other than `fit_keeps_melody_in_band` and `fit_all_rests_is_zero` fail.
- [ ] **Step 4: Matteo writes the body of `fitOctaves`** (learning contribution, 5–10 lines). Proposed rule: try k in −4..+4, keep the k with the most sounding time (sum of `ms` of notes with `freq_hz != 0`) inside `kLoudMinHz..kLoudMaxHz` after shifting; ties go to the smallest `|k|`. If he changes the rule, he updates `fit_weights_by_time`.
- [ ] **Step 5: Run `make test`.** Expected: `118 passed, 0 failed`.

### Task 2: Cue names and RTTTL sounds-file parser

**Files:**
- Create: `src/audio/sounds_file.h`, `src/audio/sounds_file.cpp`, `tests/test_sounds_file.cpp`
- Modify: `src/audio/cues.h`, `src/audio/cues.cpp`, `src/config.h`

**Interfaces:**
- Consumes: `Note`, `cueNotes`, `fitOctaves`, `shiftOctaves` (Task 1).
- Produces:
  ```cpp
  // cues.h
  constexpr int kCueCount = 13;                          // Cue values are 0..12 in declaration order
  const char* cueName(Cue cue);                          // "PowerOn", "Up", ..., "Saved"
  bool cueFromName(const std::string& name, Cue& cue);   // case-insensitive
  uint32_t notesDurationMs(const std::vector<Note>& notes);  // sum of ms + gap_ms
  // config.h
  constexpr const char* SOUNDS_PATH = "/sounds.txt";
  constexpr size_t MAX_SOUNDS_BYTES = 8 * 1024;
  constexpr uint32_t MAX_CUE_MS = 10000;
  constexpr size_t MAX_CUE_NOTES = 256;
  constexpr uint32_t MIN_NOTE_MS = 10;
  constexpr int PIN_BTN_A = 37, PIN_BTN_B = 39, PIN_BTN_PWR = 35;  // active low
  // sounds_file.h
  struct SoundsFile {
    bool fit = false;
    std::array<std::vector<Note>, kCueCount> custom;  // empty: built-in
    const std::vector<Note>& notes(Cue cue) const;    // custom, else cueNotes(cue)
    bool isCustom(Cue cue) const;
    int customCount() const;
  };
  struct SoundsParse { bool ok = false; std::string error; SoundsFile file; };
  SoundsParse parseSoundsFile(const std::string& text);
  ```

- [ ] **Step 1: Write failing tests in `tests/test_sounds_file.cpp`** (notes written `{freq, ms, gap}`):
  - `cue_names_round_trip`: for every cue, `cueFromName(cueName(c))` gives `c`; `cueFromName("firstgate")` → FirstGate; `cueFromName("Nope")` false.
  - `parses_basic_line`: `"Up:d=8,o=6,b=120:a"` → Up `{{1760,235,15}}`, `customCount() == 1`.
  - `defaults_d4_o6_b63`: `"Sent::c"` → `{{1047,937,15}}`.
  - `duration_sharp_octave_dot`: `"Sent:d=4,o=5,b=100:16c#7."` and `"Sent:d=4,o=5,b=100:16c#.7"` → `{{2217,210,15}}`.
  - `h_is_b_and_p_is_rest`: `"Sent:d=4,o=6,b=120:h,p"` → `{{1976,485,15},{0,500,0}}`.
  - `short_note_gap_is_quarter`: `"Up:d=32,o=7,b=400:a"` → `{{3520,15,4}}`.
  - `case_insensitive`: `"powerON:D=8,O=6,B=120:A"` → PowerOn `{{1760,235,15}}`.
  - `comments_blank_crlf_bom`: `"\xEF\xBB\xBF# hi\r\n\r\nUp:d=8,o=6,b=120:a\r\n"` → ok, Up as in `parses_basic_line`.
  - `spaces_anywhere`: `" Up : d = 8, o = 6, b = 120 : a , a "` → 2 notes.
  - `trailing_comma_ok`: `"Up:d=8,o=6,b=120:a,a,"` → 2 notes.
  - `fit_on_shifts_melody`: `"fit=on\nUp:d=8,o=4,b=120:a"` → `fit == true`, Up freq 1760. `fit_off_by_default`: same without the first line → 440, `fit == false`; `"FIT=off\n..."` also accepted.
  - `missing_cues_use_builtin`: after `"Up::a"`, `notes(Cue::Down)` is `cueNotes(Cue::Down)` and `isCustom(Cue::Down)` is false.
  - `notes_duration`: `notesDurationMs({{1000,100,15},{0,50,0}}) == 165`.
  - Errors (`ok == false`, exact `error`, `customCount() == 0`):
    - `"Sendt:d=4:c"` → `line 1: unknown cue "Sendt"`
    - `"Up::a\nup::b"` → `line 2: duplicate cue "up"`
    - `"\nSent::c,x"` → `line 2 (Sent): bad note "x"`
    - `"Up:d=3,o=6,b=120:a"` → `line 1 (Up): bad setting "d=3"`; likewise `o=9`, `b=901`
    - `"Up=a"` → `line 1: expected Name:settings:notes`
    - `"Up:d=4:"` → `line 1 (Up): no notes`
    - `"Sent:d=1,o=6,b=25:c,c"` → `line 1 (Sent): 19.2 s, longer than 10 s`
    - 257 notes at `d=32,b=600` → `line 1 (Sent): 257 notes, more than 256`
    - `"Up:d=32,o=6,b=900:a"` → `line 1 (Up): note shorter than 10 ms`
    - `"fit=maybe"` → `line 1: bad setting "fit=maybe"`; `"fit=on\nfit=on"` → `line 2: fit given twice`
    - 8193 bytes of `#` → `file larger than 8 KB`
- [ ] **Step 2: Run `make test`.** Expected: compile failure, `audio/sounds_file.h` missing.
- [ ] **Step 3: Add the `cues.h` functions and `config.h` constants; implement `parseSoundsFile`.** Line by line: strip BOM, `\r`, all spaces and tabs; a line without `:` starting with `fit=` is the fit setting; melody lines split on the first two `:`. Fit is applied after the whole file parses (the `fit=` line may come last). A melody's limits are checked after fitting.
- [ ] **Step 4: Run `make test`.** Expected: all pass, 0 failed.

### Task 3: New-press detector

**Files:**
- Create: `src/input/new_press.h`, `src/input/new_press.cpp`, `tests/test_new_press.cpp`

**Interfaces:**
- Produces:
  ```cpp
  constexpr uint8_t kBtnA = 1, kBtnB = 2, kBtnPwr = 4;
  constexpr uint32_t kNewPressMs = 10;
  class NewPressDetector {
   public:
    void begin(uint8_t pressed, uint32_t now_ms);   // buttons down now count only after a release
    bool update(uint8_t pressed, uint32_t now_ms);  // true once a new press has lasted kNewPressMs
  };
  ```

- [ ] **Step 1: Write failing tests in `tests/test_new_press.cpp`:**
  - `held_at_start_is_ignored`: `begin(kBtnA, 0)`; `update(kBtnA, 500)` false.
  - `held_at_start_counts_after_release`: `begin(kBtnA, 0)`; `update(0, 10)`; `update(kBtnA, 20)` false; `update(kBtnA, 30)` true.
  - `new_press_needs_10ms`: `begin(0, 0)`; `update(kBtnB, 0)` false; `update(kBtnB, 9)` false; `update(kBtnB, 10)` true.
  - `bounce_is_ignored`: `begin(0, 0)`; `update(kBtnB, 0)`; `update(0, 5)`; `update(kBtnB, 8)`; `update(kBtnB, 17)` false; `update(kBtnB, 18)` true.
  - `other_button_interrupts`: `begin(kBtnA, 0)`; `update(kBtnA | kBtnPwr, 0)`; `update(kBtnA | kBtnPwr, 10)` true.
- [ ] **Step 2: Run `make test`.** Expected: compile failure, `input/new_press.h` missing.
- [ ] **Step 3: Implement**: per button, armed when seen released; the press start time is reset whenever it reads released.
- [ ] **Step 4: Run `make test`.** Expected: all pass.

### Task 4: Interruptible player, loading, PowerOff cancel

**Files:**
- Modify: `src/sound.h`, `src/sound.cpp`, `rf-remote.ino`

**Interfaces:**
- Consumes: `SoundsFile`, `parseSoundsFile` (Task 2); `NewPressDetector`, `kBtn*` (Task 3).
- Produces:
  ```cpp
  void soundsLoad();                 // reads SOUNDS_PATH; built-in beeps when missing or invalid
  bool soundsFilePresent();          // SOUNDS_PATH exists
  const SoundsFile& soundsActive();  // what soundPlay uses
  bool soundPlay(Cue cue);           // true: played to the end; false: a new press stopped it
  ```

- [ ] **Step 1: `soundsLoad()`**: read the file with `LittleFS`, parse; on failure use an empty `SoundsFile` and print `Sounds: <error>, using built-in beeps`; on success print `Sounds: N custom cues`.
- [ ] **Step 2: `soundPlay()`**: for each note of `soundsActive().notes(cue)`: sound (`ledcAttach` as today) or silence for `ms`, then silence for `gap_ms`. Both waits go through one helper that polls `digitalRead` of the three pins every 5 ms into a `NewPressDetector`, begun with the buttons down at the start of the cue. On a new press: `silence()`, return false.
- [ ] **Step 3: `setup()`**: call `soundsLoad()` right after `codesBegin()`.
- [ ] **Step 4: PowerOff**, remote mode: `if (soundPlay(Cue::PowerOff)) powerOffNow(); else lastActivityMs = millis();`. Learn mode: play first, then on completion `learnLeave(); powerOffNow();`, otherwise reset `lastActivityMs`.
- [ ] **Step 5: Run `make test && make compile`.** Expected: tests pass; compile ends with the sketch size line and no errors.

### Task 5: Sounds section in the Wi-Fi page

**Files:**
- Modify: `src/portal.cpp`, `src/web_page.h`

**Interfaces:**
- Consumes: `soundsLoad`, `soundsFilePresent`, `soundsActive`, `soundPlay` (Task 4); `parseSoundsFile`, `cueName`, `cueFromName`, `notesDurationMs`, `kCueCount` (Task 2).
- Produces the routes in the spec's API table, with `ms` = `notesDurationMs(notes(cue))`.

- [ ] **Step 1: `GET /api/sounds`**: `{"file":bool,"fit":bool,"cues":[{"name","custom","ms"}×13]}` in Cue order.
- [ ] **Step 2: `GET /api/sounds/file`**: `text/plain` with `Content-Disposition: attachment; filename="sounds.txt"`; 404 `{ok:false,error:"No sounds file"}` when missing.
- [ ] **Step 3: `POST /api/sounds/upload`**: same pattern as the gate upload, own state: write `/.sounds.tmp`, `File too large` past `MAX_SOUNDS_BYTES`, parse at end; on error delete the temp file and reply with the parser error; on success replace `SOUNDS_PATH`, `soundsLoad()`.
- [ ] **Step 4: `POST /api/sounds/delete`** (removes the file, `soundsLoad()`) and **`POST /api/sounds/play?cue=Name`** (`Unknown cue` on a bad name; replies after `soundPlay` returns).
- [ ] **Step 5: Page**: a `Sounds` h2 after the upload block; status line (`Custom file: N of 13 cues, octave fit on|off` or `Built-in beeps`); one row per cue in the `.file` style: name, `file`/`built-in` · duration, Play button (disabled while a play is running); file picker + Upload, Download link, Remove (`confirm`) shown only when a file exists; results in a log line like the gate upload.
- [ ] **Step 6: Run `make compile`.** Expected: no errors.

### Task 6: Example files, their test, README

**Files:**
- Create: `sounds/default.txt`, `sounds/8bit.txt`, `tests/test_sounds_examples.cpp`
- Modify: `README.md`

**Interfaces:**
- Consumes: `parseSoundsFile`, `cueNotes`, `kCueCount`, `notesDurationMs`.

- [ ] **Step 1: Write failing tests in `tests/test_sounds_examples.cpp`** (read `sounds/<name>` like `readFixture`):
  - `default_example_parses`: ok, 13 custom cues, `fit == false`.
  - `default_example_matches_builtin`: for every cue, same note count as `cueNotes`, each freq within 3% of the built-in one.
  - `eightbit_example_parses`: ok, 13 custom cues.
  - `eightbit_example_is_loud`: every non-rest note within 1500–3500 Hz.
  - `eightbit_example_navigation_short`: Up and Down one note with `ms + gap_ms ≤ 100`; FirstGate exactly 2 notes, same pitch.
  - `eightbit_example_error_descends`: Error's sounding notes strictly descending.
  - `eightbit_example_fanfares_short`: PowerOn, Sent, Saved `notesDurationMs ≤ 1500`.
- [ ] **Step 2: Run `make test`.** Expected: the new tests fail (files missing).
- [ ] **Step 3: Write `sounds/default.txt`**: header comment (format, cue names, `fit=on`, link to README section); one line per cue in Cue order. Nearest notes: 800→g5, 1200→d6, 1500→f#6, 2000→b6, 2500→d#7, 2700→e7, 3000→f#7, 3500→a7. Each line picks its own `b`/`d` so each note value is close to built-in `ms + 30`.
- [ ] **Step 4: Write `sounds/8bit.txt`**: original jingles by Claude, major pentatonic, square-wave arpeggios, within the test bounds; header comment says they are original.
- [ ] **Step 5: README `Custom sounds` section**: format cheat sheet, cue names table, `fit=on`, upload/play/download from the Wi-Fi page, links to both examples, a note that transcriptions of copyrighted music stay on the device and out of the repo.
- [ ] **Step 6: Run `make test`.** Expected: all pass.

### Task 7: Verification and commit

- [ ] **Step 1: Run `make test && make compile`.** Expected: `N passed, 0 failed`, compile OK.
- [ ] **Step 2: Matteo flashes (`make upload`) and checks on the device:**
  - no file: beeps as before;
  - upload `default.txt`: same sounds; upload `8bit.txt`: new jingles; Play button for each cue;
  - pressing Down during PowerOn cuts it and moves; holding A to send does not cut Sent by itself;
  - an invalid file shows `line N: …` and the previous sounds stay;
  - idle until PowerOff, press a button during it: stays on (remote and learn mode, learn still hears codes);
  - Download returns the uploaded file; Remove brings back the beeps.
- [ ] **Step 3: Claude writes the commit commands for Matteo:**
  ```bash
  git add rf-remote.ino src tests sounds README.md docs/superpowers
  git commit -m "feat: custom RTTTL sounds file with interruptible playback" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
  ```
