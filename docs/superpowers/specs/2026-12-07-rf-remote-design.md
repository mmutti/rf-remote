# RF Remote for M5StickC Plus2 — Design

Date: 2026-12-07
Status: approved 2026-12-07 (portrait layout, no firmware backup)

## Intent

A pocket gate opener. Matteo owns an M5StickC Plus2 with an M5 RF433T unit (SYN115
transmitter) and wants it to replace his gate remotes. Turn it on, pick the gate,
press the main button, done. The device must last as long as possible on its small
battery, so it turns itself off seconds after use.

Gate codes are files in the Flipper/Bruce `.sub` format, uploaded from a phone
through a Wi-Fi access point the device opens on demand.

Reference projects: `../m5stickc-tricorder` (Arduino sketch, M5 buttons, soft-AP
file upload on LittleFS) and `../Bruce` (`.sub` parsing and RF transmission in
`src/modules/rf/rf_send.cpp`, protocol tables in `src/modules/rf/protocols/`).

## Goals

- Boot straight into the gate list. No main menu, no splash.
- Side buttons scroll up/down, front button transmits.
- Power off after 10 s without input, at near-zero standby current.
- Long press on a side button toggles a Wi-Fi access point; the screen shows SSID,
  password, IP and a QR code to join from a phone.
- From the phone: list, upload, delete and test-send gate code files.
- Transmit every fixed-code format Bruce can transmit with a single-pin OOK module.

## Non-goals

- Receiving or recording codes (the SYN115 is transmit-only).
- Rolling-code protocols (CAME Atomo, Nice FloR-S, FAAC SLH, BFT Mitto...). Replaying
  them does not open the gate and can desynchronise the original remote.
- Frequencies other than the 433.92 MHz the SYN115 crystal is fixed to (no 868 MHz).
- FSK presets (the module only does OOK).
- Station-mode Wi-Fi, OTA updates, MQTT, settings menus.

## Anti-goals (failure even if it "works")

