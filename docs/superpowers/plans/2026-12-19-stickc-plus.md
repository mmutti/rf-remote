# M5StickC Plus Support and Code Backup/Restore Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The firmware builds and runs on the original M5StickC Plus as well as the Plus2, and two make targets copy the gate codes and sounds file from one remote to another through a folder on the PC.

**Architecture:** `src/board.h` picks the per-board facts from the arduino-cli board macro; the Makefile picks the FQBN, port and build folder from `BOARD`. On the Plus, the AXP192 power key is read only by `src/power_key.*`, which turns each short-press event into a synthetic press (pure, host-tested `ClickPulse`) fed to `M5.BtnPWR` and to the sound's press-to-stop. `tools/data-partition.sh` reads, unpacks, packs and writes the LittleFS data partition with the core's own `esptool` and `mklittlefs`.

**Tech Stack:** C++17, ESP32 Arduino core 3.3.3, M5Unified 0.2.11, LittleFS, arduino-cli, esptool 5.1.0, mklittlefs 4.0.2, bash, g++ host tests (`tests/test.h`).

**Spec:** `docs/superpowers/specs/2026-12-19-stickc-plus-design.md`

## Global Constraints

- All code, comments, logs, script output and docs in English. No new libraries.
- No git commands: Matteo runs git. One commit at the end (Task 6), no Claude attribution lines.
- The Plus2 does not change: `make upload` with no `BOARD` builds `esp32:esp32:m5stack_stickc_plus2`, port `/dev/ttyACM0`, same behaviour.
- Plus: FQBN `esp32:esp32:m5stack_stickc_plus:PartitionScheme=no_ota`, port `/dev/ttyUSB0`, data partition `0x210000`, size `0x1E0000`. Plus2 data partition: `0x670000`, size `0x180000`.
- AXP192 as M5Unified sets it (reg 0x36 = 0x0C): power on after 128 ms, long press from 1 s, power cut after a 4 s hold. `M5.Power.getKeyState()` returns reg 0x46 bits: `0x02` short press, `0x01` long press; reading clears them.
- LittleFS images: `-b 4096 -p 256`, size = the partition's size.
- `DATA_DIR ?= $(HOME)/rf-remote-data`, outside the repo. No real gate code in the repo: tests use the made-up `tests/fixtures/*.sub`.
- Code under `src/input`, `src/audio`, `src/signal`, `src/learn` stays free of Arduino headers. `src/board.h` is firmware-only (host tests include `config.h`, so the board `#error` cannot live there).
- `make test` baseline: `159 passed, 0 failed`.

## Review Focus

1. The press that powers the Plus on, released during the start-up sound, must not move the selection. Task 5 Steps 2–3 measure it and set `POWER_KEY_BOOT_IGNORE_MS`; Step 6 checks 10 power-ons.
2. A Plus image restored onto the Plus2 (both can be plugged in at once) would overwrite the Plus2's app at `0x210000`: the script must check the connected flash size first. Task 4 test `restore_refuses_wrong_flash`.
3. Restoring an empty or wrong folder must not wipe a remote. Task 4 test `restore_refuses_empty_codes`.
4. A backup that does not unpack (remote off, garbage image) must leave the previous `files/` untouched and keep the raw image. Task 4 test `backup_bad_image_keeps_files`.
5. A click read while the main loop is slow (drawing, LittleFS) must still produce a whole press, and two quick clicks must stay two. Task 2 tests `click_pulse_press_starts_at_first_poll`, `click_pulse_late_poll_never_merges_presses`.

---

### Task 1: Board selection and two builds

**Files:**
- Create: `src/board.h`
- Modify: `Makefile`, `rf-remote.ino` (header comment, start log), `src/power.h`, `src/sound.h`, `src/config.h` (comments that say "Plus2" for both boards)

