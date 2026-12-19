# M5StickC Plus support and code backup/restore — Design

Date: 2026-12-19
Status: approved 2026-12-19

## Intent

Matteo wants a second remote for his other car, with the same gates as the
first one. The first remote is an M5StickC Plus2; the second unit is an
original M5StickC Plus (ESP32-PICO-D4, 4 MB flash, AXP192 power chip, FT232
USB bridge on `/dev/ttyUSB0`). It is used the same way: while driving, eyes
free, so it must behave like the Plus2, sounds and buttons included.

The gate codes on the Plus2 exist only on the device (learned codes never pass
through the PC), so moving them also gives Matteo the first backup of them.

## Goals

- The firmware builds for either board from the same source:
  `make upload` for the Plus2 as today, `make upload BOARD=plus PORT=/dev/ttyUSB0`
  for the Plus.
- On the Plus, every feature of the README works as on the Plus2: gate list,
  sounds, send and hold-to-send, power-off and wake, press-to-stop melodies,
  Wi-Fi setup, learn mode with the RF433R.
- `make backup-data` reads the code files and the sounds file from a remote
  into a folder on the PC; `make restore-data` writes that folder to a remote,
  of either board. The same two commands later copy a new gate from the Plus2
  to the Plus.

## Non-goals

- The original M5StickC (80×160 screen) and the M5StickS3.
- Two-way sync: the folder on the PC is the master copy, and restore replaces
  everything on the target.
- Copying the NVS (last gate used, Wi-Fi password): each remote keeps its own.
- OTA updates.

## Anti-goals

- The press that powers the Plus on moving the selection: the driver would
  send the wrong gate.
- Any change in how the Plus2 behaves.
- A restore that wipes the gates on a remote by mistake (empty or wrong folder,
  wrong address).
- Gate codes ending up in the public repository.

## Hardware differences that matter

| | Plus2 | Plus |
|---|---|---|
| FQBN | `esp32:esp32:m5stack_stickc_plus2` | `esp32:esp32:m5stack_stickc_plus` |
| Board macro | `ARDUINO_M5STACK_STICKC_PLUS2` | `ARDUINO_M5STACK_STICKC_PLUS` |
| Flash, PSRAM | 8 MB, 2 MB PSRAM | 4 MB, none |
| Power button | GPIO35, active low | AXP192 PEK key, read over I²C |
| Serial port | `/dev/ttyACM0` | `/dev/ttyUSB0` |

Same on both, already handled by M5Unified or unchanged: buttons A (G37) and B
(G39), buzzer on G2, Grove data on G32/G33 (5 V via the AXP192 `EXTEN` on the
Plus, enabled by `output_power`), red LED (`M5.Power.setLed`), display, battery,
`M5.Power.powerOff()`.

The power key is the real difference. The AXP192 latches a short-press or
long-press event in register 0x46 when the key is **released**; it has no
"key is down now" status, and reading the event clears it. M5Unified turns
this into `M5.BtnPWR.wasClicked()`, but `M5.BtnPWR.isPressed()` stays false,
so today's code (`upButton.update(M5.BtnPWR.isPressed())`, `readButtons()`
reading G35) would make the power button dead on the Plus. M5Unified sets the
AXP192 (register 0x36 = 0x0C) to: power on after a 128 ms press, long press
from 1 s, power cut in hardware after a 4 s hold. So on the Plus a press of
"up" held 1 s or more does nothing (on the Plus2 it still counts up to 2 s),
and holding it does not keep the remote awake.

The firmware is 1.32 MB: it does not fit the 1.25 MB app slot of the default
4 MB partition table.

Libraries: with M5GFX 0.2.17 / M5Unified 0.2.11 (core 3.3.3), up to a quarter
of the I2C transactions with the AXP192 failed on the Plus (battery level
jumping between 0% and 85%, power-offs that left the AXP192 on and the ESP32
asleep with no wake-up); the core's `Wire` driver had none on the same board.
M5GFX / M5Unified 0.3.1 fix it (0 failures measured). The firmware requires
them; the esp32 core goes to 3.3.12 at the same time.

## Approaches

Firmware:

1. **One source, two builds — chosen.** Board-specific values live in one place
   and are picked by the board macro; the Makefile picks the FQBN. Fixes and
   features land on both remotes.
2. One binary that detects the board at start — rejected: it would need the
   4 MB partition table on the Plus2 too, which moves its data partition and
   loses the files already there, for no gain over 1.
3. A separate branch for the Plus — rejected: the two would drift apart.

Moving the codes:

1. **Make targets `backup-data` / `restore-data` — chosen.** Reusable for every
   future gate, and a backup on the PC.
2. Upload by hand from the Wi-Fi page — rejected: no new code, but repeated by
   hand at every change, and no backup of the raw partition.

## Design

### Board selection

