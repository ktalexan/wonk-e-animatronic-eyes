/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-nano (Arduino Nano v3.0 + PCA9685 @ 0x40, I2C A4/A5)
 * Version:     v6.3.0
 * File:        rigs/nano/src/main/main.cpp
 * Description: Main motion firmware for Wonk-E Nano with off-board PCA9685.
 */
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include "wonk_e_core.h"
#include "calibration_nano.h"

Adafruit_PWMServoDriver pwm(wonk_e_core::PCA9685_DEFAULT_ADDR);

static void writeRigServo(uint8_t idx, int angle)
{
  const RigServoLimits &lim = RIG_EYE_SERVOS[idx];
  int safeAngle = constrain(angle, lim.minSafe, lim.maxSafe);
  uint16_t ticks = (uint16_t)map(safeAngle, 0, 180, wonk_e_core::TICK_MIN, wonk_e_core::TICK_MAX);
  pwm.setPWM(lim.channel, 0, ticks);
}

void setup()
{
  Serial.begin(115200);
  delay(300);
  Wire.begin(); // Nano I2C: SDA=A4, SCL=A5, VCC=5V
  pwm.begin();
  pwm.setPWMFreq(50);
  delay(20);

  for (uint8_t i = 0; i < 6; i++)
    writeRigServo(i, RIG_EYE_SERVOS[i].center);
  Serial.print(F("Wonk-E [nano] v"));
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
    Serial.print(F("rig=nano fw="));
    Serial.println(wonk_e_core::FW_VERSION);
  }
  else if (cmd == "center")
  {
    for (uint8_t i = 0; i < 6; i++)
      writeRigServo(i, RIG_EYE_SERVOS[i].center);
  }
  else if (cmd == "sleep")
  {
    writeRigServo(0, RIG_LID_SLEEP_CLOSED);
    writeRigServo(3, RIG_LID_SLEEP_CLOSED);
  }
  else if (cmd == "open")
  {
    writeRigServo(0, RIG_LID_OPEN);
    writeRigServo(3, RIG_LID_OPEN);
  }
}
