#pragma once

#include <Arduino.h>

namespace wonk_e_core
{

    constexpr const char *FW_VERSION = "6.3.0";
    constexpr uint8_t PCA9685_DEFAULT_ADDR = 0x40;

    // 50 Hz 12-bit PWM pulse tick bounds
    constexpr uint16_t TICK_MIN = 125;
    constexpr uint16_t TICK_MAX = 500;

    // Channel map (Ch 0-2 Right/Left per rig calibration, Ch 3 skipped)
    constexpr uint8_t CH_RIGHT_LID = 0;
    constexpr uint8_t CH_RIGHT_VERT = 1;
    constexpr uint8_t CH_RIGHT_HORIZ = 2;
    constexpr uint8_t CH_LEFT_LID = 4;
    constexpr uint8_t CH_LEFT_VERT = 5;
    constexpr uint8_t CH_LEFT_HORIZ = 6;

    enum MotionMode : uint8_t
    {
        MODE_AUTO_GAZE,
        MODE_CENTER_HOLD,
        MODE_SLEEP,
        MODE_SQUINT,
        MODE_SURPRISED,
        MODE_DROWSY,
        MODE_MANUAL_HOLD
    };

    enum LidAction : uint8_t
    {
        LID_IDLE,
        LID_BLINK,
        LID_SLOW_BLINK,
        LID_WINK_LEFT,
        LID_WINK_RIGHT
    };

    inline void printRigVersion(const char *rigId)
    {
        Serial.print(F("Wonk-E Animatronic Eyes v"));
        Serial.print(FW_VERSION);
        Serial.print(F(" (rig:"));
        Serial.print(rigId);
        Serial.println(F(")"));
    }

} // namespace wonk_e_core
