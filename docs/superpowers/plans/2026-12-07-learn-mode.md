# Learn Mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** With the RF433R on the Grove port, the device boots into a learn mode that captures a remote's code with two presses and saves it as `New N.sub`; files can be renamed from the Wi-Fi page.

**Architecture:** A G33 interrupt fills a ring buffer of signed durations. Pure C++ in `src/learn/` (host-tested) splits them into segments, decodes rc-switch/Princeton/CAME/Nice FLO frames (RAW fallback) and runs the two-press session. `src/signal/sub_writer.*` writes the file. `src/learn_mode.*` glues receiver, session, screen, sounds and storage, and the mode machine in `rf-remote.ino` gains a Learn mode.

**Tech Stack:** arduino-cli, esp32 core 3.3.3, M5Unified/M5GFX (no new libraries), g++ host tests (`make test`).

**Spec:** `docs/superpowers/specs/2026-12-07-learn-mode-design.md`

## Global Constraints

- Everything in code is English (identifiers, comments, logs, UI and web text). No git commands: Matteo runs git.
- `src/learn/` and `src/signal/` stay pure C++17: no Arduino headers.
- Values (from the spec): receiver pin G33; detection 100 ms window, ≥ 50 edges; gap ≥ 4 000 µs; segment ≥ 8 durations before the gap; open segment cap 512; press end after 300 000 µs of fed time without a valid segment; same frame twice per press; RAW: ≥ 3 consecutive segments, counts ±2, ≥ 16 durations, ≤ 2 000 durations; RAW match ≥ 90 % positions, |d1−d2| ≤ max(150, 35 % of the longer); HEARD timeout 15 s; SAVED shown 1.5 s; learn idle 2 min.
- Decoding: rc-switch 1–12 tolerance 60 % of the pulse, sync's short part checked, best match (lowest Σ|measured − expected| / pulse, ties → lowest number); 8–64 bits. CAME = inverted 36:1 pattern with pulse 320 ±15 %, Nice FLO = 700 ±15 %, 8–32 bits; else RcSwitch with the protocol number.
- Cues: LearnOn 3000×80, 1500×80, 3000×80; Heard 2700×120; Captured 3500×60 ×3; Saved 2000×60, 3500×200; codes differ → existing Error.
- Files: frequency 433920000, preset `FuriHalSubGhzPresetOok650Async` (RcSwitch: its protocol number), keys as 8 hex bytes, RAW_Data lines of ≤ 512 values.

## Review Focus

1. Minutes of receiver noise must never produce a capture (Task 2 test `noise_yields_no_capture`).
2. The receiver stretches highs and shortens lows: decoding must survive a ±100 µs bias (Task 1 test `princeton_with_receiver_bias`).
3. Holding the remote button for seconds is one press, not many (Task 2 test `long_hold_is_one_press`).
4. `New 1.sub` already present in another letter case: pick the next free name (Task 4 test `next_new_name`).
5. TX unit attached (0 edges) must never boot into learn mode (Task 3 test `receiver_present_threshold`).

---

### Task 1: Frame decoder

**Files:**
- Create: `src/learn/decoder.h`, `src/learn/decoder.cpp`, `tests/test_decoder.cpp`
- Modify: `Makefile` (add `$(wildcard src/learn/*.cpp)` / `.h` to `TEST_SOURCES` / `TEST_HEADERS`)

**Interfaces:**
- Consumes: `sig::SubFile`, `sig::encode` (existing).
- Produces:
  ```cpp
  namespace learn {
  constexpr int32_t kGapUs = 4000;
  struct Code {
    sig::Protocol protocol;   // Princeton, RcSwitch, Came or NiceFlo
    int rcswitch_protocol;    // 1..12 (Princeton 1); 0 for Came/NiceFlo
    int bits;
    uint64_t key;
    int te_us;                // measured pulse
  };
  bool sameKey(const Code& a, const Code& b);  // all fields but te_us
  // `segment`: durations between two gaps, then the closing gap (last element).
  bool decodeSegment(const std::vector<int32_t>& segment, Code& out);
  }
  ```