**Interfaces:**
- Produces:
  ```cpp
  // src/board.h — firmware only
  #if defined(ARDUINO_M5STACK_STICKC_PLUS2)
  constexpr bool BOARD_POWER_KEY_ON_PMIC = false;   // power key on GPIO35
  constexpr const char* BOARD_NAME = "M5StickC Plus2";
  #elif defined(ARDUINO_M5STACK_STICKC_PLUS)
  constexpr bool BOARD_POWER_KEY_ON_PMIC = true;    // power key on the AXP192
  constexpr const char* BOARD_NAME = "M5StickC Plus";
  #else
  #error "Unsupported board: build with BOARD=plus2 or BOARD=plus (see Makefile)"
  #endif
  ```
  Makefile variables: `BOARD ?= plus2`; `FQBN`, `PORT ?=`, `BUILD_DIR := build/fw-$(BOARD)`, `DATA_DIR ?= $(HOME)/rf-remote-data`, `BAUD ?= 921600` (used by Task 4). Any other `BOARD` stops make with `BOARD must be plus2 or plus`.

- [ ] **Step 1: Run `make compile BOARD=plus` on the current tree.** Expected: make ignores `BOARD` and builds the Plus2 (this is the gap the task closes).
- [ ] **Step 2: Write `src/board.h`; include it in `rf-remote.ino`; the start logs become `RF Remote started on %s, %u codes` and `RF Remote started on %s in learn mode (%d edges)` with `BOARD_NAME`.**
- [ ] **Step 3: Makefile:** per-board `FQBN`/`PORT` as in Global Constraints, `compile` and `upload` use `$(BUILD_DIR)`, `monitor` uses `$(PORT)`, `clean` unchanged. Comments: one line per board.
- [ ] **Step 4: Comments:** "Plus2" in `rf-remote.ino` line 1, `src/power.h`, `src/sound.h`, `config.h` (`PIN_BUZZER`, `PIN_BTN_PWR`: "Plus2 only; on the Plus the power key is on the AXP192") say what holds for both boards.
- [ ] **Step 5: Run `make test`.** Expected: `159 passed, 0 failed`.
- [ ] **Step 6: Run `make compile` and `make compile BOARD=plus`.** Expected: both succeed; the Plus sketch size line shows under 2097152 bytes (about 1.32 MB); `build/fw-plus2/` and `build/fw-plus/` both exist. `make compile BOARD=foo` stops with `BOARD must be plus2 or plus`.

### Task 2: Click pulse (Matteo writes `ClickPulse::pressed`)

**Files:**
- Create: `src/input/click_pulse.h`, `src/input/click_pulse.cpp`, `tests/test_click_pulse.cpp`

**Interfaces:**
- Produces:
  ```cpp
  // Turns key events reported after release (the AXP192 power key on the
  // M5StickC Plus) into a pressed level for PressTracker and NewPressDetector.
  class ClickPulse {
   public:
    ClickPulse(uint32_t press_ms, uint32_t gap_ms);
    void click(uint32_t now_ms);    // one more press to play back
    bool pressed(uint32_t now_ms);  // the level now; advances the playback
  };
  ```
  Rules: a queued press starts at the first `pressed()` call made while no press or gap is running, and lasts `press_ms` from that call. After a press, the gap starts at the first `pressed()` call that returns false and lasts `gap_ms`. Every click becomes exactly one press, however late the polls. `millis()` wrap-safe (unsigned differences).

- [ ] **Step 1: Write failing tests in `tests/test_click_pulse.cpp`**, all with `ClickPulse p(100, 50)`:
  - `click_pulse_idle_is_released`: `pressed(0)` false, `pressed(5000)` false.
  - `click_pulse_one_press`: `click(10)`; `pressed(10)` true, `pressed(109)` true, `pressed(110)` false, `pressed(400)` false.
  - `click_pulse_queued_clicks_keep_count`: `click(0)` twice; `pressed`: 0 true, 100 false, 149 false, 150 true, 249 true, 250 false, 1000 false.
  - `click_pulse_late_poll_never_merges_presses`: `click(0)` twice; `pressed`: 0 true, 500 false, 549 false, 550 true, 650 false.
  - `click_pulse_press_starts_at_first_poll`: `click(0)`; `pressed`: 300 true, 399 true, 400 false.
  - `click_pulse_click_during_gap`: `click(0)`; `pressed(0)` true, `pressed(100)` false; `click(120)`; `pressed(120)` false, `pressed(150)` true.
  - `click_pulse_millis_wrap`: `click(0xFFFFFFF0)`; `pressed(0xFFFFFFF0)` true, `pressed(0x53)` true, `pressed(0x54)` false.
