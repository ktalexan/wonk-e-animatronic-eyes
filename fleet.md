# Wonk-E Fleet Registry

Firmware baseline: **v6.3.0** (`shared/wonk_e_core/wonk_e_core.h`, Serial `115200` baud, `LF` line endings, `version` command supported on all rigs).

| Rig ID | Folder | Board / MCU | Servo Driver / Bus | I2C / GPIO Pins | Logic VCC | Servo Rail | Serial / COM | Git Tag |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `uno` | `rigs/uno` | Arduino Uno | Adafruit 16-Ch Shield (`0x40`) | I2C `A4` / `A5` (shield) | 5V | External 5V 3A+ | Verify in Device Mgr | `v6.3.0-uno` |
| `nano` | `rigs/nano` | Arduino Nano v3.0 (`nanoatmega328new`) | PCA9685 breakout (`0x40`) | I2C `A4` / `A5` | 5V | External 5V 3A+ | Verify in Device Mgr | `v6.3.0-nano` |
| `esp` | `rigs/esp` | ESP32-S3 N16R8 (`esp32-s3-devkitc-1`) | PCA9685 breakout (`0x40`) | I2C `GPIO 8` / `GPIO 9` | 3.3V | External 5V 3A+ | USB CDC / COM | `v6.3.0-esp` |
| `32s` | `rigs/32s` | ESP-32S 38-Pin (`esp32dev`) | Direct GPIO (`ESP32Servo`) | `13, 14, 27, 26, 25, 33` | 3.3V (5V shield rail) | External 5V 3A+ | USB / COM | `v6.3.0-32s` |

## Release & Verification Notes

* **Tagging:** `git tag -a v6.3.0-<rig> -m "Wonk-E <rig> v6.3.0"` after confirming `main` and `calibrate` builds succeed.
* **Runtime check:** Open Serial Monitor at `115200` baud (`LF`) and send `version` to verify `rig=<id> fw=6.3.0`.