- `src/config.h` (or a small `src/board.h` it includes) holds the per-board
  values behind `#if defined(ARDUINO_M5STACK_STICKC_PLUS2)` /
  `#elif defined(ARDUINO_M5STACK_STICKC_PLUS)` / `#else #error`.
- Comments and README text that say "Plus2" only where they mean both boards
  become generic.

### Power button on the Plus

- `cfg.pmic_button = false` on the Plus, so M5Unified stops reading the AXP192
  latch: the firmware is its only reader, otherwise `M5.update()` and the
  press-to-stop polling would steal events from each other.
- One function gives the power key's state to everyone who needs it (the main
  loop's up tracker and `readButtons()` in `src/sound.cpp`):
  - Plus2: the current behaviour, unchanged.
  - Plus: each short-press event read from the AXP192 becomes a synthetic
    press lasting a fixed time (long enough to be seen by the 10 ms main loop
    and the 5 ms cue polling), then a release. The `PressTracker` then fires
    `Short` as for a real button. The pulse logic is pure C++ in `src/input/`
    with host tests, like the rest of the button logic.
  - Long-press events are ignored: a long press of "up" does nothing on the
    Plus2 either.
- Resulting behaviour, the same as the Plus2: "up" acts on release, a press
  during a melody stops it and then acts as "up", a press during the power-off
  sound keeps the remote on.
- At start the firmware clears any event already latched. Whether the
  power-on press still produces a click when released after start-up must be
  measured on the device; the rule is fixed: the power-on press never moves
  the selection, a press made after the start-up sound always counts.

### Partitions on the Plus

`PartitionScheme=no_ota`: 2 MB app (1.32 MB used), data partition at 0x210000,
1.9 MB, larger than the Plus2's 1.5 MB, so whatever fits on the Plus2 fits on
the Plus.

### Makefile

- `BOARD ?= plus2`. `plus2`: today's FQBN, `PORT ?= /dev/ttyACM0`.
  `plus`: `esp32:esp32:m5stack_stickc_plus:PartitionScheme=no_ota`,
  `PORT ?= /dev/ttyUSB0`.
- One build folder per board (`build/fw-plus2`, `build/fw-plus`), so switching
  board does not rebuild from scratch each time.
- `DATA_DIR ?= $(HOME)/rf-remote-data`, outside the repository.
- The data partition's offset and size come from the partition CSV of the
  board's scheme in the installed esp32 core (`default_8MB.csv`, `no_ota.csv`,
  `spiffs` row), the same file the build uses: no addresses typed twice.
- `backup-data`: reads the partition with the core's `esptool` into
  `$(DATA_DIR)/backup-<board>-<YYYYMMDD-HHMMSS>.bin` (kept, never overwritten),
  unpacks it with the core's `mklittlefs` (`-b 4096 -p 256`) into a fresh folder
  and, only if that worked, makes it `$(DATA_DIR)/files/`. Prints the file list.
- `restore-data`: refuses if `$(DATA_DIR)/files/codes/` holds no `.sub` file;
  packs `$(DATA_DIR)/files/` into an image of the target partition's size,
  prints the file list, reads the target partition into
  `$(DATA_DIR)/before-restore-<board>-<YYYYMMDD-HHMMSS>.bin` (a restore has no
  other undo, and the default target is the Plus2, the master copy), then
  writes the image at the partition's offset. The remote restarts with the new
  files.
- Order on a new unit: `make upload`, then `make restore-data`. The remote must
  be on (the Plus is unpowered when off, even on USB).

### README

Plus row in the hardware table; `BOARD=` in Build and flash; a section on
copying codes to another remote (backup, restore, what is not copied, restore
replaces everything, keep the folder private); what differs on the Plus (a
4 s hold cuts power, "up" held 1 s or more does nothing).

## Verification

- `make test`; `make compile` and `make compile BOARD=plus`.
- On the Plus with the RF433T, on battery and on USB: start-up sound with the
  last gate selected; the power-on press does not move it; up, down and
  first-gate sounds; send opens the gate; holding A keeps sending; power-off
  after 10 s and wake with the power button; a press during the power-off
  sound keeps it on; each button stops a melody and then acts.
- On the Plus: Wi-Fi setup (upload, send, rename, delete, sounds), the
  largest RAW code test-sent from the page (no PSRAM), learn mode with the
  RF433R.
- `backup-data` from the Plus2, `restore-data` to the Plus: same gates in the
  same order, same sounds.
- The Plus2, reflashed: smoke test of the list, send, sounds; its files are
  still there.

## Left to the builder

- Module layout of the power-key code and the pulse length.
- How to handle a power-on click, once measured (latch clear, short grace
  period, or both), within the rule above.
- How the Makefile reads the partition CSV.
- Upload speed on the Plus if the board default fails over the FT232 bridge.
