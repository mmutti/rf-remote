# Custom sounds file — Design

Date: 2026-12-12
Status: approved 2026-12-12

## Intent

Matteo wants to hear the melodies of his youth instead of the current beeps:
the music of a Sega Master System game he still owns and plays. That music is
copyrighted and this repository is public on GitHub, so the melodies cannot
live in the code. Matteo transcribes them by ear from his console into a text
file that lives only on the remote; the firmware learns to play any melody
from that file.

## Goals

- Any cue can be replaced by a melody read from `/sounds.txt` on the device flash.
- The file is RTTTL (the old Nokia ringtone format), one cue per line, written by hand.
- From the Wi-Fi setup page: upload, download, remove, and play each cue on the
  device to check it. No reflash.
- Optional automatic octave shift, so a melody transcribed at the console's
  pitch lands in the buzzer's loud band.
- A new button press interrupts a playing melody, and that press then acts as usual.
- Two example files in the repo: the current beeps, and an original 8-bit set.

## Non-goals

- Copyrighted melodies anywhere in the repo: code, examples, tests, docs.
- Polyphony, per-cue volume, per-gate sounds.
- Background playback.
- Editing the file inside the web page (it is edited on the PC and uploaded).

## Anti-goals

- With the default file, navigation that feels slower than today.
- A missing, broken or partial file that leaves the remote silent: any problem
  falls back to the built-in beeps, cue by cue.
- A typo that locks the remote for minutes.

## Constraints

- Playback stays blocking (`delay`), and never sounds during an RF transmission.
- Small piezo: loud only in 1.5–3.5 kHz.
- Matteo edits on Windows: CRLF line endings and a UTF-8 BOM must be accepted.
- The parser is pure C++17 and host-tested, like the rest of `src/audio`.
- LittleFS, already mounted by `codesBegin()`.

## Approaches

Where the melodies live:

1. **File on the device, RTTTL, uploaded from the Wi-Fi page — chosen.** Nothing
   copyrighted enters the public repo; melodies change without a reflash; the
   portal already has a validated upload with a temp file.
2. Git-ignored header with note names — rejected: every change needs a compile
   and a flash from the PC.
3. Only original jingles "in the style" — rejected as the main path: Matteo
   wants the original melodies. Kept as one example file.

What happens while a long melody plays:

- **A. A new press interrupts it — chosen.** Cheap: the player checks the buttons
  while it plays.
- B. Blocking with a short cap (about 4 s) — rejected: waiting in the car.
- C. Background playback — rejected: more work, and it must be stopped before
  every transmission.

## Design

### File format

```
# Comments and blank lines are ignored.
fit=on
PowerOn:d=8,o=6,b=160:e,g,a,2c7
Up:d=32,o=7,b=200:a
```

- UTF-8; a leading BOM is ignored; LF or CRLF.
- Blank lines and lines starting with `#` are ignored.
- `fit=on` (at most once, anywhere) turns on octave fitting for every melody in
  the file. Default: off.
- A melody line is RTTTL: `Name:defaults:notes`.
  - **Name** is a cue name, case-insensitive: `PowerOn`, `Up`, `Down`,
    `FirstGate`, `Sent`, `Error`, `PowerOff`, `WifiOn`, `WifiOff`, `LearnOn`,
    `Heard`, `Captured`, `Saved`. Unknown names and duplicates are errors.
  - **Defaults**: `d=` (1, 2, 4, 8, 16, 32), `o=` (1–8), `b=` (25–900 bpm), any
    order, any subset; missing ones take the RTTTL defaults d=4, o=6, b=63.
  - **Note**: `[duration]letter[#][.][octave][.]`, comma-separated, spaces
    ignored, case-insensitive. Letters `a`–`g`, `h` = `b`, `p` = rest. A dot
    makes the note 1.5× longer (before or after the octave, as both appear in
    the wild).
- Pitch: equal temperament, A4 = 440 Hz, rounded to the nearest Hz.
- Note value: `240000 / (b × d)` ms, ×1.5 when dotted.
- Articulation: a note's total time equals its value. It sounds for
  `value − gap` and is followed by `gap` of silence, with
  `gap = min(15 ms, value / 4)` so repeated notes stay distinct. A rest is
  silent for its whole value.
- `fit=off` is accepted too. A melody with no notes is an error.
- Cues missing from the file keep their built-in beeps.
- Limits, checked at upload: file ≤ 8 KB; per cue ≤ 256 notes and ≤ 10 s in
  total (rests included); each note value ≥ 10 ms. Heard ≤ 0.4 s: it plays
  while learn mode waits for the second press, and the receiver buffer holds
  about 0.45 s (added after the final review).
- Errors reject the whole file, reporting the first one as `line N: …`, e.g.
  `line 4: unknown cue "Sendt"`, `line 7 (Sent): bad note "x"`,
  `line 7 (Sent): 12.4 s, longer than 10 s`.

### Octave fitting

- With `fit=on`, each melody is shifted by a whole number of octaves `k`, the
  same for all its notes (rests unaffected), so the tune stays intact.
