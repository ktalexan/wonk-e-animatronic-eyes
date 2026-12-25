<h1 align="center">👁️ Wonk-E Animatronic Eyes</h1>
<div align="center">

<h3>🤖 Dual-Eye Animatronic Firmware & Multi-Board PlatformIO Monorepo</h3>

**👤 Kostas Alexandridis, PhD, GISP** | *Firmware v6.3.0, December 2026*

[![Repo](https://img.shields.io/badge/GitHub-ktalexan%2Fwonk--e--animatronic--eyes-navy?style=plastic&logo=github&labelColor=black)](https://github.com/ktalexan/wonk-e-animatronic-eyes)
[![GitHub License](https://img.shields.io/github/license/ktalexan/wonk-e-animatronic-eyes?style=plastic&color=brightgreen&labelColor=black)](LICENSE)
[![Firmware](https://img.shields.io/static/v1?style=plastic&label=firmware&message=v6.3.0&color=blue&labelColor=black)](#command-reference-v630)
[![Build](https://img.shields.io/static/v1?style=plastic&label=build&message=PlatformIO&color=orange&logo=platformio&labelColor=black)](#platformio-rigs-rigs)
[![Language](https://img.shields.io/static/v1?style=plastic&label=language&message=C%2B%2B&logo=cplusplus&color=purple&labelColor=black)](#shared-core-sharedwonk_e_core)

</div>

---

## 📋 Wonk-E Project Overview

**Description**: Monorepo for Wonk-E animatronic eyes firmware (**v6.3.0**), shared headers, per-rig calibration tables, and PlatformIO projects across multiple microcontrollers and servo drivers.

**Keywords**: `animatronic-eyes`, `platformio`, `monorepo`, `arduino`, `esp32`, `esp32-s3`, `pca9685`, `servo-control`, `robotics`, `wonk-e`

**Repository Type**: Public Git Monorepo (single Git root; no nested `.git` folders inside `rigs/`)

## 📁 Folder Structure

- 📄 [**.gitignore**](.gitignore) → [Root Configuration](#root-configuration-files) (excludes `.pio/`, local `*.code-workspace`, OS caches)
- 📄 [**LICENSE**](LICENSE) → MIT License
- 📋 [**FLEET.md**](FLEET.md) → [Fleet Registry](#fleet-registry-fleetmd) (`rig_id`, board, driver, COM/USB port, Git tag)
- 🧩 [**shared**](shared/) → [Shared Core](#shared-core-sharedwonk_e_core)
  - 📄 [**wonk_e_core.h**](shared/wonk_e_core/wonk_e_core.h): Shared `FW_VERSION`, PCA9685 address, tick bounds, channel map, and enums
- 🔧 [**rigs**](rigs/) → [PlatformIO Rigs](#platformio-rigs-rigs)
  - 🛠️ [**uno**](rigs/uno/): Arduino Uno + Adafruit 16-Channel PWM/Servo Shield (`0x40`)
  - 🛠️ [**nano**](rigs/nano/): Arduino Nano v3.0 + off-board PCA9685 breakout (`0x40`)
  - 🛠️ [**esp**](rigs/esp/): ESP32-S3 N16R8 + off-board PCA9685 breakout (`0x40`, GPIO `8`/`9`)
  - 🛠️ [**32s**](rigs/32s/): ESP-32S 38-pin direct GPIO (`ESP32Servo`, pins `13, 14, 27, 26, 25, 33`)

## 🚀 Getting Started

1. Clone `https://github.com/ktalexan/wonk-e-animatronic-eyes.git` into `Documents/GitHub/wonk-e-animatronic-eyes`.
2. Open the repo in **VS Code Project Manager** (`Wonk-E Monorepo`) and **GitKraken Desktop**.
3. Build or upload a specific rig from the monorepo root with PlatformIO:
   - `pio run -d rigs/uno -e uno_main` / `uno_calibrate`
   - `pio run -d rigs/nano -e nano_main` / `nano_calibrate`
   - `pio run -d rigs/esp -e esp32s3_main` / `esp32s3_calibrate`
   - `pio run -d rigs/32s -e 32s_calibrate` / `32s_main`

## Root Configuration Files

- `.gitignore`, `README.md`, `FLEET.md`, and `LICENSE` live at the repository root outside PlatformIO.

## Fleet Registry (`FLEET.md`)

Tracks each rig's `rig_id`, controller, shield/driver, I2C or GPIO pins, logic/servo power rails, serial port, and Git tag (`v6.3.0-uno`, `v6.3.0-nano`, `v6.3.0-esp`, `v6.3.0-32s`).

## Shared Core (`shared/wonk_e_core`)

- `wonk_e_core.h` is referenced via `-I../../../shared/wonk_e_core` in each rig's `platformio.ini` so shared constants and firmware version metadata stay in one place.
- Each rig keeps its own mechanical limits and pin definitions inside `include/calibration_<rig>.h`, and splits firmware into `src/main/main.cpp` and `src/calibrate/calibrate.cpp` via `build_src_filter` (do not leave a root `src/main.cpp` in `src/`).

## PlatformIO Rigs (`rigs/`)

### `rigs/uno` (Adafruit Shield)

Baseline dual-eye build on Arduino Uno + Adafruit 16-Channel PWM/Servo Shield (`0x40`), I2C `A4`/`A5`, channels `{0, 1, 2, 4, 5, 6}`, `5V` logic.

### `rigs/nano` (PCA9685)

Arduino Nano v3.0 (`nanoatmega328new`) + off-board PCA9685 breakout (`0x40`), I2C `A4`/`A5`, `5V` logic.

### `rigs/esp` (ESP32-S3 + PCA9685)

ESP32-S3 N16R8 (`esp32-s3-devkitc-1`, pinned to `espressif32 @ 6.9.0`, 16 MB flash, `qio_opi`, PSRAM + USB CDC) + off-board PCA9685 breakout (`0x40`), `Wire.begin(8, 9)`, `3.3V` logic.

### `rigs/32s` (Direct 38-Pin Shield)

ESP-32S (`esp32dev`) direct GPIO (`13, 14, 27, 26, 25, 33`) using `ESP32Servo` (no PCA9685) with `32s_calibrate` and `32s_main` environments.

## Power & I2C Safety Notes

- Power the 6 MG90S servos from an external **5V 3A+** supply with a shared `GND` to the controller; do not power six servos over USB.
- Match PCA9685 logic `VCC` to the MCU (`5V` on Uno/Nano, `3.3V` on ESP32-S3).
- On `32s`, verify the expansion shield servo-rail jumper is set to **5V**.

## Command Reference (v6.3.0)

Serial at `115200` baud (`LF`, `send_on_enter`), `[Wonk-E]` narration prefix when `describe` is on:

- **Diagnostics & Info:** `version`, `help`, `status`, `limits`, `describe [on|off]`
- **Motion & Modes:** `center`, `relax`, `wake`, `scan`, `glance`, `auto`, `sleep`, `squint`, `sideeye [left|right]`, `surprised`, `drowsy`, `roll`
- **Eyelids & Gaze:** `blink`, `doubleblink`, `slowblink`, `wink left`, `wink right`, `look <h> <v>`, `left`, `right`, `up`, `down`