- [ ] **Step 1: Write failing tests** in `tests/test_decoder.cpp`. Local helper `secondSegment(stream)`: splits `sig::encode(file)` after every duration ≤ −kGapUs and returns the second piece (clean frame + its gap).
  - `decodes_princeton_round_trip`: Princeton TE 350, 24 bits, key 0x5A5A5A → true; protocol Princeton, rcswitch_protocol 1, bits 24, key 0x5A5A5A, te in 340..360.
  - `decodes_came_and_nice_flo`: CAME 12 bits 0x5A3 → Came, bits 12, key 0x5A3; Nice FLO 24 bits 0xABCDEF → NiceFlo.
  - `decodes_rcswitch_protocols`: for p in {2,3,5,6,7,8,9,10,11}, 16 bits, key 0xA5A5, TE = the table pulse → RcSwitch, rcswitch_protocol == p, key 0xA5A5 (11 at 270 µs is outside the CAME window; 7 and 5 pin the best-match and sync rules).
  - `decodes_with_jitter`: Princeton and CAME frames with every duration scaled by a repeating {+8 %, −8 %, +3 %} → same key.
  - `princeton_with_receiver_bias`: every positive +100 µs, every negative except the gap −100 µs → key 0x5A5A5A, te in 330..370.
  - `rejects_noise`: 20 durations alternating +110/−110 then −9000 → false; 6 noise durations prepended to a valid Princeton segment → false.
  - `rejects_short_codes`: Princeton 4 bits → false.
  - `same_key_ignores_te`: equal except te → true; key differs → false.
- [ ] **Step 2: Run `make test`** — Expected: compile failure (`learn/decoder.h` missing).
- [ ] **Step 3: Implement `decoder.cpp`.** Keep a local rc-switch table identical to `encoders.cpp` (protocols 1–12). For each protocol in order: gap factor = inverted ? sync.high : sync.low; pulse = |gap| / gap factor; tolerance = 0.6 × pulse; non-inverted segment = pairs, then +sync.high, then gap; inverted = +sync.low head, then pairs, then gap; pairs compared by absolute value against zero/one; every matching protocol is scored and the lowest score wins (ties → lowest number); then apply the CAME / Nice FLO window to protocols 11/12 matches; te = Σ|durations| (gap excluded) / Σ unit factors.
- [ ] **Step 4: Run `make test`** — Expected: all pass (`58 passed, 0 failed`).

### Task 2: Listener (segments, presses, RAW fallback)

**Files:**
- Create: `src/learn/listener.h`, `src/learn/listener.cpp`, `tests/test_listener.cpp`

**Interfaces:**
- Consumes: `learn::Code`, `decodeSegment`, `sameKey`, `kGapUs` (Task 1).
- Produces:
  ```cpp
  namespace learn {
  constexpr int kReceiverMinEdges = 50;
  constexpr bool receiverPresent(int edges_in_100ms) { return edges_in_100ms >= kReceiverMinEdges; }
  struct Capture {
    enum class Kind { None, Key, Raw } kind = Kind::None;
    Code code{};                          // Key
    std::vector<int32_t> raw;             // Raw: segments with their gaps
    std::vector<int32_t> representative;  // a segment with the modal duration count, gap included
                                          // (from the RAW run for Raw, else from all valid segments)
    int segments = 0;                     // valid segments in the press (log)
  };
  class Listener {
   public:
    void feed(int32_t duration_us);  // signed; merges same-sign neighbours
    bool takePress(Capture& out);    // true once per finished press (kind may be None)
    void reset();                    // drop everything (buffer overflow)
  };
  bool sameCode(const Capture& a, const Capture& b);
  }
  ```

- [ ] **Step 1: Write failing tests** in `tests/test_listener.cpp`. Helpers: `noise(ms, seed)` = alternating-sign durations of 60–250 µs from an LCG, summing to `ms`; `feedAll`.
  - `princeton_press_yields_key`: noise(200) + encode(Princeton 0x5A5A5A) + noise(400) → takePress true, Key, key 0x5A5A5A, segments ≥ 8; a second takePress → false.
  - `noise_yields_no_capture`: noise(10000) → takePress false.
  - `long_hold_is_one_press`: noise(200) + 12 × encode(file) + noise(400) → exactly one takePress true.
  - `two_presses_are_separate`: press, noise(500), press → two Key captures.
  - `split_pulse_is_merged`: one high of every frame fed as two halves → still the key.
  - `unknown_signal_yields_raw`: frame = +1500 head, 15 pairs (−400 or −1200 in a fixed irregular order, +800), gap −15000 (no rc-switch protocol matches: every sync check fails); noise(200) + 5 frames + noise(400) → Raw; representative.size() == 32; raw.size() is a multiple of 32 and ≥ 96; raw.back() ≤ −kGapUs.
  - `raw_capped_at_2000`: 100 such frames → raw.size() ≤ 2000, ends with a gap.
  - `same_code_rules`: Key/Key same key, other te → true; other key → false; Key/Raw → false; Raw/Raw identical → true; with ±10 % jitter → true; 20 % of positions swapped 400↔1200 → false; different counts → false.
