# Wonk-E — Command Reference Guide (Version 6.3)

**Animatronic Eyes** • Arduino Uno & Adafruit 16-Channel PWM/Servo Shield (`0x40`) • Dual-Eye Motion Sketch v6.3

> **Serial Monitor Setup:** Connect at **115200 baud** with line ending set to **Newline**. Commands are case-insensitive. Type any command below and press Enter to trigger the action or switch modes.

---

## 1. Core Modes, Diagnostics & Blink Variations

| Command | Description & Behavior | In Auto Mode? |
| :--- | :--- | :--- |
| `auto` | Starts autonomous gaze mode: shifts eyes between random targets using 70% snappy saccades (`4°/tick`) and 30% smooth pursuit (`1°/tick`), with upper-lid vertical gaze follow outside mood-locked postures. | **Active mode** |
| `help` | Prints the command summary plus a reminder of sticky modes versus timed/one-shot actions. | Manual only |
| `status` | Prints Wonk-E's active mode, lid action and stage, sleep relax state, describe state, gaze coordinates, roll/double-blink flags, and current/target servo angles. | Manual only |
| `limits` | Prints `minSafe`, `center`, `maxSafe`, `currentAngle`, and `targetAngle` for all 6 calibrated eye channels. | Manual only |
| `relax` | Toggles sleep servo relax (enabled by default; cuts PWM after reaching `SLEEP`). Any motion command re-engages PWM; `sleep` re-enables it if off. | Manual only |
| `describe [on\|off]` | Toggles or sets one-line narration messages prefixed with `[Wonk-E]` on behavior transitions (e.g., looking left, blinking, winking, sleeping). | Manual only |
| `wake` | Runs a non-blocking wake sequence (opens lids, glances slightly up, blinks, then enters `auto`). | Manual only |
| `scan` / `glance` | Runs a non-blocking scan sequence (`left` → `right` → `center` → `blink`), then resumes `auto`. | Manual only |
| `center` | Cancels active blinks, sequences, or rolls and returns all 6 servos to their calibrated center angles (`Ch 5 = 75°`; all others `90°`). | Manual only |
| `blink` | Triggers a single 80% partial-close blink (`Ch 0 → 67°`, `Ch 4 → 108°`) with snappy step speed (`5°/tick`) and a `60 ms` hold before reopening. | **Yes** (25% chance per gaze shift) |
| `doubleblink` | Performs two quick 80% blinks back-to-back separated by a `120 ms` gap. | **Yes** (10% chance per gaze shift) |
| `slowblink` | Performs a heavy, slower 80% blink (`2°/tick`, `140 ms` hold). Wakes eyes out of `sleep` if currently sleeping. | Manual only |
| `wink left` / `wink l` | Closes the left eyelid (`Ch 4 → 120°`) for `220 ms` while keeping the right eyelid open for clear contrast. | Manual only |
| `wink right` / `wink r` | Closes the right eyelid (`Ch 0 → 55°`) for `220 ms` while keeping the left eyelid open for clear contrast. | Manual only |

---

## 2. Expression Moods & Demo Animations

| Command | Description & Behavior | In Auto Mode? |
| :--- | :--- | :--- |
| `sleep` | Re-enables sleep relax if disabled, centers both eyeballs, and shuts both eyelids tightly (`Ch 0 → 48°`, `Ch 4 → 127°`). | Manual only |
| `squint` | Narrows both eyelids to 50% closed and slowly scans left and right in smooth pursuit. Stays in mode until changed. | Manual only |
| `sideeye [left\|right]` | Locks a horizontal gaze (`±0.85`, defaults to right) with narrowed eyelids (58% closed) until changed. | Manual only |
| `surprised` | Snaps gaze slightly up-center, opens both eyelids to 100%, and holds for `2.5 s` before automatically returning to `auto` mode. | Manual only (auto-resumes `auto`) |
| `drowsy` | Droops eyelids to 68% closed, gazes slightly downward, and triggers periodic slow blinks. Stays in mode until changed. | Manual only |
| `roll` | Runs a smooth circular eye roll over `1.4 s` using cosine/sine motion, then restores the previous mode (or `CENTER_HOLD` from `SLEEP`). | Manual only |

---

## 3. Direct Gaze Steering (Manual Hold)

| Command | Description & Behavior | In Auto Mode? |
| :--- | :--- | :--- |
| `look <h> <v>` | Strictly validates and moves both eyes to normalized coordinates from `-1.0` to `1.0` (e.g., `look 0.6 -0.4`). Upper lids track vertical angle outside mood-locked postures. | Manual only |
| `left` / `right` | Snaps both eyes left (`h = -0.85, v = 0`) or right (`h = +0.85, v = 0`) and holds position. | Manual only |
| `up` / `down` | Snaps both eyes up (`v = +0.80`) or down (`v = -0.75`) with automatic upper-lid follow and holds position. | Manual only |

---

## 4. Quick Notes on Automatic Behaviors & Hardware Mapping

* **Mood-Locked Lid Follow:** Outside `SLEEP`, `SQUINT`, `SIDEEYE`, and `DROWSY`, `setGazeNormalized()` subtly lifts open eyelids when looking up and drops them when looking down (`LID_TRACK_FACTOR = 0.18`).
* **Calibrated Channels:**
  * `Ch 0` — Right Lid (`48°` sleep / `55°` closed / `90°` center / `115°` open)
  * `Ch 1` — Right Vert (`60°–120°`, center `90°`)
  * `Ch 2` — Right Horiz (`60°–120°`, center `90°`)
  * `Ch 4` — Left Lid (`60°` open / `90°` center / `120°` closed / `127°` sleep)
  * `Ch 5` — Left Vert (`45°` up / `75°` center / `105°` down)
  * `Ch 6` — Left Horiz (`65°–115°`, center `90°`)