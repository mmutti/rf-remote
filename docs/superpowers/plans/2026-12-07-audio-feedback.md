# Audio Feedback Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Buzzer cues for power-on, up, down, first gate, sent, error and power-off so the remote can be used without looking at the screen.

**Architecture:** A pure C++ cue table and navigation rule in `src/audio/` (host-tested), played by a thin `src/sound.*` wrapper over `M5.Speaker.tone()`, called from the existing send/navigation/power-off paths in `rf-remote.ino`.

**Tech Stack:** M5Unified 0.2.11 `Speaker_Class` (buzzer on G2), arduino-cli, g++ host tests.

**Spec:** `docs/superpowers/specs/2026-12-07-audio-feedback-design.md`

## Global Constraints

- All code, comments and logs in English. No new libraries. No git commands (Matteo runs git).
- Never play a cue while `radioTransmit()` runs.
- Volume 255. Note gap 30 ms. Cue table exactly as in the spec.

## Review Focus

1. Wrap-around down from the last gate lands on index 0 → FirstGate, not Down. (Task 1 test `wrap_down_is_first_gate`.)
2. A list with one gate: every move lands on index 0 → FirstGate. (Task 1 test `single_gate_always_first`.)
3. Empty list: up/down must stay silent. (Task 2 Step 2 wiring: cue only when `menu.count() > 0`.)
4. Hold-to-repeat send: exactly one Sent cue after the last burst. (Task 2 Step 2.)
5. Power-off on USB (deep sleep): the PowerOff cue must finish before sleep. (`soundPlay` blocks until done.)

---

### Task 1: Cue table and navigation rule

**Files:**
- Create: `src/audio/cues.h`, `src/audio/cues.cpp`, `tests/test_cues.cpp`
- Modify: `Makefile` (add `$(wildcard src/audio/*.cpp)` / `.h` to the test sources)

**Interfaces:**
- Produces:
  ```cpp
  enum class Cue { PowerOn, Up, Down, FirstGate, Sent, Error, PowerOff };
  struct Note { uint16_t freq_hz; uint16_t ms; };
  constexpr uint16_t kNoteGapMs = 30;
  const std::vector<Note>& cueNotes(Cue cue);
  Cue navigationCue(bool moved_up, int new_index);  // FirstGate when new_index == 0
  ```

- [ ] **Step 1: Write failing tests in `tests/test_cues.cpp`:**
  - `navigation_up_and_down`: `navigationCue(true, 3) == Cue::Up`, `navigationCue(false, 4) == Cue::Down`.
  - `up_to_first_is_first_gate`: `navigationCue(true, 0) == Cue::FirstGate`.
  - `wrap_down_is_first_gate`: `navigationCue(false, 0) == Cue::FirstGate`.
  - `single_gate_always_first`: both directions with index 0 → FirstGate.
  - `cue_table_matches_spec`: PowerOn `{1500,80},{3000,80}`; Up `{3500,40}`; Down `{2000,40}`; FirstGate `{2700,40},{2700,40}`; Sent `{2000,60},{2700,60},{3500,100}`; Error `{1200,200},{800,300}`; PowerOff `{3000,80},{1500,120}`.
- [ ] **Step 2: Run `make test`** — Expected: compile failure (`audio/cues.h` missing).
- [ ] **Step 3: Implement `cues.cpp`** (static tables, `navigationCue`).
- [ ] **Step 4: Run `make test`** — Expected: `46 passed, 0 failed`.

### Task 2: Sound playback and wiring

**Files:**
- Create: `src/sound.h`, `src/sound.cpp`
- Modify: `rf-remote.ino`, `README.md` (usage: sounds table)

**Interfaces:**
- Consumes: `Cue`, `cueNotes`, `navigationCue`, `kNoteGapMs` (Task 1).
- Produces: `void soundBegin();` (volume 255) and `void soundPlay(Cue cue);` (plays every note with `M5.Speaker.tone(freq, ms)`, waits while `M5.Speaker.isPlaying()`, then `kNoteGapMs`; returns when done).

- [ ] **Step 1: Implement `sound.cpp`.**
- [ ] **Step 2: Wire into `rf-remote.ino`:** `cfg.internal_spk = true`; `soundBegin()` after `M5.begin()`; PowerOn at the end of `setup()`; on Short up/down with `menu.count() > 0` → `soundPlay(navigationCue(up, menu.selected()))` after the move; in `sendSelected()` → Error on load failure (before the 2 s message wait), Sent once after the repeat loop; in the web send handler → Sent on success, Error on failure; REMOTE idle timeout → `soundPlay(Cue::PowerOff)` then `powerOffNow()`.
- [ ] **Step 3: Run `make test` and `make compile`** — Expected: `46 passed, 0 failed`; compile OK.
- [ ] **Step 4: `make upload` and serial capture 13 s** — Expected: `RF Remote started, N codes` then `Power off`.
- [ ] **Step 5: Device check (Matteo):** hears power-on, up, down, first-gate double beep (wrap from gate 8), sent after A, power-off after 10 s; audibility in the car.
