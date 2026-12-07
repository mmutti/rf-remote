# Audio feedback — Design (small change)

Date: 2026-12-07
Status: approved 2026-12-07

## Intent

Matteo opens gates while driving. Every action in the gate list must be
confirmed by sound so he never has to look at the screen; a quick glance is
enough to choose a gate (8 gates), and the usual case — last gate already
selected at power-on — needs no glance at all.

## Goals

- Distinct sounds for: power-on, up, down, landing on the first gate, code sent,
  error, automatic power-off.
- Counting from the first-gate sound lets him find any gate without the screen.

## Non-goals

- Mute or volume settings (not asked).
- Sounds inside Wi-Fi setup mode beyond entering/leaving it (he looks at the QR code there).
- Spoken names or per-gate sounds.

## Constraints

- Plus2 buzzer on G2 (see Driver below). No new libraries.
- Never sound during an RF transmission (timing is bit-banged).
- Small piezo: maximum volume, frequencies in the 1.5–3.5 kHz range where it is loudest.

## Approaches

First built with `M5.Speaker.tone()` (M5Unified owns G2 when its speaker is
enabled). On the device it crackled even at 80% volume: M5Unified renders the
buzzer as 1-bit delta-sigma audio. Replaced by an LEDC square wave with the
speaker disabled, the approach Bruce uses on the same board.

## Design

| Cue | Notes (Hz × ms) |
|---|---|
| PowerOn | 1500×80, 3000×80 |
| Up | 3500×40 |
| Down | 2000×40 |
| FirstGate (replaces Up/Down when the selection lands on index 0) | 2700×40, 2700×40 |
| Sent | 2000×60, 2700×60, 3500×100 |
| Error | 1200×200, 800×300 |
| PowerOff | 3000×80, 1500×120 |
| WifiOn (added on request) | 2500×50, 3500×50, 2500×50, 3500×50 |
| WifiOff (added on request; also on the 10-minute auto-exit) | 3500×50, 2500×250 |

- Notes are separated by a 30 ms gap. Each cue plays to completion before the
  code continues (M5Unified queues only two notes per channel); Up/Down last
  40 ms so this is imperceptible.
- Volume 204 (80%), Matteo's choice after the device test.
- Driver: LEDC square wave on G2 via `ledcAttach` (auto channel and timer: under
  core 3.x M5GFX auto-assigns the backlight to channel 0 at 256 Hz, so a fixed
  channel would share its frequency) and `ledcWrite`,
  volume as duty = asin(volume/255)/pi. M5Unified's speaker was dropped: it drives
  the buzzer with 1-bit delta-sigma audio, which crackled on the device; Bruce
  drives the same buzzer with a plain square wave (`tone()`).
- Up/Down with an empty list: no sound (nothing moved).
- Sent plays once after the last transmission (hold-to-repeat included) and after
  a web test-send. Error plays when a file cannot be sent (device or web).
- PowerOff plays before `powerOffNow()` cuts power.
- Pure part, host-tested: `navigationCue(moved_up, new_index)` and the note
  table. Frequencies are starting values to tune after a test in the car.

## Calls made by Claude

- First-gate double beep as the orientation landmark.
- Error and power-off cues added (not asked): silence would be ambiguous.
- Blocking playback instead of background (see above).