- Contract: `int fitOctaves(const std::vector<Note>& notes)` returns `k`.
- Proposed rule: the `k` that puts the most sounding time inside 1.5–3.5 kHz;
  ties go to the smallest `|k|`. **Matteo writes this function** during
  implementation; the rule is his to change.

### Playback and interruption

- `Note` gains `gap_ms` with default 30, so the built-in table and its tests stay
  as they are. `freq_hz == 0` is a rest.
- `soundPlay()` returns `true` if the cue played to the end, `false` if it was
  interrupted.
- While a note or gap plays, the player reads the three buttons directly every
  ~5 ms: A = GPIO37, B = GPIO39, PWR = GPIO35, active low (verified against
  M5Unified's Plus2 button code). It does not call `M5.update()`, so no press
  edge is consumed.
- It stops on the first **new** press: a button seen released after playback
  started, then pressed for ≥ 10 ms (debounce). A button already held when the
  cue starts (the press that triggered it, the power button at boot, B after a
  long press) counts only after it has been released.
- After an interruption the code goes on as today; the next `M5.update()` sees
  the press: Up/Down move on release, A sends.
- The pure part — fed button states and time, it answers "stop?" — is host-tested.
- **PowerOff interrupted** (remote and learn mode): power-off is cancelled and
  the idle timer restarts; the press then acts as usual.
- Cues played from the web page are interruptible too.

### Loading

- `soundsLoad()` runs in `setup()` after `codesBegin()` and before the first
  cue. It reads `/sounds.txt` (outside `/codes`, so it never shows in the gate
  list) and parses it. If the file is missing or invalid: built-in beeps, plus
  one line on Serial.
- Reloaded after every upload and removal from the page.

### Wi-Fi setup page

A **Sounds** section under the gate upload:

- Status: `Custom file: 5 of 13 cues, octave fit on`, or `Built-in beeps`.
- The 13 cues, each with name, source (file / built-in), duration and a
  **Play** button that plays it on the device.
- **Upload** (one file, any name, saved as `/sounds.txt` once valid; on error
  the old file stays and the error with its line is shown), **Download**
  (the current file), **Remove** (with confirmation; back to built-in beeps).

API (JSON replies as the existing routes):

| Route | Does |
|---|---|
| `GET /api/sounds` | `{"file":true,"fit":false,"cues":[{"name":"PowerOn","custom":true,"ms":1200},…]}` |
| `POST /api/sounds/upload` | multipart; temp file `/.sounds.tmp`, validated, renamed |
| `GET /api/sounds/file` | `text/plain`, download as `sounds.txt`; 404 when none |
| `POST /api/sounds/delete` | removes `/sounds.txt` |
| `POST /api/sounds/play?cue=Name` | plays the cue on the device; the reply comes when it ends (≤ 10 s) |

### Example files (`sounds/` in the repo)

- `sounds/default.txt`: the 13 built-in cues in RTTTL. Each beep becomes the
  nearest note (within 3% of today's frequency); each line has its own tempo
  so durations stay close to today's. The header comment explains the format,
  the cue names and `fit=on`.
- `sounds/8bit.txt`: original jingles, written for this project: square-wave
  chiptune feel, major pentatonic scale, fast arpeggios, all inside the loud
  band without fitting. Up/Down stay one short note (≤ 100 ms); FirstGate stays
  a double note; Error stays descending; PowerOn, Sent and Saved are short
  fanfares (≤ 1.5 s). No melody from any existing game.
- A host test parses both files and checks the limits above; for
  `default.txt` it also checks each note against the built-in table (same
  note count, pitch within 3%).

### README

A **Custom sounds** section: format cheat sheet, cue names, `fit=on`, how to
upload and test from the Wi-Fi page, links to the two examples. It says that
melodies transcribed from copyrighted music stay on the device and out of the repo.

### Config

New constants in `config.h`: `SOUNDS_PATH`, `MAX_SOUNDS_BYTES` (8 KB),
`MAX_CUE_MS` (10 s), `MAX_CUE_NOTES` (256), button pins.

## Left to the builder

- Module split (e.g. `src/audio/rtttl.*`, a sound set with custom + built-in
  lookup, the interrupt detector).
- Exact JSON fields and page markup, in the style of the existing page.
- Polling and debounce numbers within the bounds above.

## Calls made by Claude

- RTTTL as the format; cue names are the enum names, case-insensitive.
- Octave fitting is opt-in through `fit=on`, so `default.txt` keeps its low
  Error tone exactly where it is.
- Limits: 10 s and 256 notes per cue, 8 KB file, 10 ms minimum note.
- Articulation gap `min(15 ms, value / 4)` inside the note value, so tempo
  matches the transcription.
- An interrupted PowerOff cancels the power-off.
- Play buttons and download in the page: without them, checking PowerOff or
  the learn cues means really powering off or entering learn mode.
- File at `/sounds.txt`, outside `/codes`.
- Example files in `sounds/`.
