/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-32s (ESP-32S 38-Pin Shield, Direct GPIO via ESP32Servo)
 * Version:     v6.3.0
 * File:        rigs/32s/src/calibrate/calibrate.cpp
 * Description: Interactive per-GPIO calibration & dump tool for Wonk-E 32S.
 */
#include <Arduino.h>
#include <ESP32Servo.h>
#include "wonk_e_core.h"
#include "calibration_32s.h"

Servo servos32s[6];
uint8_t activeIdx = 0;
int angles[6] = {90, 90, 90, 90, 90, 90};

static void writeIdx(uint8_t idx, int angle)
{
  angle = constrain(angle, 0, 180);
  angles[idx] = angle;
  servos32s[idx].write(angle);
}

void setup()
{
  Serial.begin(115200);
  delay(400);

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  for (uint8_t i = 0; i < 6; i++)
  {
    servos32s[i].setPeriodHertz(50);
    servos32s[i].attach(RIG_EYE_SERVOS_32S[i].gpioPin, 500, 2500);
    angles[i] = RIG_EYE_SERVOS_32S[i].center;
    writeIdx(i, angles[i]);
  }
  Serial.printf("32s calibrate v%s: c0..c5 | 0..180 | 90all | dump\n", wonk_e_core::FW_VERSION);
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
      writeIdx(i, RIG_EYE_SERVOS_32S[i].center);
  }
  else if (line.equalsIgnoreCase("dump"))
  {
    for (uint8_t i = 0; i < 6; i++)
    {
      Serial.printf("gpio=%u angle=%d\n", RIG_EYE_SERVOS_32S[i].gpioPin, angles[i]);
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
