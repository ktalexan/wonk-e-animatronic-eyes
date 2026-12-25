/**
 * Project:     Wonk-E Animatronic Eyes (ktalexan/wonk-e-animatronic-eyes)
 * Rig:         wonk-e-esp (ESP32-S3 N16R8 + PCA9685 @ 0x40, I2C GPIO 8/9)
 * Version:     v6.3.0
 * File:        rigs/esp/src/main/main.cpp
 * Description: Main motion firmware for Wonk-E ESP32-S3 with off-board PCA9685.
 */
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include "wonk_e_core.h"
#include "calibration_esp.h"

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
  randomSeed(esp_random()); // Hardware RNG seed on ESP32-S3
  Wire.begin(ESP_I2C_SDA, ESP_I2C_SCL);
  pwm.begin();
  pwm.setPWMFreq(50);
  delay(20);

  for (uint8_t i = 0; i < 6; i++)
    writeRigServo(i, RIG_EYE_SERVOS[i].center);
  Serial.printf("Wonk-E [esp] v%s main ready.\n", wonk_e_core::FW_VERSION);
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
    Serial.printf("rig=esp fw=%s\n", wonk_e_core::FW_VERSION);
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
