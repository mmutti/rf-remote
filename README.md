# RF Remote

A pocket gate opener built on the **M5StickC Plus2** (the original Plus works
too). It replaces the bunch of 433.92 MHz remotes for your gates and garage
doors: it sends their codes through the **M5 RF433T** transmitter unit and
learns them from the original remotes with the **M5 RF433R** receiver unit.

![The remote (StickC Plus2 with the RF433T underneath) and the RF433R receiver](docs/images/overview.jpg)

It is made to be used while driving: the gate you used last is already
selected when you turn it on, every action has its own sound so you never need
to look at the screen, and it switches itself off 10 seconds after the last
button press.

## Features

- **All your gates in one device.** Pick the gate with the side buttons, press
  the front button to send; hold it to keep sending.
- **Eyes-free.** Distinct sounds for up, down, first gate, sent, error and
  power-off: count the presses from the first-gate sound.
- **Your own melodies.** Replace any sound with a melody from a text file
  (RTTTL, the old ringtone format) uploaded from the phone. Any button press
  cuts a playing melody short.
- **Learns from the original remote.** Plug in the RF433R instead of the
  transmitter and the device starts in learn mode. Press the remote's button
  twice, then save. Princeton (PT2262/EV1527), CAME, Nice FLO and rc-switch
  protocols 1–12 are decoded into clean key files; any other repeating signal is
  stored as RAW, and when it is one frame repeated the receiver's jitter and
  distortion are cleaned out. Two presses that differ (rolling codes) are refused.
- **Setup from the phone, no app.** The device opens a Wi-Fi access point and
  shows a QR code; the web page uploads, test-sends, renames and deletes codes.
- **Flipper Zero / Bruce compatible.** Codes are standard `.sub` files (Key and
  RAW), so recordings made with a Flipper or the Bruce firmware work as they are.
- **Host-tested core.** Parsing, encoding, decoding, learning and the button
  logic are plain C++ with unit tests that run on the PC (`make test`).

## Responsible use