- [ ] **Step 2: Run `make test`.** Expected: compile failure, `input/click_pulse.h` missing.
- [ ] **Step 3: Claude writes the header, the constructor, `click()` and a `pressed()` stub returning false with a TODO.** Run `make test`: only the tests expecting true fail.
- [ ] **Step 4: Matteo writes the body of `ClickPulse::pressed`** (learning contribution, about 10 lines), following the rules above. He adds the private members he needs.
- [ ] **Step 5: Run `make test`.** Expected: `166 passed, 0 failed`.

### Task 3: Power key on the Plus

**Files:**
- Create: `src/power_key.h`, `src/power_key.cpp`
- Modify: `src/config.h`, `src/sound.cpp` (`readButtons`, `soundBegin`), `rf-remote.ino` (`setup`, `loop`)

**Interfaces:**
- Consumes: `ClickPulse` (Task 2), `BOARD_POWER_KEY_ON_PMIC` (Task 1).
- Produces:
  ```cpp
  // config.h
  constexpr uint32_t POWER_KEY_POLL_MS = 5;      // AXP192 read interval (Plus)
  constexpr uint32_t POWER_KEY_PULSE_MS = 100;   // synthetic press per click (Plus)
  constexpr uint32_t POWER_KEY_GAP_MS = 50;      // release between two synthetic presses
  constexpr uint32_t POWER_KEY_BOOT_IGNORE_MS = 1500;  // provisional, set in Task 5
  // power_key.h
  void powerKeyBegin(uint32_t now_ms);   // right after M5.begin()
  void powerKeyUpdate(uint32_t now_ms);  // right after every M5.update() in loop()
  bool powerKeyDown(uint32_t now_ms);    // level for readButtons()
  ```
  Behaviour per board:
  - Plus2: `powerKeyBegin` sets `PIN_BTN_PWR` to `INPUT` (moved from `soundBegin`); `powerKeyUpdate` does nothing (M5Unified keeps driving `M5.BtnPWR`); `powerKeyDown` is `digitalRead(PIN_BTN_PWR) == LOW`.
  - Plus: one shared poll, at most every `POWER_KEY_POLL_MS`, calls `M5.Power.getKeyState()`; if bit `0x02` is set and `now_ms - begin_ms >= POWER_KEY_BOOT_IGNORE_MS`, `click(now_ms)`. Every non-zero read logs `Power key: short|long at <ms> ms`, with ` (ignored)` when not clicked. `powerKeyBegin` reads once and discards. `powerKeyUpdate` polls, then `M5.BtnPWR.setRawState(now_ms, pulse.pressed(now_ms))`. `powerKeyDown` polls, then returns `pulse.pressed(now_ms)`.

- [ ] **Step 1: Write `power_key.*` and the `config.h` constants.**
- [ ] **Step 2: `setup()`:** `cfg.pmic_button = !BOARD_POWER_KEY_ON_PMIC;` before `M5.begin(cfg)`; `powerKeyBegin(millis())` right after it. **`loop()`:** `powerKeyUpdate(millis())` right after `M5.update()`. The rest of the loop, `catchUpReleases()` and the setup arming stay as they are: on the Plus `M5.BtnPWR` now carries the pulse.
- [ ] **Step 3: `sound.cpp`:** `readButtons()` uses `powerKeyDown(millis())` for `kBtnPwr`; `soundBegin()` no longer touches `PIN_BTN_PWR`.
- [ ] **Step 4: Run `make test`.** Expected: `166 passed, 0 failed`.
- [ ] **Step 5: Run `make compile` and `make compile BOARD=plus`.** Expected: both succeed, no warnings from the new files.

### Task 4: Data backup and restore

**Files:**
- Create: `tools/data-partition.sh` (executable), `tests/test_data_partition.sh` (executable)
- Modify: `Makefile` (targets `backup-data`, `restore-data`, `test-data`)

