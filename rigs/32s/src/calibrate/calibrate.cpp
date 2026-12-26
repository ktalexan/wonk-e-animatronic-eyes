// Wonk-E 32S Calibration Firmware (v6.3.0)
// Serial commands:
//   90all        -> move all channels to 90 deg
//   mid          -> move all channels to calibrated mid_deg
//   c0..c5       -> select active channel
//   0..180       -> set active channel angle (clamped to safe bounds)
//   sweep        -> gentle test sweep on active channel
//   dump         -> print calibrated table + current angles + C++ struct

#include <Arduino.h>
#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace
{

  struct ServoCal
  {
    uint8_t ch;
    uint8_t gpio;
    const char *name;
    uint8_t min_deg; // mechanical low endpoint (closed / down / left)
    uint8_t mid_deg; // calibrated neutral / center
    uint8_t max_deg; // mechanical high endpoint (open / up / right)
    bool inverted;   // true if physical travel runs high-to-low
    uint16_t min_us;
    uint16_t max_us;
  };

  constexpr uint8_t kServoCount = 6;
  constexpr uint32_t kServoFreqHz = 50;
  constexpr uint8_t kServoResBits = 16;

  ServoCal g_cal[kServoCount] = {
      {0, 13, "right_eyelid", 45, 80, 115, false, 500, 2500},
      {1, 14, "vertical_right", 120, 85, 50, true, 500, 2500},
      {2, 27, "horizontal_right", 120, 85, 50, true, 500, 2500},
      {3, 26, "left_eyelid", 105, 70, 35, true, 500, 2500},
      {4, 25, "vertical_left", 50, 85, 120, false, 500, 2500},
      {5, 33, "horizontal_left", 120, 80, 50, true, 500, 2500},
  };

  uint8_t g_current_deg[kServoCount] = {80, 85, 85, 70, 85, 80};
  uint8_t g_active_ch = 0;
  String g_line;

  uint8_t clampAngle(const ServoCal &cal, int deg)
  {
    const int lo = std::min<int>(cal.min_deg, cal.max_deg);
    const int hi = std::max<int>(cal.min_deg, cal.max_deg);
    if (deg < lo)
      return static_cast<uint8_t>(lo);
    if (deg > hi)
      return static_cast<uint8_t>(hi);
    return static_cast<uint8_t>(deg);
  }

  uint32_t angleToDuty(const ServoCal &cal, uint8_t deg)
  {
    const float norm = static_cast<float>(deg) / 180.0f;
    const float pulse_us = cal.min_us + (cal.max_us - cal.min_us) * norm;
    const float period_us = 1000000.0f / static_cast<float>(kServoFreqHz);
    const uint32_t max_duty = (1UL << kServoResBits) - 1UL;
    return static_cast<uint32_t>((pulse_us / period_us) * max_duty + 0.5f);
  }

  void writeServo(uint8_t ch, int deg)
  {
    if (ch >= kServoCount)
      return;
    const uint8_t safe_deg = clampAngle(g_cal[ch], deg);
    g_current_deg[ch] = safe_deg;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcWrite(g_cal[ch].gpio, angleToDuty(g_cal[ch], safe_deg));
#else
    ledcWrite(ch, angleToDuty(g_cal[ch], safe_deg));
#endif
  }

  void attachAllServos()
  {
    for (uint8_t i = 0; i < kServoCount; ++i)
    {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
      ledcAttach(g_cal[i].gpio, kServoFreqHz, kServoResBits);
#else
      ledcSetup(i, kServoFreqHz, kServoResBits);
      ledcAttachPin(g_cal[i].gpio, i);
#endif
    }
  }

  void printDump()
  {
    Serial.println(F("\n--- Wonk-E 32S Calibration Dump ---"));
    for (uint8_t i = 0; i < kServoCount; ++i)
    {
      const ServoCal &c = g_cal[i];
      Serial.printf("ch=%u gpio=%u (%s) min=%u mid=%u max=%u inv=%d cur=%u\n",
                    c.ch, c.gpio, c.name, c.min_deg, c.mid_deg, c.max_deg,
                    c.inverted ? 1 : 0, g_current_deg[i]);
    }
    Serial.println(F("-----------------------------------\n"));
  }

  void handleCommand(String cmd)
  {
    cmd.trim();
    cmd.toLowerCase();
    if (cmd.length() == 0)
      return;

    if (cmd == "90all")
    {
      for (uint8_t i = 0; i < kServoCount; ++i)
        writeServo(i, 90);
      Serial.println(F("OK: all servos -> 90 deg"));
      return;
    }

    if (cmd == "mid")
    {
      for (uint8_t i = 0; i < kServoCount; ++i)
        writeServo(i, g_cal[i].mid_deg);
      Serial.println(F("OK: all servos -> calibrated mid"));
      return;
    }

    if (cmd == "dump")
    {
      printDump();
      return;
    }

    if (cmd == "sweep")
    {
      const ServoCal &c = g_cal[g_active_ch];
      Serial.printf("Sweeping c%u (%s)...\n", c.ch, c.name);
      for (int step = 0; step <= 10; ++step)
      {
        float t = step / 10.0f;
        int deg = static_cast<int>(c.min_deg + (c.max_deg - c.min_deg) * t);
        writeServo(g_active_ch, deg);
        delay(120);
      }
      writeServo(g_active_ch, c.mid_deg);
      Serial.println(F("Sweep done."));
      return;
    }

    if (cmd.length() == 2 && cmd[0] == 'c' && isDigit(cmd[1]))
    {
      uint8_t ch = static_cast<uint8_t>(cmd[1] - '0');
      if (ch < kServoCount)
      {
        g_active_ch = ch;
        Serial.printf("Active channel: c%u (gpio %u, %s)\n",
                      g_cal[ch].ch, g_cal[ch].gpio, g_cal[ch].name);
      }
      else
      {
        Serial.println(F("ERR: channel must be c0..c5"));
      }
      return;
    }

    // Numeric angle for active channel
    bool all_digits = true;
    for (size_t i = 0; i < cmd.length(); ++i)
    {
      if (!isDigit(cmd[i]))
      {
        all_digits = false;
        break;
      }
    }
    if (all_digits)
    {
      int deg = cmd.toInt();
      writeServo(g_active_ch, deg);
      Serial.printf("c%u -> %u deg\n", g_active_ch, g_current_deg[g_active_ch]);
      return;
    }

    Serial.printf("ERR: unknown command '%s'\n", cmd.c_str());
  }

} // namespace

void setup()
{
  Serial.begin(115200);
  delay(300);

  attachAllServos();
  for (uint8_t i = 0; i < kServoCount; ++i)
  {
    writeServo(i, g_cal[i].mid_deg);
  }

  Serial.println(F("Wonk-E 32S calibrate v6.3.0 ready (115200)."));
  Serial.println(F("Commands: 90all, mid, c0..c5, <0..180>, sweep, dump"));
}

void loop()
{
  while (Serial.available() > 0)
  {
    char ch = static_cast<char>(Serial.read());
    if (ch == '\n' || ch == '\r')
    {
      if (g_line.length() > 0)
      {
        handleCommand(g_line);
        g_line = "";
      }
    }
    else
    {
      g_line += ch;
    }
  }
}