- [ ] **Step 2: Run `make test`** — Expected: compile failure (`learn/listener.h` missing).
- [ ] **Step 3: Implement `listener.cpp`** with the spec's segmenting rules and constants (Global Constraints). Key result: the most frequent `sameKey` group with ≥ 2 frames, te averaged; else RAW per spec (longest run of consecutive segments meeting the rule, cut at a segment boundary ≤ 2000); else None.
- [ ] **Step 4: Run `make test`** — Expected: all pass (`66 passed, 0 failed`).

### Task 3: Learn session and cues

**Files:**
- Create: `src/learn/session.h`, `src/learn/session.cpp`, `tests/test_session.cpp`
- Modify: `src/audio/cues.h`, `src/audio/cues.cpp`, `tests/test_cues.cpp`

**Interfaces:**
- Consumes: `Capture`, `sameCode`, `receiverPresent` (Task 2).
- Produces:
  ```cpp
  namespace learn {
  constexpr uint32_t kHeardTimeoutMs = 15000;
  constexpr uint32_t kSavedShowMs = 1500;
  enum class State { Listening, Heard, Captured, Rolling, Saved };
  enum class Event { None, Heard, Captured, Rolling, SaveRequested, Discarded, BackToListening };
  class Session {
   public:
    State state() const;
    const Capture& captured() const;              // valid in Captured / Saved
    Event onPress(const Capture& press, uint32_t now_ms);
    Event onButtonA(uint32_t now_ms);             // Captured → SaveRequested (state unchanged); Rolling → BackToListening
    Event onButtonB(uint32_t now_ms);             // Captured → Discarded; Heard/Rolling → BackToListening
    void markSaved(uint32_t now_ms);              // Captured → Saved
    Event tick(uint32_t now_ms);                  // Heard timeout, end of Saved → BackToListening
  };
  }
  // cues.h: Cue gains LearnOn, Heard, Captured, Saved.
  ```

- [ ] **Step 1: Write failing tests** in `tests/test_session.cpp` (helpers `key(k)`, `none()`):
  - `first_press_is_heard`; `same_second_press_captures` (captured().code.key == k); `different_second_press_is_rolling`.
  - `heard_times_out_after_15s`: press at 1000; tick(15999) → None, Heard; tick(16000) → BackToListening, Listening.
  - `none_press_ignored` (Listening and Heard unchanged); `presses_ignored_while_captured`.
  - `captured_save_flow`: A → SaveRequested, still Captured; markSaved(5000) → Saved; tick(6499) → None; tick(6500) → BackToListening.
  - `captured_b_discards`; `rolling_dismissed_by_a_or_b`; `b_cancels_heard`.
  - `receiver_present_threshold`: 0 and 49 → false; 50 and 900 → true.
  - In `tests/test_cues.cpp`, `learn_cues_match_spec` with the four note lists from Global Constraints.
- [ ] **Step 2: Run `make test`** — Expected: compile failure (`learn/session.h` missing, `Cue::LearnOn` unknown).
- [ ] **Step 3: Implement `session.cpp` and the four cues.**
- [ ] **Step 4: Run `make test`** — Expected: all pass (`78 passed, 0 failed`).

### Task 4: File writer and names

**Files:**
- Create: `src/signal/sub_writer.h`, `src/signal/sub_writer.cpp`, `src/learn/save.h`, `src/learn/save.cpp`, `tests/test_sub_writer.cpp`, `tests/test_learn_save.cpp`

