/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-32s (ESP-32S 38-Pin Shield, Direct GPIO via ESP32Servo)
 * Version:     v6.3.0
 * File:        rigs/32s/src/main/main.cpp
 * Description: Main motion firmware for Wonk-E 32S without PCA9685.
 */
#include <Arduino.h>
#include <ESP32Servo.h>
#include "wonk_e_core.h"
#include "calibration_32s.h"

Servo servos32s[6];

static void writeRigServo(uint8_t idx, int angle)
{
  const Rig32sServoLimits &lim = RIG_EYE_SERVOS_32S[idx];
  int safeAngle = constrain(angle, lim.minSafe, lim.maxSafe);
  servos32s[idx].write(safeAngle);
}

void setup()
{
  Serial.begin(115200);
  delay(300);

  // Reserve LEDC timers for 6 direct-GPIO 50 Hz servos
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  for (uint8_t i = 0; i < 6; i++)
  {
    servos32s[i].setPeriodHertz(50);
    servos32s[i].attach(RIG_EYE_SERVOS_32S[i].gpioPin, 500, 2500);
    writeRigServo(i, RIG_EYE_SERVOS_32S[i].center);
  }
  Serial.printf("Wonk-E [32s] v%s main ready.\n", wonk_e_core::FW_VERSION);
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
    Serial.printf("rig=32s fw=%s\n", wonk_e_core::FW_VERSION);
  }
  else if (cmd == "center")
  {
    for (uint8_t i = 0; i < 6; i++)
      writeRigServo(i, RIG_EYE_SERVOS_32S[i].center);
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
