# Wonk-E Fleet Registry

| rig_id | Microcontroller | Driver / Shield | I2C / Pins | COM / USB Port | Last Flashed Git Tag |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `uno` | Arduino Uno | Adafruit 16-Ch PWM/Servo Shield (`0x40`) | A4/A5 (shield) | TBD | `v6.3.0-uno` |
| `nano` | Arduino Nano v3.0 | PCA9685 16-ch breakout (`0x40`) | A4/A5, 5V VCC | TBD | `v6.3.0-nano` |
| `esp` | ESP32-S3 N16R8 | PCA9685 16-ch breakout (`0x40`) | GPIO 8/9, 3.3V VCC | TBD | `v6.3.0-esp` |
| `wonk-e-32s` | ESP-32S | Direct 38-pin expansion shield (`ESP32Servo`) | GPIO 13, 14, 27, 26, 25, 33 | TBD | `v6.3.0-32s` |

```[cite: 3, 4, 6]

### `shared/wonk_e_core/wonk_e_core.h`

```cpp
#pragma once
#include <stdint.h>

#define WONK_E_FW_VERSION "6.3"

// Standard 50 Hz 12-bit PCA9685 tick bounds
static const uint16_t WONK_E_TICK_MIN = 125;
static const uint16_t WONK_E_TICK_MAX = 500;

// Dual-eye channel map (Ch 3 intentionally skipped)
static const uint8_t WONK_E_CH_RIGHT_LID   = 0;
static const uint8_t WONK_E_CH_RIGHT_VERT  = 1;
static const uint8_t WONK_E_CH_RIGHT_HORIZ = 2;
static const uint8_t WONK_E_CH_LEFT_LID    = 4;
static const uint8_t WONK_E_CH_LEFT_VERT   = 5;
static const uint8_t WONK_E_CH_LEFT_HORIZ  = 6;
```[cite: 3, 4, 6, 7]

---

## 3. Add Rig `platformio.ini` Files (Shared Header Wiring)

Point each rig's `platformio.ini` back to `shared/wonk_e_core` and keep `lib_deps` scoped to that rig's hardware[cite: 3, 4, 6]:

* **`rigs/uno/platformio.ini`**, **`rigs/nano/platformio.ini`**, **`rigs/esp/platformio.ini`** (PCA9685 / Adafruit shield rigs): add `-I../../../shared/wonk_e_core` and `-DWONK_E_RIG_ID=\"<rig>\"` to `build_flags`, with `adafruit/Adafruit PWM Servo Driver Library` in `lib_deps`[cite: 3, 4].
* **`rigs/wonk-e-32s/platformio.ini`** (direct 38-pin GPIO rig): keep `wonk-e-32s_calibrate` and `wonk-e-32s_main` with `madhephaestus/ESP32Servo` and add `-I../../../shared/wonk_e_core` to `build_flags`[cite: 6].

---

## 4. Drop In Your Code & Commit

1. Copy your existing source files into each rig's `include/`, `src/main/main.cpp`, and `src/calibrate/calibrate.cpp`—**do not copy `.pio/`**[cite: 3, 4, 6].
2. Commit and push from the monorepo root:
   ```bash
   git status
   git add .
   git commit -m "Scaffold Wonk-E monorepo folders, FLEET.md, and shared core"
   git push
   ```[cite: 3, 4]

Would you like the starter `platformio.ini` files for `rigs/uno`, `rigs/nano`, and `rigs/esp` next so you can paste them straight in?