**Interfaces:**
- Consumes: Makefile `BOARD`, `FQBN`, `PORT`, `BAUD`, `DATA_DIR` (Task 1).
- Produces: `tools/data-partition.sh backup|restore`, run by make from the repo root with those five variables in the environment. Test-only variables (make passes command-line variables to recipes): `DRY_RUN=1` (no device: esptool commands are printed as `DRY RUN: <command>` instead of run), `DETECTED_FLASH` (the flash size a dry run pretends to detect; default: the board's), `DRY_RUN_IMAGE` (backup: a dry run copies this image to the backup path instead of reading the device, then unpacks it as usual).
  - Everything else comes from `arduino-cli compile --fqbn "$FQBN" --show-properties .`: `build.partitions`, `build.flash_size`, `runtime.platform.path` (CSV at `tools/partitions/<partitions>.csv`, `spiffs` row, fields 4 and 5 trimmed), `runtime.tools.esptool_py.path/esptool`, `runtime.tools.mklittlefs.path/mklittlefs`.
  - Prints `Data partition: offset <offset>, size <size>` as written in the CSV.
  - Flash check (both commands, before touching the device): `esptool -p PORT flash-id`, `Detected flash size: <X>`; when X ≠ `build.flash_size`: `Refusing: the remote on <PORT> has <X> flash, BOARD=<BOARD> expects <Y>`, exit 1.
  - `backup`: `read-flash <offset> <size>` into `$DATA_DIR/backup-<BOARD>-<YYYYMMDD-HHMMSS>.bin`; unpack into a fresh temporary folder in `$DATA_DIR`; if mklittlefs fails or the result has no `codes/` folder: `Backup kept as <image>, but it does not unpack to a code folder; <DATA_DIR>/files left unchanged`, exit 1; else the result replaces `$DATA_DIR/files` and the file list is printed (sorted, relative paths).
  - `restore`: no `*.sub` in `$DATA_DIR/files/codes`: `Refusing: no .sub file in <DATA_DIR>/files/codes`, exit 1. Packs `$DATA_DIR/files` into `$DATA_DIR/restore-<BOARD>.bin` of the partition's size, prints the file list, flash check, `write-flash <offset> <image>`. esptool's default hard reset restarts the remote.
  - All esptool calls pass `-p "$PORT" -b "$BAUD"`.

- [ ] **Step 1: Write `tests/test_data_partition.sh`**: `set -u`, a fresh `mktemp -d` per case removed at exit, `files/codes/` filled from `tests/fixtures/princeton.sub`, `came.sub`, `raw.sub` and `files/sounds.txt` from `sounds/default.txt`; each case prints `ok <name>` or `FAIL <name>`; exit 1 if any failed. Cases (all with `DRY_RUN=1`):
  - `restore_plus_offsets`: `make -s restore-data BOARD=plus` prints `Data partition: offset 0x210000, size 0x1E0000` and a `DRY RUN:` line containing `write-flash 0x210000` and `restore-plus.bin`.
  - `restore_plus2_offsets`: `BOARD=plus2` prints `offset 0x670000, size 0x180000` and `write-flash 0x670000`.
  - `restore_round_trip`: the image from `restore_plus_offsets` unpacked with the core's mklittlefs (`-u`, `-b 4096 -p 256 -s 0x1E0000`) is identical to `files/` (`diff -r`).
  - `restore_refuses_wrong_flash`: `BOARD=plus DETECTED_FLASH=8MB` exits non-zero, prints `Refusing: the remote on /dev/ttyUSB0 has 8MB flash, BOARD=plus expects 4MB`, and no `write-flash` line.
  - `restore_refuses_empty_codes`: `files/codes/` with only `notes.txt` exits non-zero and prints `Refusing: no .sub file in`.
  - `backup_replaces_files`: `files/codes/stale.sub` added; `make -s backup-data BOARD=plus DRY_RUN_IMAGE=<image from restore_plus_offsets>` exits 0; `files/` is identical to the original fixture set (no `stale.sub`); one `backup-plus-*.bin` exists.
  - `backup_bad_image_keeps_files`: `DRY_RUN_IMAGE` = `0x1E0000` zero bytes; exits non-zero, prints `does not unpack`, `files/` unchanged, the `backup-plus-*.bin` kept.
- [ ] **Step 2: Add the three Makefile targets; run `make test-data`.** Expected: every case `FAIL` (script missing).
- [ ] **Step 3: Write `tools/data-partition.sh`** (`#!/usr/bin/env bash`, `set -euo pipefail`) to the interface above.
- [ ] **Step 4: Run `make test-data`.** Expected: 7 × `ok`, exit 0. Run `make test`: `166 passed, 0 failed`.
- [ ] **Step 5: First real backup.** Matteo plugs in the Plus2 and turns it on. Claude runs `make backup-data`. Expected: `Data partition: offset 0x670000, size 0x180000`, Matteo's gate files and `sounds.txt` (if he uploaded one) listed under `~/rf-remote-data/files`. The Plus2 restarts with its gate list unchanged.

### Task 5: Bring-up on the Plus

**Files:**
- Modify: `src/config.h` (`POWER_KEY_BOOT_IGNORE_MS`), `Makefile` (only if Step 1 needs a slower upload)

- [ ] **Step 1: Claude runs `make upload BOARD=plus`** (Plus on `/dev/ttyUSB0`). Expected: written and verified. If the upload fails at the board's default 1500000 baud, append `,UploadSpeed=750000` to the Plus FQBN and retry.
- [ ] **Step 2: Measure the power-on click.** Claude logs the serial port to a file (`arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200`, in the background, with a timeout). Matteo powers the Plus off (hold power 4 s) and on 10 times: 4 quick presses, 4 normal, 2 held about 1 s. Claude reads the `Power key: ... at <ms> ms` lines that appear before the first deliberate press.
- [ ] **Step 3: Set `POWER_KEY_BOOT_IGNORE_MS`:** 0 if no power-on press produced a `short` line; otherwise the largest such `<ms>` plus 300. Rebuild and flash (`make upload BOARD=plus`).
- [ ] **Step 4: Claude runs `make restore-data BOARD=plus`.** Expected: `offset 0x210000, size 0x1E0000`, the same file list as Task 4 Step 5, write verified; the Plus restarts with the Plus2's gates in the same order.
- [ ] **Step 5: Matteo checks on the Plus with the RF433T, on battery and on USB:**
  - start-up sound, last-used gate selected; up, down and first-gate sounds; the beep for "up" comes on release;
  - send opens a real gate; holding A keeps sending; red LED lit while sending;
  - power-off after 10 s; the power button turns it back on; a press during the power-off sound keeps it on;
  - with a custom melody playing, each of A, B and power stops it and then acts;
  - Wi-Fi setup (hold B): upload, send, rename, delete, Sounds section; the largest file in `~/rf-remote-data/files/codes` test-sent from the page;
  - learn mode with the RF433R: capture and save a code; then delete it from the page (the Plus2 stays the master copy).
- [ ] **Step 6: Matteo powers on the Plus 10 times with normal presses.** Expected: the selected gate is always the last one used.

### Task 6: Plus2 regression, README, commit

**Files:**
- Modify: `README.md`

- [ ] **Step 1: Claude runs `make upload` with the Plus2 plugged in.** Matteo checks: list, send, up/down sounds, press-to-stop with each button, Wi-Fi setup opens. Claude runs `make backup-data` again: same file list as Task 4 Step 5 (`upload` did not touch the data).
- [ ] **Step 2: README:**
  - Hardware: after the table, one paragraph: the original M5StickC PLUS works too (`BOARD=plus`); on it a 4 s hold of the power button cuts power and "up" held 1 s or more does nothing.
  - Build and flash: `BOARD=plus2|plus`, default ports, the build folders.
  - New section "Copying codes to another remote": `make backup-data` / `make restore-data`, the remote must be on, `~/rf-remote-data` (raw images kept, `files/` mirrors the last backup), restore replaces every code and the sounds file on the target, NVS (last gate, Wi-Fi password) is not copied, the folder holds your gate codes: keep it out of any repository.
  - Project layout: `src/board.h`, `src/power_key.*`, `src/input/click_pulse.*` in the existing `src/input/` line, `tools/`.
- [ ] **Step 3: Run `make test && make test-data && make compile && make compile BOARD=plus`.** Expected: `166 passed, 0 failed`, 7 × `ok`, both builds OK.
- [ ] **Step 4: Claude writes the commit commands for Matteo** (the unrelated change in `docs/superpowers/plans/2026-12-12-custom-sounds.md` stays out):
  ```bash
  git add Makefile README.md rf-remote.ino src tests tools \
    docs/superpowers/specs/2026-12-19-stickc-plus-design.md \
    docs/superpowers/plans/2026-12-19-stickc-plus.md
  git commit -m "feat: M5StickC Plus support and code backup/restore"
  ```
