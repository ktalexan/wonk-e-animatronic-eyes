/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-32s (ESP-32S 38-Pin Shield, Direct GPIO via ESP32Servo)
 * Version:     v6.3.0
 * File:        rigs/32s/include/calibration_32s.h
 * Description: Direct GPIO pin map (avoids 34-39, 6-11, strapping pins) & limits.
 */
#pragma once
#include <stdint.h>
#include "wonk_e_core.h"

struct Rig32sServoLimits
{
    uint8_t gpioPin;   // ESP-32S PWM signal pin
    uint8_t logicalCh; // Logical Wonk-E channel ID for docs/logging
    int minSafe;
    int center;
    int maxSafe;
};

constexpr int RIG_LID_OPEN = 115;
constexpr int RIG_LID_CLOSED = 55;
constexpr int RIG_LID_SLEEP_CLOSED = 48;

constexpr Rig32sServoLimits RIG_EYE_SERVOS_32S[6] = {
    {13, wonk_e_core::CH_RIGHT_LID, 48, 90, 115},   // GPIO 13: Right eyelid
    {14, wonk_e_core::CH_RIGHT_VERT, 60, 90, 120},  // GPIO 14: Right vertical
    {27, wonk_e_core::CH_RIGHT_HORIZ, 60, 90, 120}, // GPIO 27: Right horizontal
    {26, wonk_e_core::CH_LEFT_LID, 60, 90, 127},    // GPIO 26: Left eyelid
    {25, wonk_e_core::CH_LEFT_VERT, 45, 75, 105},   // GPIO 25: Left vertical
    {33, wonk_e_core::CH_LEFT_HORIZ, 65, 90, 115},  // GPIO 33: Left horizontal
};