**Interfaces:**
- Consumes: `sig::SubFile`, `parseSubFile`, `encode`; `learn::Capture` (Task 2).
- Produces:
  ```cpp
  namespace sig {
  // Flipper text for Key protocols and RAW, derived from protocol/rcswitch_protocol/
  // te_us/keys/raw/frequency_hz; "" for BinRaw.
  std::string writeSubFile(const SubFile& f);
  }
  namespace learn {
  sig::SubFile toSubFile(const Capture& c);                         // frequency 433920000
  std::string nextNewName(const std::vector<std::string>& existing); // "New N.sub", case-insensitive
  std::string renameTarget(const std::string& typed);               // trimmed, ".sub" added if missing
  }
  ```

- [ ] **Step 1: Write failing tests.**
  - `writes_princeton_key_file`: text contains `Frequency: 433920000`, `Preset: FuriHalSubGhzPresetOok650Async`, `Protocol: Princeton`, `Bit: 24`, `Key: 00 00 00 00 00 5A 5A 5A`, `TE: 350`.
  - `written_files_round_trip`: Princeton, RcSwitch 11 (text has `Preset: 11`), CAME (no `TE:` line), Nice FLO, RAW of 1200 durations → `parseSubFile` ok and `encode(parsed) == encode(original)`.
  - `raw_lines_hold_at_most_512_values`: 1200 durations → 3 `RAW_Data:` lines.
  - `to_sub_file_from_capture`: Key CAME capture → Came, keys {key, bits}; Raw capture → Raw, raw == capture.raw; frequency 433920000.
  - `next_new_name`: {} → `New 1.sub`; {`New 1.sub`, `new 2.SUB`} → `New 3.sub`; {`New 2.sub`} → `New 1.sub`.
  - `rename_target`: `Garage` → `Garage.sub`; `  Garage.SUB ` → `Garage.SUB`; `` → ``.
- [ ] **Step 2: Run `make test`** — Expected: compile failure (headers missing).
- [ ] **Step 3: Implement `sub_writer.cpp` and `save.cpp`.**
- [ ] **Step 4: Run `make test`** — Expected: all pass (`84 passed, 0 failed`).

### Task 5: Learn mode on the device

**Files:**
- Create: `src/receiver.h`, `src/receiver.cpp`, `src/learn_mode.h`, `src/learn_mode.cpp`
- Modify: `src/config.h`, `src/codes.h`, `src/codes.cpp`, `src/ui.h`, `src/ui.cpp`, `rf-remote.ino`, `README.md`

**Interfaces:**
- Consumes: Tasks 2–4; `soundPlay`, `uiDrawMessage`, `codesList`, `batteryPercent`, `batteryLow`.
- Produces:
  ```cpp
  // config.h
  constexpr int PIN_RF_RX = 33;              // RF433R data (Grove white)
  constexpr uint32_t LEARN_IDLE_MS = 120000;
  constexpr uint32_t RECEIVER_PROBE_MS = 100;
  // receiver.h
  int receiverCountEdges(uint32_t window_ms);       // G33 INPUT_PULLDOWN, polled
  void receiverStart();                             // CHANGE interrupt into a 4096-entry ring buffer
  void receiverStop();
  size_t receiverDrain(int32_t* out, size_t max);   // signed µs, positive = HIGH ended
  bool receiverTakeOverflow();                      // true once after the buffer overflowed
  // codes.h
  bool codesWrite(const String& name, const std::string& text);
  // ui.h
  struct LearnScreen { const char* title; uint16_t color; String body; String hint; };
  void uiDrawLearn(const LearnScreen& screen, uint32_t ms_left, uint32_t hold_b_ms, int battery_pct, bool battery_low);
  // learn_mode.h
  void learnEnter();                                       // receiverStart, session to Listening
  void learnLeave();                                       // receiverStop
  bool learnStep(bool a_pressed, bool b_short, uint32_t now_ms);  // true on a learn event (activity)
  void learnDraw(uint32_t ms_left, uint32_t hold_b_ms);
  ```

