/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-uno (Arduino Uno + Adafruit 16-Ch Shield @ 0x40)
 * Version:     v6.3.0
 * File:        rigs/uno/src/main/main.cpp
 * Description: Main motion firmware for Wonk-E Uno using shared core constants.
 */
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include "wonk_e_core.h"
#include "calibration_uno.h"

Adafruit_PWMServoDriver pwm(wonk_e_core::PCA9685_DEFAULT_ADDR);

// Convert 0..180 deg into 50 Hz PCA9685 tick counts
static uint16_t angleToTicks(int angle)
{
  angle = constrain(angle, 0, 180);
  return (uint16_t)map(angle, 0, 180, wonk_e_core::TICK_MIN, wonk_e_core::TICK_MAX);
}

// Clamp servo output to the rig's calibrated safe range before writing
static void writeRigServo(uint8_t idx, int angle)
{
  const RigServoLimits &lim = RIG_EYE_SERVOS[idx];
  int safeAngle = constrain(angle, lim.minSafe, lim.maxSafe);
  pwm.setPWM(lim.channel, 0, angleToTicks(safeAngle));
}

void setup()
{
  Serial.begin(115200);
  delay(300);
  Wire.begin(); // Uno I2C: SDA=A4, SCL=A5 (via shield)
  pwm.begin();
  pwm.setPWMFreq(50);
  delay(20);

  for (uint8_t i = 0; i < 6; i++)
  {
    writeRigServo(i, RIG_EYE_SERVOS[i].center);
  }
  Serial.print(F("Wonk-E [uno] v"));
  Serial.print(wonk_e_core::FW_VERSION);
  Serial.println(F(" main ready."));
}

void loop()
{
  if (Serial.available() == 0)
    return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toLowerCase();

  if (cmd == "version")
  {
    Serial.print(F("rig=uno fw="));
    Serial.println(wonk_e_core::FW_VERSION);
  }
  else if (cmd == "center")
  {
    for (uint8_t i = 0; i < 6; i++)
      writeRigServo(i, RIG_EYE_SERVOS[i].center);
    Serial.println(F("Centered."));
  }
  else if (cmd == "sleep")
  {
    writeRigServo(0, RIG_LID_SLEEP_CLOSED);
    writeRigServo(3, RIG_LID_SLEEP_CLOSED);
    Serial.println(F("Sleep lids."));
  }
  else if (cmd == "open")
  {
    writeRigServo(0, RIG_LID_OPEN);
    writeRigServo(3, RIG_LID_OPEN);
    Serial.println(F("Open lids."));
  }
}
