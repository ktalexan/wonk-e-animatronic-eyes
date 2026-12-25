/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-uno (Arduino Uno + Adafruit 16-Ch Shield @ 0x40)
 * Version:     v6.3.0
 * File:        rigs/uno/src/calibrate/calibrate.cpp
 * Description: Interactive per-channel angle & dump calibration tool for Wonk-E Uno.
 */
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include "wonk_e_core.h"
#include "calibration_uno.h"

Adafruit_PWMServoDriver pwm(wonk_e_core::PCA9685_DEFAULT_ADDR);
uint8_t activeIdx = 0;
int angles[6] = {90, 90, 90, 90, 90, 90};

static void writeIdx(uint8_t idx, int angle)
{
  angle = constrain(angle, 0, 180);
  angles[idx] = angle;
  uint16_t ticks = (uint16_t)map(angle, 0, 180, wonk_e_core::TICK_MIN, wonk_e_core::TICK_MAX);
  pwm.setPWM(RIG_EYE_SERVOS[idx].channel, 0, ticks);
}

void setup()
{
  Serial.begin(115200);
  delay(400);
  Wire.begin();
  pwm.begin();
  pwm.setPWMFreq(50);

  for (uint8_t i = 0; i < 6; i++)
  {
    angles[i] = RIG_EYE_SERVOS[i].center;
    writeIdx(i, angles[i]);
  }
  Serial.print(F("uno calibrate v"));
  Serial.print(wonk_e_core::FW_VERSION);
  Serial.println(F(": c0..c5 | 0..180 | 90all | dump"));
}

void loop()
{
  if (Serial.available() == 0)
    return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0)
    return;

  if (line.equalsIgnoreCase("90all"))
  {
    for (uint8_t i = 0; i < 6; i++)
      writeIdx(i, RIG_EYE_SERVOS[i].center);
  }
  else if (line.equalsIgnoreCase("dump"))
  {
    for (uint8_t i = 0; i < 6; i++)
    {
      Serial.print(F("ch="));
      Serial.print(RIG_EYE_SERVOS[i].channel);
      Serial.print(F(" angle="));
      Serial.println(angles[i]);
    }
  }
  else if ((line[0] == 'c' || line[0] == 'C') && line.length() > 1)
  {
    int idx = line.substring(1).toInt();
    if (idx >= 0 && idx < 6)
      activeIdx = (uint8_t)idx;
  }
  else
  {
    int angle = line.toInt();
    if (angle >= 0 && angle <= 180)
      writeIdx(activeIdx, angle);
  }
}