- [ ] **Step 1: `receiver.cpp`.** ISR in IRAM (`IRAM_ATTR`), time from `esp_timer_get_time()`, buffer and indices in DRAM; the ISR only stores the duration that just ended with the sign of the level that ended.
- [ ] **Step 2: `learn_mode.cpp`.** Drain into `Listener` (reset on overflow); on `takePress` print the spec's serial log line plus `[seg]` with the representative (or the decoded frame's te) and feed the session; play Heard / Captured / Error / Saved on the matching events. On SaveRequested: name = `nextNewName(codesList())` (names converted to `std::string`), text = `writeSubFile(toSubFile(...))`, check it parses, `receiverStop()` around `codesWrite` (flash writes stall non-IRAM code), then `markSaved` + Saved cue + `Saved <name>` log, or Error cue + 1.5 s `uiDrawMessage("ERROR", "Cannot save", TFT_RED)` staying in Captured. Screens per spec (titles LISTENING / PRESS AGAIN / CAPTURED / CODES DIFFER / SAVED), footer `[hold B] Wi-Fi` and countdown on LEARN_IDLE_MS.
- [ ] **Step 3: `rf-remote.ino`.** `Mode::Learn` and `homeMode`; in `setup()` after `M5.begin()`/`radioBegin()`: `M5.update()`, learn when `learn::receiverPresent(receiverCountEdges(RECEIVER_PROBE_MS))` or `M5.BtnA.isPressed()`; learn boot logs `RF Remote started in learn mode (<edges> edges)` and plays LearnOn instead of PowerOn. Loop in Learn: B Long → `learnLeave()` + `enterAp()`; else `learnStep(M5.BtnA.wasPressed(), down == Short, now)`; activity = button events or `learnStep` true; idle ≥ LEARN_IDLE_MS → PowerOff cue, `powerOffNow()`. `exitAp()` returns to `homeMode` (`learnEnter()` for Learn).
- [ ] **Step 4: README.** Hardware row for RF433R (G33), a "Learning codes" section (swap units, power on, press twice, A save / B discard, names `New N`, rename on the page, rolling codes refused, protocol 4 not learnable), learn sounds in the sounds table, new files in the layout (also the missing `src/sound.*`, `src/audio/`).
- [ ] **Step 5: Run `make test` and `make compile`** — Expected: `84 passed, 0 failed`; compile OK.
- [ ] **Step 6: `make upload`, serial capture 6 s with the RF433R attached** — Expected: `RF Remote started in learn mode (` with edges ≥ 50.
- [ ] **Step 7: Matteo presses one gate remote twice near the receiver while the serial capture runs (60 s)** — Expected: two `[learn] press:` lines with the same code, then A → `Saved New 1.sub`. If the code is not recognised, the `[seg]` line becomes a test fixture in `tests/test_listener.cpp` and the decoder is fixed RED→GREEN.

### Task 6: Rename from the Wi-Fi page

**Files:**
- Modify: `src/codes.h`, `src/codes.cpp`, `src/portal.cpp`, `src/web_page.h`, `README.md`

**Interfaces:**
- Consumes: `learn::renameTarget` (Task 4), `sig::checkFileName`, `requireExistingCode` (portal.cpp).
- Produces: `bool codesRename(const String& from, const String& to);` and `POST /api/rename?name=<file>&to=<typed>` → `{"ok":true}` or `{"ok":false,"error":...}` with `Name already used` when the target exists (case-insensitive) or the `checkFileName` reason.

- [ ] **Step 1: Implement** `codesRename` (LittleFS.rename), `handleRename` (touch, `requireExistingCode`, target = `renameTarget(to)`, checks, rename, `Serial` log), route, and a **Rename** button per file calling `prompt('New name', <name without .sub>)` then POST and reload; README step "Use **Rename** …".
- [ ] **Step 2: Run `make test` and `make compile`** — Expected: `84 passed, 0 failed`; compile OK.
- [ ] **Step 3: `make upload`**, then Matteo renames `New 1` from the phone — Expected: the device list shows the new name after leaving Wi-Fi setup.

### Task 7: Device acceptance (Matteo)

- [ ] With the RF433R: learn mode starts by itself with the LearnOn sound; learn every gate remote; a rolling remote (if any) gives CODES DIFFER; noise alone for 2 minutes captures nothing and the device powers off.
- [ ] Power off, swap to the RF433T, power on: normal gate list with PowerOn sound; each learned code opens its gate.
- [ ] Holding A at power-on with the RF433T enters learn mode (manual fallback).
