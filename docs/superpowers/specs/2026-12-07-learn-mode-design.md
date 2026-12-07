# Learn mode (RF433R) — Design

Date: 2026-12-07
Status: approved 2026-12-07 (proposal + approach A)

## Intent

Matteo wants to copy codes from other gate remotes with the M5 RF433R receiver
unit, without a PC. He powers the Plus2 off, swaps the RF433T for the RF433R on
the Grove port, powers on: the device notices the receiver and enters
"learn new codes" mode on its own. Learned codes become normal gate files.

## Measured facts (device, 2026-12-07)

- RF433R data output is on **G33** (Grove white), as Bruce's config says.
- With the RF433R connected, G33 toggles continuously with receiver noise:
  ~9 000 edges/s (pulses ~110 µs). G32 stays quiet.
- With the RF433T (or nothing) connected, G32 and G33 show **0 edges** and
  follow the internal pull resistor.
- Assumption to confirm with the first real captures (serial log below): noise
  never produces LOW periods of several ms; real transmissions do (sync/pilot
  gaps ≥ ~6 ms), because the receiver AGC locks onto the carrier.

## Goals

- Automatic learn mode at power-on when the receiver is detected; manual
  fallback: hold A while powering on.
- Capture a remote's code with two presses: first press "heard", second press
  confirms. Same code → captured; different code → "rolling code" warning.
- Decode known fixed-code protocols (Princeton, RcSwitch 1–12, CAME, Nice FLO)
  and save clean Key files; unknown but repeating signals saved as RAW.
- Save as `New N.sub`; rename from the Wi-Fi page (new Rename button).
- Eyes-light operation: every learn event has a sound.

## Non-goals

- Cloning rolling codes (detected and refused when decodable; RAW captures of
  rolling remotes cannot be detected and are saved with a warning in the README).
- Frequencies other than 433.92 MHz (receiver is fixed).
- Transmitting in learn mode (no transmitter attached).
- Both modules attached at once (possible with a Grove splitter; not designed for).

## Anti-goals

- A false capture from receiver noise saved as a gate.
- A capture that encodes to a different signal than the original remote.
- Entering learn mode when the transmitter is attached (gates would stop working).

## Constraints

- Same toolchain, no new libraries; English in code and UI.
- Pure C++ for detection threshold, decoding, press grouping and file writing,
  host-tested; ISR and UI are thin glue.
- Decoders must round-trip with the existing encoders (`sig::encode`).

## Approaches

| | Approach | Trade-off |
|---|---|---|
| **A (chosen)** | Decode known protocols, RAW fallback for unknown repeating signals | Clean compact files, rolling-code check; more code |
| B | RAW only (Bruce "record") | Simple; big noisy files, no rolling-code check |
| C | Decode only | Rejects anything unknown |

## Design

### Detection (boot)

Before learn/remote mode is chosen: G33 as `INPUT_PULLDOWN`, count edges for
100 ms. `edges >= 50` → receiver present (measured: 0 vs ~900). Or BtnA held at
boot → learn mode (manual). G32 handling unchanged (TX pin kept low).

### Capture

GPIO interrupt on G33 (CHANGE) stores signed durations (µs; sign = level that
just ended, positive = carrier) in a 4096-entry ring buffer. The main loop feeds
them to the learner. Overflow drops the buffer and resets the current segment.

### Segmenting and decoding (pure)

- Consecutive durations of the same sign are merged (a missed edge).
- A **gap** is a LOW duration ≥ 4 000 µs (rc-switch uses 4 300; data lows of
  rc-switch protocols 8/9 reach 3 200 µs). rc-switch protocol 4, whose sync gap
  is 2 280 µs, cannot be learned (rc-switch has the same limit). A **segment** is the durations between
  two gaps, plus the closing gap. Segments shorter than 8 durations are noise.
- Segment shapes (n = 2N+1 durations before the gap):
  - **P** (non-inverted rc-switch): (+a1,−b1)…(+aN,−bN), +syncHigh, gap = −syncLow.
  - **Q** (CAME, Nice FLO, inverted rc-switch): +head, (−b1,+a1)…(−bN,+aN), gap.
  The first segment of a press usually starts with noise and fails to decode;
  remotes repeat frames, so later segments decode.
- TE of a decoded frame = Σ|durations| / Σ unit factors over the whole frame
  (gap excluded), averaged over the frames of the press; equality of frames
  ignores TE.