- Transmitting a wrong or partial signal silently. An unsupported file must produce
  a clear error, never a guess (Bruce's "fall back to RcSwitch protocol 11" is out).
- A device that stays on in a pocket and is flat when needed (forgotten AP, stuck
  screen, deep sleep that draws milliamps).
- More than one press to reach the gate list after power-on.

## Constraints

- Hardware: M5StickC Plus2 (ESP32-PICO-V3-02, 8 MB flash, 135×240 ST7789V2,
  ~200 mAh battery). Buttons: front BtnA G37, side BtnB G39, power button G35
  (also the only button that powers the device on). Power hold pin G4. Red LED G19.
- RF433T on the Grove port: data on G32 (Grove yellow), same as Bruce's
  "M5 RF433T" default. Pin is a constant in `src/config.h`.
- Toolchain already on this PC: arduino-cli, core esp32:esp32 3.3.3 (board
  `m5stack_stickc_plus2`), M5Unified 0.2.11, M5GFX 0.2.17. No new libraries.
- Default partition scheme `default_8MB` (3 MB app, 1.5 MB data used by LittleFS).
- All code, comments, logs, on-screen and web UI text in English.
- Project is not a git repo yet; Matteo runs all git commands himself.

## Approaches

| | Approach | Trade-off |
|---|---|---|
| **A (chosen)** | Arduino sketch built with arduino-cli, like the tricorder | Same workflow Matteo already uses, zero new dependencies; library versions depend on what is installed on the PC |
| B | PlatformIO project, like Bruce | Reproducible deps and partitions; PlatformIO's espressif32 platform lags the Arduino 3.x core, needs manual pinning — friction for a small project |
| C | Strip Bruce down | Rejected: deleting 95% of a large codebase while staying tied to its menu architecture |

Matteo picked **A**.

## Design

### Modes

```
power button ──► BOOT ──► REMOTE ──(10 s idle)──► POWER OFF
                            │  ▲
          hold side B 2 s   │  │  hold side B 2 s  /  10 min idle
                            ▼  │
                           AP MODE
```

- **REMOTE** is the only mode reached at boot.
- Leaving AP mode returns to REMOTE with a fresh 10 s timer (Matteo's request).
  The 10-minute AP idle timeout also returns to REMOTE, which then powers off
  after its own 10 s — so a forgotten AP cannot drain the battery.

### Buttons

Portrait orientation, 135×240, as in the tricorder (Matteo's choice). The front
button sits below the screen, the power button on the left side, side button B on
the right side. Mapping follows Bruce on the Plus2: power = up, B = down.

| Button | REMOTE | AP MODE |
|---|---|---|
| Power button G35 (left side) | Up (wraps) | — |
| Side B G39 (right side) | Short: down (wraps). Hold ≥ 2 s: enter AP | Hold ≥ 2 s: exit AP |
| Front A G37 (below screen) | Send selected gate; keeps repeating while held | — |

- B's short action fires on release, so a long press never also moves the cursor.
  While B is held past ~0.5 s the footer shows a hint ("Wi-Fi..." progress).
- The power-button press that turned the device on is ignored until released.
- Any button press resets the 10 s timer.

### REMOTE screen

Visual style taken from the tricorder's `drawAppMenu()`: full-screen sprite pushed
once per frame, cyan title, grey separator lines, selected row with blue
highlight and `>`, cyan `^`/`v` scroll indicators, dim key hints at the bottom.

```
┌─────────────────┐
│ RF REMOTE   87% │  header
│ ─────────────── │
│▐> Garage       ▐│  selected: blue bar
│   Main gate     │
│   Condo ped.    │
│   Office        │
│   Shop         v│  scroll indicator
│   ...           │  ~8 rows visible
│ ─────────────── │
│ ████████░░░  6s │  power-off countdown bar
│ [PWR/B] Move    │
│ [A] Send        │
│ [hold B] Wi-Fi  │
└─────────────────┘
```

- Gate name = file name without `.sub`, sorted case-insensitively. Rows use a
  ~16 px font (tricorder uses 20 px row pitch), about 13 characters wide; longer
  names are truncated with `..`. Prefix names to set order (`1 Garage.sub`).
- Startup selection = last gate sent (file name stored in NVS).
- Sending: full-screen "SENDING <name>", red LED on while the radio is keyed,
  then "SENT" for ~0.5 s and back to the list.
- Error (bad/unsupported file): full-screen reason for 2 s, nothing transmitted.
- No files: "No codes. Hold B 2 s for Wi-Fi setup."
- Low battery (< 3.45 V): percentage turns red.

### AP MODE screen

```
┌─────────────────┐
│ WI-FI SETUP     │
│ ─────────────── │
│ ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ │
│ ▓             ▓ │
│ ▓     QR      ▓ │  ~125 px square
│ ▓             ▓ │
│ ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ │
│ SSID            │
│  RF-Remote-3A7F │
│ PASS            │
│  k7m2x9qa4t     │
│ http://         │
│  192.168.4.1    │
│ [hold B] Exit   │
└─────────────────┘
```

- QR (M5GFX `qrcode()`, ~125 px square, white quiet zone) encodes the Wi-Fi join string
  `WIFI:T:WPA;S:<ssid>;P:<pass>;;`. Once a phone is connected it switches to the
  URL `http://192.168.4.1/` and the panel shows "1 client".
- SSID `RF-Remote-XXXX` (last 4 hex digits of the MAC). Password: 10 random
  characters from an unambiguous alphabet, generated at first boot and kept in NVS
  so the phone remembers the network.
- Captive portal: DNSServer answers every name with 192.168.4.1 and the probe URLs
  (`/generate_204`, `/hotspot-detect.html`, `/ncsi.txt`, ...) redirect to `/`, so
  the phone pops up the page after joining. The URL stays on screen as a fallback
  (some captive-portal browsers block file pickers; then open it in the browser).

### Web page

One self-contained HTML page embedded in the firmware (no external assets).
Same idea as the tricorder's file manager, scoped to `/codes`.

- Table: name, size, parsed summary (protocol, frequency) — buttons **Send**
  (test transmit) and **Delete** (with JS confirm).
- Upload: multi-file picker, `.sub` only, max 200 KB each, name ≤ 31 chars incl.
  extension. Each file is parsed before it is kept; invalid or unsupported files
  are rejected with the reason shown in the page. Same name overwrites.
- Endpoints: `GET /` page, `GET /api/files` JSON, `POST /api/upload`,
  `POST /api/delete?name=`, `POST /api/send?name=`.
- Every HTTP request resets the 10-minute AP idle timer.

### Code files and transmission

Supported input: Flipper SubGhz `.sub` text (Key and RAW files), the format Bruce
reads and writes. Parsed fields: `Frequency`, `Preset`, `Protocol`, `Bit`, `Key`,
`TE`, `RAW_Data`/`Data_RAW` (multi-line), `Bit_RAW`.

Validation (reject with a reason, never transmit):
- Frequency outside 433.05–434.79 MHz → "Unsupported frequency 868.35 MHz".
- Preset not OOK (`FuriHalSubGhzPresetOok270Async`, `...Ook650Async`, or a numeric
  RcSwitch protocol id) → "FSK not supported".
- Protocol not in the table below → "Unsupported protocol <name>".

Every protocol is encoded to one representation: a list of signed durations in
microseconds (positive = carrier on, negative = off), Flipper's RAW convention.
One transmitter plays that list on the data pin. This keeps every encoder a pure
function that can be tested on the PC.

| Protocol | Encoding | One "send" |
|---|---|---|
| RAW | `RAW_Data` values as-is, all lines concatenated | once (captures already contain repeats) |
| BinRAW | `Data_RAW` hex → bits, MSB first, each bit one `TE`, high = on | once |
| Princeton | rc-switch protocol 1 timings with pulse = `TE` (default 350 if absent): sync 1/31, 0 = 1/3, 1 = 3/1 | 10 repeats |
| RcSwitch | rc-switch protocol table entry `Preset`, pulse = `TE` | 10 repeats |
| CAME | Bruce `Came.h` table: pilot, then `Bit` bits MSB first, 0 = −320/+640, 1 = −640/+320 | 10 repeats |
| Nice FLO | Bruce `NiceFlo.h` table: same scheme with 700/1400 µs | 10 repeats |

- Multiple `Key`/`RAW_Data` blocks in one file are all sent, in file order.
- Holding the front button repeats the whole send until release (like a real
  remote); a single short press sends once.
- Transmitter: bit-banged `digitalWrite` + `delayMicroseconds`, the approach Bruce
  uses in the field with these modules. Pin driven low before and after.
- The parsed duration list is built fully before keying the radio, so file I/O
  never stretches a pulse.

### Power

- `setup()` first sets G4 HIGH to hold power.
- Power off: backlight off, G4 LOW. On battery that cuts power completely
  (only the RTC stays alive). On USB power the board stays up, so the code then
  enters deep sleep with ext0 wake on G35 LOW — same as Bruce's `powerOff()`.
  The power button turns the device on in both cases.
- REMOTE idle timeout 10 s; AP idle timeout 10 minutes (see Modes).
- Wi-Fi is never started in REMOTE mode; brightness moderate.

### Storage

- LittleFS on the default data partition, format on first mount failure.
  Code files live in `/codes/`.
- NVS (Preferences, namespace `rfremote`): `last` (last sent file name),
  `appass` (AP password).

### Project layout

```
rf-remote/
  rf-remote.ino           setup/loop, mode state machine
  src/config.h            pins, timeouts, limits
  src/power.{h,cpp}       hold pin, power off, battery
  src/ui.{h,cpp}          REMOTE / sending / error / AP screens
  src/buttons.{h,cpp}     short/long press detection on top of M5Unified
  src/codes.{h,cpp}       list /codes, load file, NVS last selection
  src/portal.{h,cpp}      soft AP, DNS, WebServer, embedded page
  src/radio.{h,cpp}       play a duration list on the data pin
  src/signal/sub_file.{h,cpp}  .sub text → parsed struct + validation (pure C++)
  src/signal/encoders.{h,cpp}  parsed struct → duration list (pure C++)
  tests/                  host tests for src/signal with g++ + fixture .sub files
  Makefile                compile / upload / monitor / test targets
  README.md               build, flash, usage, supported formats
```

`src/signal/` uses only the C++ standard library (no Arduino headers) so it
compiles both in the sketch and in host tests.

### Verification

- Host tests (`make test`): parser and every encoder against hand-written fixture
  files with known expected durations; validation errors for 868 MHz, FSK preset,
  unknown protocol, malformed lines.
- Firmware compiles with `arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus2`.
- On the device: boot to list, scroll, power off after 10 s on battery, deep sleep
  on USB, AP + QR join from a phone, upload/delete/test-send from the page.
- Real gates: Matteo tests with his files. If a code does not open a gate, compare
  with a capture from a receiver (Flipper/RF433R) — outside this project.

### Flashing

The Plus2 currently runs other firmware; Matteo does not need it kept, so no
backup. Upload with `make upload` on `/dev/ttyACM0`.

## Calls made by Claude (check these)

1. Power button (left) = up, side B (right) = down. Portrait layout is
   Matteo's choice.
2. AP toggle on side B (2 s hold), because the power button also powers on.
3. 10 s timer resets on every press, and after a send.
4. Hold front button = keep transmitting; short press = one send.
5. Startup selection = last gate sent.
6. AP auto-exits after 10 minutes without requests, then the device powers off.
7. Wi-Fi password random per device, stored once; SSID with MAC suffix.
8. Captive portal plus Wi-Fi QR that switches to a URL QR once a phone joins.
9. Unsupported files rejected at upload, not stored.
10. Web page includes a test-send button.
11. Repeats: 10 for key-based protocols, 1 for RAW/BinRAW.

## Left to the builder

- Fonts, colours, exact pixel layout within the sketches above.
- rc-switch protocol table values (port from rc-switch, same as Bruce's fork).
- Exact debounce and long-press UI feedback.
- Whether to use M5Unified's `M5.Power.powerOff()` or direct G4/deep-sleep calls,
  as long as the behaviour above holds on battery and on USB.
