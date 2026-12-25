/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-uno (Arduino Uno + Adafruit 16-Ch Shield @ 0x40)
 * Version:     v6.3.0
 * File:        rigs/uno/include/calibration_uno.h
 * Description: Per-rig servo travel limits, centers, and eyelid angle targets.
 */
#pragma once
#include <stdint.h>
#include "wonk_e_core.h"

struct RigServoLimits
{
    uint8_t channel; // PCA9685 shield channel (0, 1, 2, 4, 5, 6)
    int minSafe;     // Lower mechanical clamp (deg)
    int center;      // Neutral/reference angle (deg)
    int maxSafe;     // Upper mechanical clamp (deg)
};

// Eyelid open/closed angle targets (tune after running uno_calibrate dump)
constexpr int RIG_LID_OPEN = 115;
constexpr int RIG_LID_CLOSED = 55;
constexpr int RIG_LID_SLEEP_CLOSED = 48;

// Order: Right Lid, Right Vert, Right Horiz, Left Lid, Left Vert, Left Horiz
constexpr RigServoLimits RIG_EYE_SERVOS[6] = {
    {wonk_e_core::CH_RIGHT_LID, 48, 90, 115},   // Ch 0: Right eyelid
    {wonk_e_core::CH_RIGHT_VERT, 60, 90, 120},  // Ch 1: Right vertical
    {wonk_e_core::CH_RIGHT_HORIZ, 60, 90, 120}, // Ch 2: Right horizontal
    {wonk_e_core::CH_LEFT_LID, 60, 90, 127},    // Ch 4: Left eyelid
    {wonk_e_core::CH_LEFT_VERT, 45, 75, 105},   // Ch 5: Left vertical (reversed vs Ch 1)
    {wonk_e_core::CH_LEFT_HORIZ, 65, 90, 115},  // Ch 6: Left horizontal
};