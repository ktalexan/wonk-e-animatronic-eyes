/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-esp (ESP32-S3 N16R8 + PCA9685 @ 0x40, I2C GPIO 8/9)
 * Version:     v6.3.0
 * File:        rigs/esp/include/calibration_esp.h
 * Description: Per-rig I2C pins, servo travel limits, centers, and lid targets.
 */
#pragma once
#include <stdint.h>
#include "wonk_e_core.h"

// ESP32-S3 N16R8 I2C bus pins (PCA9685 logic VCC = 3.3V, servo rail = external 5V)
constexpr int ESP_I2C_SDA = 8;
constexpr int ESP_I2C_SCL = 9;

struct RigServoLimits
{
    uint8_t channel;
    int minSafe;
    int center;
    int maxSafe;
};

constexpr int RIG_LID_OPEN = 115;
constexpr int RIG_LID_CLOSED = 55;
constexpr int RIG_LID_SLEEP_CLOSED = 48;

constexpr RigServoLimits RIG_EYE_SERVOS[6] = {
    {wonk_e_core::CH_RIGHT_LID, 48, 90, 115},   // Ch 0: Right eyelid
    {wonk_e_core::CH_RIGHT_VERT, 60, 90, 120},  // Ch 1: Right vertical
    {wonk_e_core::CH_RIGHT_HORIZ, 60, 90, 120}, // Ch 2: Right horizontal
    {wonk_e_core::CH_LEFT_LID, 60, 90, 127},    // Ch 4: Left eyelid
    {wonk_e_core::CH_LEFT_VERT, 45, 75, 105},   // Ch 5: Left vertical
    {wonk_e_core::CH_LEFT_HORIZ, 65, 90, 115},  // Ch 6: Left horizontal
};