Use it only for gates and doors you are allowed to open. It copies **fixed
codes** only: most recent remotes use rolling codes, which cannot be copied
(see [Supported codes](#supported-codes)). Short-range transmitters on
433.92 MHz are regulated: keep to your country's rules.

## Bill of materials

### Hardware

All parts are from the [M5Stack store](https://shop.m5stack.com).

| Qty | Part | SKU | Size, weight | Role and wiring |
|---|---|---|---|---|
| 1 | [M5StickC PLUS2](https://shop.m5stack.com/products/m5stickc-plus2-esp32-mini-iot-development-kit) | K016-P2 | 48 × 24 × 13.5 mm, 16.7 g | The remote; USB-C for flashing and charging |
| 1 | [RF Unit 433MHz Transmitter (SYN115)](https://shop.m5stack.com/products/rf-unit-433mhz-transmitter-syn115) | U114 | 48 × 24 × 8 mm, 6.6 g | Sends the codes; Grove port, data on **G32** (yellow wire) |
| 1 | [RF Unit 433MHz Receiver (SYN531R)](https://shop.m5stack.com/products/rf-unit-433mhz-receiver-syn513r) | U113 | 48 × 24 × 8 mm, 6.9 g | Only to learn codes; Grove port instead of the RF433T, data on **G33** (white wire) |
| 1 | [SandwichC Brick](https://shop.m5stack.com/products/sandwichc-brick) | A123 | 2.6 g | Holds the unit under the Plus2 with screws, no glue or tape; its 5 cm Grove cable connects the two |

Assembled with the RF433T it is 48 × 24 × about 26 mm and weighs about 26 g.
The M5Stack store lists the M5StickC PLUS2 as end of life; its successor, the
M5StickS3, is not supported by this firmware.

The original **M5StickC PLUS** works too: build with `BOARD=plus` (see
[Build and flash](#build-and-flash)); the units and the wiring are the same. Its
power button goes through the AXP192 power chip, so it acts on release like
the others, but a press held 1 s or more does nothing, holding it does not keep
the remote awake, and a 4 s hold cuts power.

<p align="center">
  <img src="docs/images/front.jpg" alt="Front: the gate list with the last used gate selected" width="32%">
  <img src="docs/images/back.jpg" alt="Back: the RF433T unit" width="32%">
</p>
<p align="center">
  <img src="docs/images/side.jpg" alt="Side: StickC Plus2, SandwichC Brick, RF433T" width="66%">
</p>
<p align="center"><em>Front (gate names after the first one blurred), back with the RF433T, side with the SandwichC Brick in the middle.</em></p>

If nothing is transmitted, check the wiring and try `PIN_RF_TX = 33` in
`src/config.h`.

### Software

| Component | Version | License | Used for |
|---|---|---|---|
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) | 3.3.12 | LGPL-2.1 | Wi-Fi access point, web server, captive DNS, LittleFS, NVS preferences, GPIO interrupt |
| [M5Unified](https://github.com/m5stack/M5Unified) | 0.3.1 | MIT | Buttons, power-off, battery, AXP192 power key (Plus) |
| [M5GFX](https://github.com/m5stack/M5GFX) | 0.3.1 | MIT | Display and QR code |

No other libraries: the `.sub` parser and writer, protocol encoders and
decoder, learning logic and web page are part of this repository.

## Build and flash

Requirements: `arduino-cli` with core `esp32:esp32` 3.3.x, libraries M5Unified and
M5GFX 0.3.1 or later (with 0.2.x the Plus loses I2C transactions with its power
chip: wrong battery level, power-offs that leave it stuck until a 4 s hold).

```bash
make test        # host unit tests (parser, encoders, decoder, learning, buttons, menu) with g++
make test-data   # checks of the code backup/restore script, no remote needed
make compile     # firmware build
make upload      # build and flash
make monitor     # serial log at 115200 baud
```

`BOARD` picks the remote: `plus2` (default, M5StickC PLUS2 on `/dev/ttyACM0`)
or `plus` (M5StickC PLUS on `/dev/ttyUSB0`, partitions with 2 MB for the
firmware and 1.9 MB for codes). For example `make upload BOARD=plus`; `PORT=`
overrides the port. Each board builds in its own folder, `build/fw-<board>`.

## Usage

The screen is portrait. The power button is on the left side, button B on the
right side, button A on the front below the screen.

| Button | Gate list | Wi-Fi setup |
|---|---|---|
| Power (left) | Power on / move up | — |
| B (right) | Move down; **hold 2 s**: Wi-Fi setup | **Hold 2 s**: back to the list |
| A (front) | Send the selected gate; keeps sending while held (max 30 s) | — |

- At power-on the last gate you sent is already selected.
- The bar at the bottom counts down to power-off; every button press restarts it.
- On battery, power-off cuts power completely. On USB the device deep-sleeps
  instead; in both cases the power button turns it back on.
- While sending, the red LED is lit.

### Sounds (eyes-free use)

Every action in the gate list has its own sound, so the remote can be used
without looking at the screen:

| Sound | Meaning |
|---|---|
| two rising notes | powered on (last gate used is selected) |
| short high beep | moved up |
| short low beep | moved down |
| quick double beep | you are on the **first** gate: count presses from here |
| three rising notes | code sent (once, after the last repeat) |
| two low falling notes | error: the code could not be sent |
| two falling notes | powering off |
| four-note warble | Wi-Fi setup on (buttons in the list do nothing until you leave it) |
| short then long note | Wi-Fi setup off, back to the gate list |

Inside Wi-Fi setup only the page's test-sends make sounds. Learn mode has its
own sounds (below). Built-in tones are defined in `src/audio/cues.cpp`; you can
replace any of them with your own melody (see [Custom sounds](#custom-sounds)).

## Learning codes (RF433R)

1. Power off, unplug the RF433T, plug the RF433R into the Grove port, power on.
   The device notices the receiver and starts in **learn mode** (high-low-high
   sound, `LEARN MODE` on the screen). Holding **A** while powering on forces
   learn mode.
2. Press a button of the original remote near the receiver: one beep,
   `PRESS AGAIN`. Press the same button again within 15 seconds. The `Last:`
   line shows what the last press gave (frames received and the result).
3. Same code twice: three quick beeps and `CAPTURED` with the protocol and key.
   **A** saves it as `New 1`, `New 2`, … (rising two notes, `SAVED`); **B**
   discards it. Rename it from the Wi-Fi page.
4. `CODES DIFFER` (error sound): the remote uses rolling codes and cannot be
   copied, or the second press was another button. **A** or **B** to retry.
   `CAPTURED` does not prove a fixed code: try every learned code at its gate.
5. Power off, put the RF433T back, power on: the new gates are in the list.

Known fixed-code protocols (Princeton, CAME, Nice FLO, rc-switch) are saved as
clean key files; any other repeating signal as RAW. When the RAW signal is one
frame repeated (`RAW cleaned`), its lengths are evened out, the receiver's
HIGH/LOW offset is removed when it is clearly the receiver's, and the frame is
saved 10 times; otherwise it is saved as received. Remotes using rc-switch
protocol 4 cannot be learned. Wi-Fi setup works as in the gate list (hold **B**)
and returns to learn mode. Learn mode powers off after 2 minutes without
activity. The serial log (`make monitor`) prints every press, for diagnosis.

| Sound | Meaning |
|---|---|
| high-low-high | powered on in learn mode |
| one beep | first press heard: press again |
| three quick high beeps | code captured: A saves, B discards |
| low then high note | saved |
| two low falling notes | codes differ, or cannot save |

## Adding gate codes (Wi-Fi setup)

1. Hold **B** for 2 seconds. The screen shows a QR code, the network name
   (`RF-Remote-XXXX`), the password and the address `192.168.4.1`.
2. Scan the QR code with the phone camera to join the network. The page usually
   opens by itself; otherwise open `http://192.168.4.1` in the browser (the QR
   code switches to that address once the phone is connected).
3. Upload one or more `.sub` files. Each file is checked before it is stored;
   unsupported files are rejected with the reason. Uploading the same name again
   replaces the file.
4. Use **Send** on the page to test a code, **Rename** to change its name
   (learned codes arrive as `New 1`, `New 2`, …; `.sub` is added for you),
   **Delete** to remove it.
5. Hold **B** for 2 seconds to return to the gate list. Wi-Fi setup also closes
   by itself after 10 minutes without page activity.

The gate name on the device is the file name without `.sub`. Names are sorted
alphabetically: prefix them to choose the order (`1 Garage.sub`, `2 Main gate.sub`).
Names are limited to 31 characters including `.sub`; files to 200 KB.

The Wi-Fi password is generated once per device and kept across power cycles.

## Custom sounds

Any sound can be replaced by a melody from a text file, one line per sound, in
[RTTTL](https://en.wikipedia.org/wiki/Ring_Tone_Text_Transfer_Language) (the
old ringtone format). Start from one of the examples:

- [`sounds/default.txt`](sounds/default.txt): the built-in beeps.
- [`sounds/8bit.txt`](sounds/8bit.txt): original 8-bit style jingles.

```
# comment
fit=on
PowerOn:d=8,o=5,b=160:e,g,a,2c6
Up:d=32,o=7,b=120:g
```

- **Line:** `Name:settings:notes`. Spaces, blank lines, `#` comments, Windows
  line endings and a UTF-8 BOM are fine.
- **Name:** `PowerOn`, `Up`, `Down`, `FirstGate`, `Sent`, `Error`, `PowerOff`,
  `WifiOn`, `WifiOff`, `LearnOn`, `Heard`, `Captured`, `Saved` (any case).
  Sounds left out keep their built-in beeps.
- **Settings:** `d=` default duration (1, 2, 4, 8, 16, 32), `o=` default
  octave (1–8), `b=` tempo in beats per minute (25–900). Defaults: `d=4,o=6,b=63`.
- **Notes:** `[duration]letter[#][.][octave]`, comma-separated. Letters `a`–`g`
  (`h` = `b`), `p` is a rest, `#` sharp, `.` one and a half times longer.
  `8c#7.` is a dotted eighth C♯7.
- **`fit=on`:** moves each melody by whole octaves so it lands in the buzzer's
  loud band (1500–3500 Hz). Write the notes at the pitch you hear them; the tune
  stays the same, only higher or lower.
- **Limits:** 10 s and 256 notes per sound, notes of at least 10 ms, files up
  to 8 KB. `Heard` stays under 0.4 s: learn mode keeps listening for the
  second press while it plays.

Upload the file in Wi-Fi setup, **Sounds** section. It is checked first: an
error names the line (`line 7 (Sent): bad note "x"`) and the previous sounds
stay. **Play** plays each sound on the device; **Download** returns the file
in use; **Remove** goes back to the built-in beeps.

Pressing any button while a melody plays stops it, and the press then works
as usual. Pressing one during the power-off sound keeps the remote on.

The file lives only on the device. If you transcribe music you don't own the
rights to, keep it there and out of public repositories.

## Copying codes to another remote

The code files and the sounds file live only on the remote. Two commands copy
them through a folder on the PC, `~/rf-remote-data`, for a second remote or as
a backup:

```bash
make backup-data                  # remote -> ~/rf-remote-data/files
make restore-data BOARD=plus      # ~/rf-remote-data/files -> remote
```

- The remote must be on: power it on and hold **B** for Wi-Fi setup, so it
  stays on. Both boards can be plugged in at once (different ports); `BOARD=`
  says which one.
- `backup-data` keeps the raw image (`backup-<board>-<date>.bin`, never
  overwritten); `files/` then holds exactly what was on the remote.
- `restore-data` replaces **every** code and the sounds file on the target with
  the contents of `files/`. It refuses an empty `files/codes` and a remote whose
  flash size does not match `BOARD`. Before writing it keeps what the target
  held as `before-restore-<board>-<date>.bin`, so codes learned there and not
  copied back first can still be recovered.
- Not copied: the last gate used and the Wi-Fi password; each remote keeps its
  own.
- You can edit `files/` before a restore: add or remove `.sub` files, change
  `sounds.txt`.

The folder holds your gate codes: keep it out of any repository.

## Supported codes

Flipper SubGhz `.sub` files (Key and RAW), the format Flipper Zero and Bruce save.

| `Protocol:` | Notes |
|---|---|
| `RAW` | Recorded timings, sent as captured; silences over 0.1 s are shortened. Bruce recordings (`Preset: 0`) are accepted |
| `BinRAW` | Sent once, bit timing from `TE` |
| `Princeton` | rc-switch protocol 1 timings with the file's `TE` (350 µs if missing), 10 repeats |
| `RcSwitch` | rc-switch protocol from `Preset` (1–12), pulse from `TE`, 10 repeats |
| `CAME` | 12/24-bit fixed code, 10 repeats |
| `Nice FLO` | 12/24-bit fixed code, 10 repeats |

Rejected, with the message shown on the device and on the page:

- `Unsupported frequency 868.35 MHz`: the SYN115 transmits only on 433.92 MHz
  (433.05–434.79 MHz files are accepted).
- `FSK not supported`: the module is AM/OOK only.
- `Unsupported protocol <name>`: anything not in the table above.
- `Unsupported preset <name>`, `Missing ...`, `Malformed ...`, `No signal data`:
  incomplete or damaged file.
- `Signal too long`: a single send would last more than 30 s.

**Rolling codes do not work.** Remotes such as CAME Atomo, Nice FloR-S, FAAC SLH
and BFT Mitto change their code at every press. Replaying a recorded press does not
open the gate and can desynchronise the original remote.

## Project layout

```
rf-remote.ino           setup/loop, gate list, learn and Wi-Fi setup modes
src/config.h            pins, timeouts, limits
src/codes.*             code files on LittleFS (/codes), last sent gate in NVS
src/portal.*            soft AP, captive DNS, web server, file API
src/web_page.h          the web page
src/radio.*             bit-banged OOK transmitter on the data pin
src/sender.*            file -> validated, encoded duration list
src/receiver.*          RF433R detection and edge capture (interrupt, ring buffer)
src/learn_mode.*        learn mode: receiver -> session -> sounds, screen, storage
src/sound.*             buzzer cues (LEDC square wave), sounds file loading, press-to-stop
src/ui.*                screens
src/board.h             per-board facts (Plus2 or Plus), picked by BOARD
src/power.*             power-off and battery
src/power_key.*         power key: GPIO35 (Plus2) or AXP192 (Plus)
src/signal/             .sub parser, writer and protocol encoders (pure C++, host-tested)
src/learn/              frame decoder, press listener, RAW cleaner, two-press session (pure C++, host-tested)
src/audio/              cue table, RTTTL sounds file, octave fit, tone duty (pure C++, host-tested)
src/input/              press tracker, new-press detector, menu model, click pulse (pure C++, host-tested)
sounds/                 example sounds files
tests/                  host tests, .sub fixtures (made-up codes), data script checks
tools/                  data-partition.sh: code backup/restore (make backup-data / restore-data)
docs/images/            photos for this README
docs/superpowers/       design specs and implementation plans
```

## How it works

- **Sending.** A `.sub` file becomes a list of signed durations in µs (positive =
  carrier on); the radio module bit-bangs them on the transmitter's data pin with
  busy-wait delays.
- **Receiving.** A GPIO interrupt timestamps every edge of the receiver's output
  into a ring buffer; the main loop turns them into durations.
- **Learning.** Durations are split into frames at LOWs of 4 ms or more. Each
  frame is matched against the rc-switch protocol table: bits are told apart by
  grouping each level's durations into short and long, which survives the
  receiver lengthening one level and shortening the other. A press ends after
  300 ms without frames; a code counts when the same frame arrives at least
  twice in a press, and is captured when two presses agree.

The design notes and implementation plans written while developing it with
Claude Code are in `docs/superpowers/`.

## Credits

- [Bruce](https://github.com/pr3y/Bruce) firmware: M5StickC Plus2 and RF433R pin
  mapping, the buzzer approach, CAME and Nice FLO timings; its `.sub` recordings
  (numeric presets, long gaps) are read as they are.
- [rc-switch](https://github.com/sui77/rc-switch): protocol timing table.
- Flipper Zero: the `.sub` file format.

## License

[GNU General Public License v3.0](LICENSE).