- Decoders, tried in order, each returning protocol, bits, key and TE:
  1. **rc-switch** protocols 1–12 (rc-switch receive semantics): pulse = gap /
     the gap's sync factor, each pair matched to zero/one within 60 % of the
     pulse; 8–64 bits. Stricter than rc-switch, which takes the first match
     (a protocol-7 remote decodes as protocol 1, protocol 5 as protocol 2, and
     replays with different timings): the sync's short part (trailing high, or
     the head of inverted protocols) must match too, and among the matching
     protocols the one with the lowest Σ|measured − expected| / pulse wins
     (ties: lowest number).
  2. Naming of the match: protocol 1 → **Princeton** (TE = measured pulse).
     The inverted 36:1 pattern (protocols 11/12) is exactly CAME and Nice FLO:
     pulse within ±15 % of 320 µs → **CAME**, within ±15 % of 700 µs →
     **Nice FLO** (both 8–32 bits; their encoders use fixed timings, so the
     window keeps the replay within 15 %). Anything else → **RcSwitch** with
     `Preset: n` and TE = measured pulse.
- A decoded frame counts only when the **same** frame (protocol, bits, key)
  is decoded at least twice within one press.
- **RAW fallback**: if no decoder matches but ≥ 3 consecutive segments have the
  same duration count (±2) and ≥ 16 durations, the press yields a RAW capture:
  those segments with their gaps (max 2 000 durations). Its **representative**
  is one of those segments with the most common duration count.
- A **press ends** after 300 ms without a valid segment (time = sum of the fed
  durations, so the logic is pure). Noise never closes a segment, so the open
  segment is capped at 512 durations (cleared when exceeded).

### Learn session (pure state machine)

```
LISTENING --press with code X--> HEARD (wait up to 15 s)
HEARD --press with X--> CAPTURED      --A--> save → SAVED → LISTENING
HEARD --press with Y≠X--> ROLLING      --B--> LISTENING
HEARD --15 s timeout--> LISTENING
CAPTURED --B--> LISTENING (discard)
```
Same code: decoded presses compare protocol, bits and key. RAW presses compare
their representatives: same duration count and ≥ 90 % of positions with the
same sign and |d1 − d2| ≤ max(150 µs, 35 % of the longer). This catches
rolling remotes (KeeLoq-style codes change ~half of their first 32 bits) even
though they cannot be decoded. A decoded press and a RAW press never match.
A press that yields nothing (no decode, no RAW) is ignored silently.
HEARD times out silently. ROLLING is dismissed with A or B.

### Screen (portrait, tricorder style)

Header `LEARN MODE` + battery. Body by state:
- LISTENING: "Press a button on the remote near the receiver."
- HEARD: "Got it. Press the same button again."
- CAPTURED: protocol, bits, key in hex, TE (or "RAW, N pulses"); hints `[A] Save`, `[B] Discard`.
- ROLLING: "Codes differ: rolling code (cannot be copied) or another button." `[A/B] OK`.
- SAVED: "Saved as New N" for 1.5 s.
Footer: `[hold B] Wi-Fi`, idle countdown.

### Sounds (added to the cue table)

| Cue | Notes (Hz × ms) |
|---|---|
| LearnOn (instead of PowerOn) | 3000×80, 1500×80, 3000×80 |
| Heard | 2700×120 |
| Captured | 3500×60, 3500×60, 3500×60 |
| Saved | 2000×60, 3500×200 |
| Rolling → existing **Error** cue | |

### Serial log

Every press end prints one line (`[learn] press: N segments, <protocol> <bits>
bit key <hex> TE <us>` or `RAW <n> durations` or `nothing`) and the
representative segment's durations, so a real capture can become a test fixture.

### Power and Wi-Fi

- Learn mode idle timeout 2 minutes (button presses and learn events reset it;
  noise does not), then PowerOff cue and power off.
- Hold B (2 s) → Wi-Fi setup as in remote mode; leaving it returns to learn mode.

### Saving and renaming

- File text written by a pure `.sub` writer (Flipper Key/RAW format, frequency
  433920000, preset `FuriHalSubGhzPresetOok650Async` or the numeric rc-switch
  protocol); must parse back with `parseSubFile` to an equal file.
- Name: first free `New N.sub` (N from 1).
- Web page: **Rename** button per file → `POST /api/rename?name=&to=` (`.sub`
  appended if missing, `checkFileName` rules, refuse if the target exists).

## Calls made by Claude

- Two-press confirmation with rolling-code check; 15 s wait for the second press.
- 2-minute idle in learn mode; 4 ms gap; 300 ms press end; thresholds above.
- RAW rolling-code check by representative comparison (90 %, 150 µs / 35 %).
- CAME/Nice FLO only within ±15 % of their pulse, else RcSwitch with measured TE.
- Auto names `New N`, rename on the web page.

## Left to the builder

- Exact screen layout and fonts within the style above.
- Ring buffer and ISR details, as long as no sample is processed in the ISR beyond
  the timestamp/duration.
