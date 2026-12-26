// Wonk-E — Double-Eye Animatronic Motion Sketch — Version 7.2 (ESP-32S LEDC + Multi-SSID WebServer)
// Rig: 32s | Hardware: ESP-32S + 6x MG90S on GPIOs 13, 14, 27, 26, 25, 33

#include <Arduino.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

#if defined(WONK_E_ENABLE_WIFI)
#include "wifi_control.h"
#endif

namespace
{

  constexpr const char *FW_VERSION = "7.2";

  struct PendingCmd
  {
    char text[128];
  };

  QueueHandle_t g_cmdQueue = nullptr;
  SemaphoreHandle_t g_reportMutex = nullptr;
  String g_latestStatusReport;
  String g_latestLimitsReport;
  unsigned long g_lastReportBuildMs = 0;

  // 50 Hz servo PWM parameters (16-bit resolution)
  constexpr uint32_t SERVO_FREQ_HZ = 50;
  constexpr uint8_t SERVO_RES_BITS = 16;
  constexpr uint16_t PULSE_MIN_US = 500;
  constexpr uint16_t PULSE_MAX_US = 2500;

  // Calibrated eyelid endpoints for ESP-32S (matches calibration dump)
  // Index 0: Right Lid (GPIO 13) — lower = closed, higher = open
  // Index 3: Left Lid  (GPIO 26) — higher = closed, lower = open
  constexpr int RIGHT_LID_OPEN = 115;
  constexpr int RIGHT_LID_CLOSED = 55;
  constexpr int RIGHT_LID_SLEEP_CLOSED = 45;

  constexpr int LEFT_LID_OPEN = 35;
  constexpr int LEFT_LID_CLOSED = 95;
  constexpr int LEFT_LID_SLEEP_CLOSED = 105;

  // Blink & mood closure factors (0.0 = open, 1.0 = full closed)
  constexpr float BLINK_CLOSE_FACTOR = 0.80f;
  constexpr float SQUINT_CLOSE_FACTOR = 0.50f;
  constexpr float SIDEEYE_CLOSE_FACTOR = 0.58f;
  constexpr float DROWSY_CLOSE_FACTOR = 0.68f;
  constexpr float LID_TRACK_FACTOR = 0.18f;

  // Balanced motion timing & step sizes (between UNO v6.3 and prior 32S v7.1)
  constexpr unsigned long STEP_INTERVAL_MS = 16;
  constexpr int SACCADE_STEP_DEG = 6;
  constexpr int PURSUIT_STEP_DEG = 2;
  constexpr int ROLL_STEP_DEG = 8;
  constexpr int LID_STEP_DEG = 6;
  constexpr int BLINK_STEP_DEG = 8;
  constexpr int SLOW_BLINK_STEP_DEG = 3;
  constexpr unsigned long BLINK_HOLD_MS = 60;
  constexpr unsigned long SLOW_BLINK_HOLD_MS = 140;
  constexpr unsigned long DOUBLE_BLINK_GAP_MS = 120;
  constexpr unsigned long WINK_HOLD_MS = 220;
  constexpr unsigned long SURPRISED_HOLD_MS = 2500;
  constexpr unsigned long ROLL_DURATION_MS = 1400;

  struct ServoCal
  {
    uint8_t channel;
    uint8_t gpio;
    const char *label;
    int minSafe;
    int center;
    int maxSafe;
    bool invertNorm;
    int currentAngle;
    int targetAngle;

    ServoCal()
        : channel(0), gpio(0), label(""), minSafe(0), center(90),
          maxSafe(180), invertNorm(false), currentAngle(90), targetAngle(90) {}

    ServoCal(uint8_t ch, uint8_t pin, const char *lbl, int lo, int ctr, int hi,
             bool inv, int cur, int tgt)
        : channel(ch), gpio(pin), label(lbl), minSafe(lo), center(ctr),
          maxSafe(hi), invertNorm(inv), currentAngle(cur), targetAngle(tgt) {}
  };

  ServoCal eyeServos[6] = {
      ServoCal(0, 13, "R_LID (GPIO 13)", 45, 80, 115, false, 80, 80),
      ServoCal(1, 14, "R_VERT (GPIO 14)", 50, 85, 120, true, 85, 85),
      ServoCal(2, 27, "R_HORIZ (GPIO 27)", 50, 85, 120, true, 85, 85),
      ServoCal(3, 26, "L_LID (GPIO 26)", 35, 70, 105, true, 70, 70),
      ServoCal(4, 25, "L_VERT (GPIO 25)", 50, 85, 120, false, 85, 85),
      ServoCal(5, 33, "L_HORIZ (GPIO 33)", 50, 80, 120, true, 80, 80),
  };

  enum MotionMode
  {
    MODE_AUTO_GAZE,
    MODE_CENTER_HOLD,
    MODE_SLEEP,
    MODE_SQUINT,
    MODE_SIDEEYE,
    MODE_SURPRISED,
    MODE_DROWSY,
    MODE_MANUAL_HOLD
  };

  enum LidAction
  {
    LID_IDLE,
    LID_BLINK,
    LID_SLOW_BLINK,
    LID_WINK_LEFT,
    LID_WINK_RIGHT
  };

  enum SequenceType
  {
    SEQ_NONE,
    SEQ_WAKE,
    SEQ_SCAN
  };

  MotionMode currentMode = MODE_AUTO_GAZE;
  MotionMode modeBeforeRoll = MODE_AUTO_GAZE;
  LidAction currentLidAction = LID_IDLE;
  SequenceType activeSequence = SEQ_NONE;
  uint8_t sequenceStep = 0;
  unsigned long sequenceStepEnd = 0;

  float currentHorizNorm = 0.0f;
  float currentVertNorm = 0.0f;
  int activeEyeStepDeg = SACCADE_STEP_DEG;
  bool squintLookRight = true;
  bool doubleBlinkQueued = false;
  bool rollActive = false;
  bool sleepRelaxEnabled = true;
  bool servosRelaxed = false;
  bool describeEnabled = false;
  bool sleepRelaxLogged = false;

  unsigned long lastStepTime = 0;
  unsigned long nextBehaviorTime = 0;
  unsigned long lidPhaseEndTime = 0;
  unsigned long surprisedEndTime = 0;
  unsigned long rollStartTime = 0;
  uint8_t lidStage = 0;

  uint32_t angleToDuty(int deg)
  {
    const int clamped = std::max(0, std::min(180, deg));
    const float norm = static_cast<float>(clamped) / 180.0f;
    const float pulseUs = PULSE_MIN_US + (PULSE_MAX_US - PULSE_MIN_US) * norm;
    const float periodUs = 1000000.0f / static_cast<float>(SERVO_FREQ_HZ);
    const uint32_t maxDuty = (1UL << SERVO_RES_BITS) - 1UL;
    return static_cast<uint32_t>((pulseUs / periodUs) * maxDuty + 0.5f);
  }

  void ledcWriteChannel(uint8_t idx, uint32_t duty)
  {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcWrite(eyeServos[idx].gpio, duty);
#else
    ledcWrite(eyeServos[idx].channel, duty);
#endif
  }

  void attachServos()
  {
    for (uint8_t i = 0; i < 6; ++i)
    {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
      ledcAttach(eyeServos[i].gpio, SERVO_FREQ_HZ, SERVO_RES_BITS);
#else
      ledcSetup(eyeServos[i].channel, SERVO_FREQ_HZ, SERVO_RES_BITS);
      ledcAttachPin(eyeServos[i].gpio, eyeServos[i].channel);
#endif
    }
  }

  const char *modeToCStr(MotionMode mode)
  {
    switch (mode)
    {
    case MODE_AUTO_GAZE:
      return "AUTO_GAZE";
    case MODE_CENTER_HOLD:
      return "CENTER_HOLD";
    case MODE_SLEEP:
      return "SLEEP";
    case MODE_SQUINT:
      return "SQUINT";
    case MODE_SIDEEYE:
      return "SIDEEYE";
    case MODE_SURPRISED:
      return "SURPRISED";
    case MODE_DROWSY:
      return "DROWSY";
    case MODE_MANUAL_HOLD:
      return "MANUAL_HOLD";
    default:
      return "UNKNOWN";
    }
  }

  const char *lidActionToCStr(LidAction action)
  {
    switch (action)
    {
    case LID_IDLE:
      return "IDLE";
    case LID_BLINK:
      return "BLINK";
    case LID_SLOW_BLINK:
      return "SLOW_BLINK";
    case LID_WINK_LEFT:
      return "WINK_LEFT";
    case LID_WINK_RIGHT:
      return "WINK_RIGHT";
    default:
      return "UNKNOWN";
    }
  }

  void describeLine(const __FlashStringHelper *msg)
  {
    if (!describeEnabled)
      return;
    Serial.print(F("[Wonk-E] "));
    Serial.println(msg);
  }

  void describeGaze(float h, float v)
  {
    if (!describeEnabled)
      return;
    constexpr float thresh = 0.25f;
    const bool horizLeft = (h <= -thresh);
    const bool horizRight = (h >= thresh);
    const bool vertDown = (v <= -thresh);
    const bool vertUp = (v >= thresh);

    Serial.print(F("[Wonk-E] Looking "));
    if (!horizLeft && !horizRight && !vertDown && !vertUp)
    {
      Serial.println(F("straight (center)."));
      return;
    }
    if (vertUp)
    {
      Serial.print(F("up"));
      if (horizLeft)
        Serial.print(F("-left"));
      else if (horizRight)
        Serial.print(F("-right"));
    }
    else if (vertDown)
    {
      Serial.print(F("down"));
      if (horizLeft)
        Serial.print(F("-left"));
      else if (horizRight)
        Serial.print(F("-right"));
    }
    else if (horizLeft)
    {
      Serial.print(F("left"));
    }
    else if (horizRight)
    {
      Serial.print(F("right"));
    }
    if ((horizLeft || horizRight) && !vertUp && !vertDown && fabsf(v) > 0.05f)
    {
      Serial.print(v > 0.0f ? F(", slightly up") : F(", slightly down"));
    }
    Serial.println(F("."));
  }

  void printMenu()
  {
    Serial.println(F("Commands: help | status | limits | relax | describe [on|off] | wake | scan | glance | center | blink | doubleblink | slowblink | wink left | wink right | sleep | squint | sideeye [left|right] | surprised | drowsy | roll | look <h> <v> | left | right | up | down | auto"));
  }

  void printHelp()
  {
    printMenu();
    Serial.println(F("Sticky modes: AUTO_GAZE, CENTER_HOLD, SLEEP, SQUINT, SIDEEYE, DROWSY, MANUAL_HOLD"));
    Serial.println(F("Timed/one-shot: blink, doubleblink, slowblink, wink, roll, scan/glance, wake, SURPRISED (2.5s)"));
  }

  String buildStatusReport()
  {
    const char *relaxStr = servosRelaxed ? "RELAXED" : (sleepRelaxEnabled ? "ARMED" : "OFF");
    char buf[640];
    snprintf(buf, sizeof(buf),
             "--- Wonk-E 32S Status (v%s) ---\n"
             "Mode: %s | LidAction: %s (stage %u) | Relax: %s | Describe: %s\n"
             "Gaze: h=%.2f, v=%.2f | step=%d deg/tick | roll=%s | 2xBlink=%s\n"
             "R_LID (GPIO 13): %d -> %d | L_LID (GPIO 26): %d -> %d\n"
             "Axes cur/tgt: R_V=%d/%d R_H=%d/%d L_V=%d/%d L_H=%d/%d",
             FW_VERSION,
             modeToCStr(currentMode),
             lidActionToCStr(currentLidAction),
             static_cast<unsigned>(lidStage),
             relaxStr,
             describeEnabled ? "ON" : "OFF",
             currentHorizNorm,
             currentVertNorm,
             activeEyeStepDeg,
             rollActive ? "ON" : "OFF",
             doubleBlinkQueued ? "QUEUED" : "NO",
             eyeServos[0].currentAngle, eyeServos[0].targetAngle,
             eyeServos[3].currentAngle, eyeServos[3].targetAngle,
             eyeServos[1].currentAngle, eyeServos[1].targetAngle,
             eyeServos[2].currentAngle, eyeServos[2].targetAngle,
             eyeServos[4].currentAngle, eyeServos[4].targetAngle,
             eyeServos[5].currentAngle, eyeServos[5].targetAngle);
    return String(buf);
  }

  String buildLimitsReport()
  {
    String out;
    out.reserve(512);
    char line[128];
    snprintf(line, sizeof(line), "--- Calibrated Servo Limits (ESP-32S v%s) ---\n", FW_VERSION);
    out += line;
    for (uint8_t i = 0; i < 6; ++i)
    {
      const ServoCal &s = eyeServos[i];
      snprintf(line, sizeof(line), "%s: min=%d ctr=%d max=%d inv=%d cur=%d tgt=%d%s",
               s.label, s.minSafe, s.center, s.maxSafe,
               s.invertNorm ? 1 : 0, s.currentAngle, s.targetAngle,
               (i < 5) ? "\n" : "");
      out += line;
    }
    return out;
  }

  void refreshCachedReports(unsigned long now)
  {
    if (!g_reportMutex)
      return;
    if (now - g_lastReportBuildMs < 250 && g_latestStatusReport.length() > 0)
      return;
    const String st = buildStatusReport();
    const String lm = buildLimitsReport();
    if (xSemaphoreTake(g_reportMutex, pdMS_TO_TICKS(20)) == pdTRUE)
    {
      g_latestStatusReport = st;
      g_latestLimitsReport = lm;
      g_lastReportBuildMs = now;
      xSemaphoreGive(g_reportMutex);
    }
  }

  void printStatus()
  {
    Serial.println(buildStatusReport());
  }

  void printLimits()
  {
    Serial.println(buildLimitsReport());
  }

  bool parseFloatStrict(const String &token, float &outVal)
  {
    if (token.length() == 0)
      return false;
    const char *str = token.c_str();
    char *endPtr = nullptr;
    const double val = strtod(str, &endPtr);
    if (endPtr == str || *endPtr != '\0' || !std::isfinite(val))
      return false;
    outVal = std::max(-1.0f, std::min(1.0f, static_cast<float>(val)));
    return true;
  }

  int getLidAngleAtFactor(int openAngle, int closedAngle, float factor)
  {
    factor = std::max(0.0f, std::min(1.0f, factor));
    return static_cast<int>(std::round(openAngle + (closedAngle - openAngle) * factor));
  }

  int getTrackedOpenAngle(uint8_t idx, int openAngle, int closedAngle)
  {
    const float deltaFactor = -currentVertNorm * LID_TRACK_FACTOR;
    const int rawAngle = static_cast<int>(std::round(openAngle + (closedAngle - openAngle) * deltaFactor));
    return std::max(eyeServos[idx].minSafe, std::min(eyeServos[idx].maxSafe, rawAngle));
  }

  int getBaselineRightLidOpen()
  {
    if (currentMode == MODE_SQUINT)
      return getLidAngleAtFactor(RIGHT_LID_OPEN, RIGHT_LID_CLOSED, SQUINT_CLOSE_FACTOR);
    if (currentMode == MODE_SIDEEYE)
      return getLidAngleAtFactor(RIGHT_LID_OPEN, RIGHT_LID_CLOSED, SIDEEYE_CLOSE_FACTOR);
    if (currentMode == MODE_DROWSY)
      return getLidAngleAtFactor(RIGHT_LID_OPEN, RIGHT_LID_CLOSED, DROWSY_CLOSE_FACTOR);
    if (currentMode == MODE_SURPRISED)
      return RIGHT_LID_OPEN;
    return getTrackedOpenAngle(0, RIGHT_LID_OPEN, RIGHT_LID_CLOSED);
  }

  int getBaselineLeftLidOpen()
  {
    if (currentMode == MODE_SQUINT)
      return getLidAngleAtFactor(LEFT_LID_OPEN, LEFT_LID_CLOSED, SQUINT_CLOSE_FACTOR);
    if (currentMode == MODE_SIDEEYE)
      return getLidAngleAtFactor(LEFT_LID_OPEN, LEFT_LID_CLOSED, SIDEEYE_CLOSE_FACTOR);
    if (currentMode == MODE_DROWSY)
      return getLidAngleAtFactor(LEFT_LID_OPEN, LEFT_LID_CLOSED, DROWSY_CLOSE_FACTOR);
    if (currentMode == MODE_SURPRISED)
      return LEFT_LID_OPEN;
    return getTrackedOpenAngle(3, LEFT_LID_OPEN, LEFT_LID_CLOSED);
  }

  void relaxAllServos()
  {
    for (uint8_t i = 0; i < 6; ++i)
    {
      ledcWriteChannel(i, 0);
    }
    servosRelaxed = true;
    if (!sleepRelaxLogged)
    {
      describeLine(F("Relaxing servos in sleep mode."));
      sleepRelaxLogged = true;
    }
  }

  void reengageAllServos()
  {
    if (!servosRelaxed)
      return;
    for (uint8_t i = 0; i < 6; ++i)
    {
      ledcWriteChannel(i, angleToDuty(eyeServos[i].currentAngle));
    }
    servosRelaxed = false;
    sleepRelaxLogged = false;
  }

  void writeServoCalibrated(uint8_t idx, int angle)
  {
    reengageAllServos();
    const int safeAngle = std::max(eyeServos[idx].minSafe, std::min(eyeServos[idx].maxSafe, angle));
    eyeServos[idx].currentAngle = safeAngle;
    ledcWriteChannel(idx, angleToDuty(safeAngle));
  }

  void setTargetNormalized(uint8_t idx, float norm)
  {
    norm = std::max(-1.0f, std::min(1.0f, norm));
    const float signedNorm = eyeServos[idx].invertNorm ? -norm : norm;
    int target = eyeServos[idx].center;
    if (signedNorm < 0.0f)
    {
      target += static_cast<int>(std::round(signedNorm * (eyeServos[idx].center - eyeServos[idx].minSafe)));
    }
    else
    {
      target += static_cast<int>(std::round(signedNorm * (eyeServos[idx].maxSafe - eyeServos[idx].center)));
    }
    eyeServos[idx].targetAngle = std::max(eyeServos[idx].minSafe, std::min(eyeServos[idx].maxSafe, target));
  }

  void setGazeNormalized(float horizNorm, float vertNorm, int stepDeg, bool announceGaze)
  {
    currentHorizNorm = std::max(-1.0f, std::min(1.0f, horizNorm));
    currentVertNorm = std::max(-1.0f, std::min(1.0f, vertNorm));
    activeEyeStepDeg = std::max(1, stepDeg);

    setTargetNormalized(2, currentHorizNorm);
    setTargetNormalized(5, currentHorizNorm);
    setTargetNormalized(1, currentVertNorm);
    setTargetNormalized(4, currentVertNorm);

    if (lidStage == 0 &&
        currentMode != MODE_SLEEP &&
        currentMode != MODE_SQUINT &&
        currentMode != MODE_SIDEEYE &&
        currentMode != MODE_DROWSY)
    {
      eyeServos[0].targetAngle = getBaselineRightLidOpen();
      eyeServos[3].targetAngle = getBaselineLeftLidOpen();
    }
    if (announceGaze)
      describeGaze(currentHorizNorm, currentVertNorm);
  }

  void setEyelidsOpen()
  {
    eyeServos[0].targetAngle = getBaselineRightLidOpen();
    eyeServos[3].targetAngle = getBaselineLeftLidOpen();
  }

  void setEyelidsBlinkClosed()
  {
    eyeServos[0].targetAngle = getLidAngleAtFactor(RIGHT_LID_OPEN, RIGHT_LID_CLOSED, BLINK_CLOSE_FACTOR);
    eyeServos[3].targetAngle = getLidAngleAtFactor(LEFT_LID_OPEN, LEFT_LID_CLOSED, BLINK_CLOSE_FACTOR);
  }

  void setEyelidsSleepClosed()
  {
    eyeServos[0].targetAngle = RIGHT_LID_SLEEP_CLOSED;
    eyeServos[3].targetAngle = LEFT_LID_SLEEP_CLOSED;
  }

  void centerAllEyes()
  {
    rollActive = false;
    activeSequence = SEQ_NONE;
    setGazeNormalized(0.0f, 0.0f, SACCADE_STEP_DEG, true);
  }

  bool enterSleep()
  {
    const bool wasDisabled = !sleepRelaxEnabled;
    sleepRelaxEnabled = true;
    currentMode = MODE_SLEEP;
    rollActive = false;
    activeSequence = SEQ_NONE;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    sleepRelaxLogged = false;
    setGazeNormalized(0.0f, 0.0f, LID_STEP_DEG, false);
    setEyelidsSleepClosed();
    describeLine(wasDisabled ? F("Going to sleep (re-enabled servo relax).") : F("Going to sleep."));
    return wasDisabled;
  }

  void startBlink(bool slow, bool doubleBlink)
  {
    currentLidAction = slow ? LID_SLOW_BLINK : LID_BLINK;
    doubleBlinkQueued = (!slow && doubleBlink);
    lidStage = 1;
    setEyelidsBlinkClosed();
    if (slow)
      describeLine(F("Blinking slowly."));
    else if (doubleBlink)
      describeLine(F("Double blinking."));
    else
      describeLine(F("Blinking."));
  }

  void startWink(bool isLeft)
  {
    doubleBlinkQueued = false;
    if (isLeft)
    {
      currentLidAction = LID_WINK_LEFT;
      eyeServos[0].targetAngle = getBaselineRightLidOpen();
      eyeServos[3].targetAngle = LEFT_LID_CLOSED;
      describeLine(F("Winking left eye."));
    }
    else
    {
      currentLidAction = LID_WINK_RIGHT;
      eyeServos[3].targetAngle = getBaselineLeftLidOpen();
      eyeServos[0].targetAngle = RIGHT_LID_CLOSED;
      describeLine(F("Winking right eye."));
    }
    lidStage = 1;
  }

  void pickNextGaze(unsigned long now)
  {
    const long pick = random(0, 6);
    float h = 0.0f, v = 0.0f;
    switch (pick)
    {
    case 0:
      h = 0.0f;
      v = 0.0f;
      break;
    case 1:
      h = 0.75f;
      v = 0.15f;
      break;
    case 2:
      h = -0.75f;
      v = 0.15f;
      break;
    case 3:
      h = 0.55f;
      v = -0.55f;
      break;
    case 4:
      h = -0.55f;
      v = -0.55f;
      break;
    case 5:
      h = 0.0f;
      v = 0.65f;
      break;
    }
    const int stepDeg = (random(0, 100) < 70) ? SACCADE_STEP_DEG : PURSUIT_STEP_DEG;
    setGazeNormalized(h, v, stepDeg, true);
    nextBehaviorTime = now + random(1400, 2800);
  }

  void startWake(unsigned long now)
  {
    currentMode = MODE_CENTER_HOLD;
    rollActive = false;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    activeSequence = SEQ_WAKE;
    sequenceStep = 1;
    describeLine(F("Waking up and glancing up."));
    setGazeNormalized(0.0f, 0.35f, SACCADE_STEP_DEG, false);
    setEyelidsOpen();
    sequenceStepEnd = now + 700;
  }

  void startScan(unsigned long now)
  {
    if (currentMode == MODE_SLEEP)
      currentMode = MODE_CENTER_HOLD;
    rollActive = false;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    activeSequence = SEQ_SCAN;
    sequenceStep = 1;
    describeLine(F("Scanning room: looking left."));
    setGazeNormalized(-0.80f, 0.0f, SACCADE_STEP_DEG, false);
    sequenceStepEnd = now + 750;
  }

  void updateSequence(unsigned long now)
  {
    if (activeSequence == SEQ_NONE || now < sequenceStepEnd)
      return;
    if (activeSequence == SEQ_WAKE)
    {
      if (sequenceStep == 1)
      {
        startBlink(false, false);
        sequenceStep = 2;
        sequenceStepEnd = now + 650;
      }
      else
      {
        activeSequence = SEQ_NONE;
        sequenceStep = 0;
        currentMode = MODE_AUTO_GAZE;
        describeLine(F("Wake complete; resuming auto gaze."));
        pickNextGaze(now);
      }
    }
    else if (activeSequence == SEQ_SCAN)
    {
      if (sequenceStep == 1)
      {
        describeLine(F("Scanning room: looking right."));
        setGazeNormalized(0.80f, 0.0f, SACCADE_STEP_DEG, false);
        sequenceStep = 2;
        sequenceStepEnd = now + 750;
      }
      else if (sequenceStep == 2)
      {
        describeLine(F("Scanning room: returning to center."));
        setGazeNormalized(0.0f, 0.0f, SACCADE_STEP_DEG, false);
        sequenceStep = 3;
        sequenceStepEnd = now + 450;
      }
      else if (sequenceStep == 3)
      {
        startBlink(false, false);
        sequenceStep = 4;
        sequenceStepEnd = now + 600;
      }
      else
      {
        activeSequence = SEQ_NONE;
        sequenceStep = 0;
        currentMode = MODE_AUTO_GAZE;
        describeLine(F("Scan complete; resuming auto gaze."));
        pickNextGaze(now);
      }
    }
  }

  void enterSquint()
  {
    currentMode = MODE_SQUINT;
    rollActive = false;
    activeSequence = SEQ_NONE;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    squintLookRight = true;
    describeLine(F("Squinting and looking right."));
    setGazeNormalized(0.65f, 0.0f, PURSUIT_STEP_DEG, false);
    setEyelidsOpen();
    nextBehaviorTime = millis() + 1800;
  }

  void enterSideEye(bool lookRight)
  {
    currentMode = MODE_SIDEEYE;
    rollActive = false;
    activeSequence = SEQ_NONE;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    describeLine(lookRight ? F("Giving side-eye to the right.") : F("Giving side-eye to the left."));
    setGazeNormalized(lookRight ? 0.85f : -0.85f, 0.0f, SACCADE_STEP_DEG, false);
    setEyelidsOpen();
  }

  void enterSurprised(unsigned long now)
  {
    currentMode = MODE_SURPRISED;
    rollActive = false;
    activeSequence = SEQ_NONE;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    describeLine(F("Looking surprised."));
    setGazeNormalized(0.0f, 0.20f, SACCADE_STEP_DEG, false);
    setEyelidsOpen();
    surprisedEndTime = now + SURPRISED_HOLD_MS;
  }

  void enterDrowsy(unsigned long now)
  {
    currentMode = MODE_DROWSY;
    rollActive = false;
    activeSequence = SEQ_NONE;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    describeLine(F("Feeling drowsy."));
    setGazeNormalized(0.0f, -0.25f, PURSUIT_STEP_DEG, false);
    setEyelidsOpen();
    nextBehaviorTime = now + 2200;
  }

  void startRoll(unsigned long now)
  {
    modeBeforeRoll = (currentMode == MODE_SLEEP) ? MODE_CENTER_HOLD : currentMode;
    activeSequence = SEQ_NONE;
    doubleBlinkQueued = false;
    lidStage = 0;
    currentLidAction = LID_IDLE;
    rollActive = true;
    rollStartTime = now;
    describeLine(F("Rolling eyes."));
  }

  void updateLidAction(unsigned long now)
  {
    if (lidStage == 0)
      return;

    const bool rightAtTarget = (eyeServos[0].currentAngle == eyeServos[0].targetAngle);
    const bool leftAtTarget = (eyeServos[3].currentAngle == eyeServos[3].targetAngle);

    bool activeAtTarget = false;
    if (currentLidAction == LID_BLINK || currentLidAction == LID_SLOW_BLINK)
      activeAtTarget = rightAtTarget && leftAtTarget;
    else if (currentLidAction == LID_WINK_LEFT)
      activeAtTarget = leftAtTarget;
    else if (currentLidAction == LID_WINK_RIGHT)
      activeAtTarget = rightAtTarget;

    if (lidStage == 1 && activeAtTarget)
    {
      unsigned long holdMs = WINK_HOLD_MS;
      if (currentLidAction == LID_BLINK)
        holdMs = BLINK_HOLD_MS;
      else if (currentLidAction == LID_SLOW_BLINK)
        holdMs = SLOW_BLINK_HOLD_MS;
      lidStage = 2;
      lidPhaseEndTime = now + holdMs;
    }
    else if (lidStage == 2 && now >= lidPhaseEndTime)
    {
      lidStage = 3;
      if (currentLidAction == LID_BLINK || currentLidAction == LID_SLOW_BLINK)
        setEyelidsOpen();
      else if (currentLidAction == LID_WINK_LEFT)
        eyeServos[3].targetAngle = getBaselineLeftLidOpen();
      else if (currentLidAction == LID_WINK_RIGHT)
        eyeServos[0].targetAngle = getBaselineRightLidOpen();
    }
    else if (lidStage == 3 && activeAtTarget)
    {
      if (doubleBlinkQueued)
      {
        doubleBlinkQueued = false;
        lidStage = 4;
        lidPhaseEndTime = now + DOUBLE_BLINK_GAP_MS;
      }
      else
      {
        lidStage = 0;
        currentLidAction = LID_IDLE;
      }
    }
    else if (lidStage == 4 && now >= lidPhaseEndTime)
    {
      currentLidAction = LID_BLINK;
      lidStage = 1;
      setEyelidsBlinkClosed();
    }
  }

  void executeCommand(String cmd, unsigned long now)
  {
    cmd.trim();
    cmd.toLowerCase();
    if (cmd.length() == 0)
      return;

    if (cmd == "help")
    {
      printHelp();
    }
    else if (cmd == "status")
    {
      printStatus();
    }
    else if (cmd == "limits")
    {
      printLimits();
    }
    else if (cmd == "relax")
    {
      sleepRelaxEnabled = !sleepRelaxEnabled;
      if (!sleepRelaxEnabled)
        reengageAllServos();
      Serial.println(sleepRelaxEnabled ? F("Sleep servo relax: ENABLED") : F("Sleep servo relax: DISABLED"));
    }
    else if (cmd == "describe" || cmd.startsWith("describe "))
    {
      String arg = (cmd.length() > 8) ? cmd.substring(9) : "";
      arg.trim();
      if (arg == "on" || arg == "enable" || arg == "1")
        describeEnabled = true;
      else if (arg == "off" || arg == "disable" || arg == "0")
        describeEnabled = false;
      else if (arg.length() == 0)
        describeEnabled = !describeEnabled;
      else
      {
        Serial.println(F("Usage: describe on | describe off"));
        return;
      }
      Serial.println(describeEnabled ? F("Describe: ON") : F("Describe: OFF"));
    }
    else if (cmd == "wake")
    {
      startWake(now);
      Serial.println(F("Action: Wake sequence"));
    }
    else if (cmd == "scan" || cmd == "glance")
    {
      startScan(now);
      Serial.println(F("Action: Scan sequence"));
    }
    else if (cmd == "center")
    {
      currentMode = MODE_CENTER_HOLD;
      activeSequence = SEQ_NONE;
      doubleBlinkQueued = false;
      lidStage = 0;
      currentLidAction = LID_IDLE;
      centerAllEyes();
      setEyelidsOpen();
      Serial.println(F("Mode: CENTER_HOLD"));
    }
    else if (cmd == "sleep")
    {
      const bool reenabled = enterSleep();
      Serial.println(reenabled ? F("Mode: SLEEP (sleep relax re-enabled)") : F("Mode: SLEEP"));
    }
    else if (cmd == "squint")
    {
      enterSquint();
      Serial.println(F("Mode: SQUINT"));
    }
    else if (cmd == "sideeye" || cmd.startsWith("sideeye "))
    {
      String side = (cmd.length() > 7) ? cmd.substring(8) : "";
      side.trim();
      const bool lookRight = !(side == "left" || side == "l");
      enterSideEye(lookRight);
      Serial.println(lookRight ? F("Mode: SIDEEYE (right)") : F("Mode: SIDEEYE (left)"));
    }
    else if (cmd == "surprised")
    {
      enterSurprised(now);
      Serial.println(F("Mode: SURPRISED"));
    }
    else if (cmd == "drowsy")
    {
      enterDrowsy(now);
      Serial.println(F("Mode: DROWSY"));
    }
    else if (cmd == "roll")
    {
      startRoll(now);
      Serial.println(F("Action: Eye roll"));
    }
    else if (cmd == "blink")
    {
      if (currentMode == MODE_SLEEP)
        currentMode = MODE_CENTER_HOLD;
      startBlink(false, false);
      Serial.println(F("Action: 80% blink"));
    }
    else if (cmd == "doubleblink")
    {
      if (currentMode == MODE_SLEEP)
        currentMode = MODE_CENTER_HOLD;
      startBlink(false, true);
      Serial.println(F("Action: Double blink"));
    }
    else if (cmd == "slowblink")
    {
      if (currentMode == MODE_SLEEP)
        currentMode = MODE_CENTER_HOLD;
      startBlink(true, false);
      Serial.println(F("Action: Slow blink"));
    }
    else if (cmd == "wink" || cmd.startsWith("wink "))
    {
      String side = (cmd.length() > 4) ? cmd.substring(5) : "";
      side.trim();
      if (side == "left" || side == "l")
      {
        if (currentMode == MODE_SLEEP)
          currentMode = MODE_CENTER_HOLD;
        startWink(true);
        Serial.println(F("Action: Left wink (GPIO 26)"));
      }
      else if (side == "right" || side == "r")
      {
        if (currentMode == MODE_SLEEP)
          currentMode = MODE_CENTER_HOLD;
        startWink(false);
        Serial.println(F("Action: Right wink (GPIO 13)"));
      }
      else
      {
        Serial.println(F("Specify eye: wink left | wink right"));
      }
    }
    else if (cmd.startsWith("look "))
    {
      String args = cmd.substring(5);
      args.trim();
      const int sp = args.indexOf(' ');
      float h = 0.0f, v = 0.0f;
      if (sp > 0 && parseFloatStrict(args.substring(0, sp), h) && parseFloatStrict(args.substring(sp + 1), v))
      {
        activeSequence = SEQ_NONE;
        rollActive = false;
        currentMode = (currentMode == MODE_SLEEP) ? MODE_CENTER_HOLD : MODE_MANUAL_HOLD;
        setGazeNormalized(h, v, SACCADE_STEP_DEG, true);
        Serial.printf("Look -> h=%.2f, v=%.2f\n", currentHorizNorm, currentVertNorm);
      }
      else
      {
        Serial.println(F("Usage: look <horiz -1..1> <vert -1..1>"));
      }
    }
    else if (cmd == "left" || cmd == "right" || cmd == "up" || cmd == "down")
    {
      activeSequence = SEQ_NONE;
      rollActive = false;
      currentMode = (currentMode == MODE_SLEEP) ? MODE_CENTER_HOLD : MODE_MANUAL_HOLD;
      if (cmd == "left")
        setGazeNormalized(-0.85f, 0.0f, SACCADE_STEP_DEG, true);
      if (cmd == "right")
        setGazeNormalized(0.85f, 0.0f, SACCADE_STEP_DEG, true);
      if (cmd == "up")
        setGazeNormalized(0.0f, 0.80f, SACCADE_STEP_DEG, true);
      if (cmd == "down")
        setGazeNormalized(0.0f, -0.75f, SACCADE_STEP_DEG, true);
      Serial.print(F("Look direction: "));
      Serial.println(cmd);
    }
    else if (cmd == "auto")
    {
      currentMode = MODE_AUTO_GAZE;
      rollActive = false;
      activeSequence = SEQ_NONE;
      if (lidStage == 0)
        setEyelidsOpen();
      describeLine(F("Entering auto gaze mode."));
      pickNextGaze(now);
      Serial.println(F("Mode: AUTO_GAZE"));
    }
    else
    {
      printMenu();
    }
  }

  void drainCommandQueue(unsigned long now)
  {
    if (!g_cmdQueue)
      return;
    PendingCmd item{};
    while (xQueueReceive(g_cmdQueue, &item, 0) == pdTRUE)
    {
      executeCommand(String(item.text), now);
    }
  }

  void handleSerialCommands(unsigned long now)
  {
    if (Serial.available() == 0)
      return;
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0)
    {
      executeCommand(cmd, now);
    }
  }

} // namespace

bool wonkeEnqueueCommand(const String &raw)
{
  if (!g_cmdQueue)
    return false;
  String trimmed = raw;
  trimmed.trim();
  if (trimmed.isEmpty())
    return false;
  PendingCmd item{};
  trimmed.substring(0, sizeof(item.text) - 1).toCharArray(item.text, sizeof(item.text));
  return xQueueSend(g_cmdQueue, &item, 0) == pdTRUE;
}

bool wonkeExecuteDiagnosticSync(const String &cmd, String &outText, uint32_t timeoutMs)
{
  (void)timeoutMs;
  if (!g_reportMutex)
    return false;
  if (xSemaphoreTake(g_reportMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return false;
  if (cmd == "limits")
  {
    outText = g_latestLimitsReport;
  }
  else
  {
    outText = g_latestStatusReport;
  }
  xSemaphoreGive(g_reportMutex);
  if (outText.length() == 0)
  {
    outText = (cmd == "limits") ? buildLimitsReport() : buildStatusReport();
  }
  return true;
}

void setup()
{
  Serial.begin(115200);
  delay(300);
  randomSeed(esp_random());

  g_cmdQueue = xQueueCreate(8, sizeof(PendingCmd));
  g_reportMutex = xSemaphoreCreateMutex();

  attachServos();
  for (uint8_t i = 0; i < 6; ++i)
  {
    writeServoCalibrated(i, eyeServos[i].center);
  }
  delay(500);

  setEyelidsOpen();
  refreshCachedReports(millis());
  nextBehaviorTime = millis() + 1200;

#if defined(WONK_E_ENABLE_WIFI)
  wonke_wifi::begin("wonk-e-32s");
#endif

  Serial.printf("Wonk-E 32S Motion Sketch v%s Ready (GPIOs 13,14,27 & 26,25,33).\n", FW_VERSION);
  printMenu();
}

void loop()
{
  const unsigned long now = millis();

#if defined(WONK_E_ENABLE_WIFI)
  wonke_wifi::loop();
#endif

  handleSerialCommands(now);
  drainCommandQueue(now);
  refreshCachedReports(now);
  updateSequence(now);

  if (rollActive)
  {
    const unsigned long elapsed = now - rollStartTime;
    if (elapsed >= ROLL_DURATION_MS)
    {
      rollActive = false;
      currentMode = modeBeforeRoll;
      describeLine(F("Finished rolling eyes."));
      setGazeNormalized(0.0f, 0.0f, SACCADE_STEP_DEG, false);
      if (currentMode == MODE_AUTO_GAZE)
        nextBehaviorTime = now + random(1000, 2000);
    }
    else
    {
      const float theta = (static_cast<float>(elapsed) / ROLL_DURATION_MS) * 2.0f * static_cast<float>(PI);
      setGazeNormalized(0.65f * cosf(theta), 0.65f * sinf(theta), ROLL_STEP_DEG, false);
    }
  }
  else if (currentMode == MODE_AUTO_GAZE && activeSequence == SEQ_NONE)
  {
    if (now >= nextBehaviorTime)
    {
      if (lidStage == 0)
      {
        const long chance = random(0, 100);
        if (chance < 10)
          startBlink(false, true);
        else if (chance < 35)
          startBlink(false, false);
      }
      pickNextGaze(now);
    }
  }
  else if (currentMode == MODE_SQUINT && now >= nextBehaviorTime)
  {
    squintLookRight = !squintLookRight;
    describeLine(squintLookRight ? F("Squinting: shifting gaze right.") : F("Squinting: shifting gaze left."));
    setGazeNormalized(squintLookRight ? 0.65f : -0.65f, 0.0f, PURSUIT_STEP_DEG, false);
    nextBehaviorTime = now + random(1600, 2400);
  }
  else if (currentMode == MODE_SURPRISED && now >= surprisedEndTime)
  {
    currentMode = MODE_AUTO_GAZE;
    describeLine(F("Surprised hold ended; resuming auto gaze."));
    pickNextGaze(now);
  }
  else if (currentMode == MODE_DROWSY && now >= nextBehaviorTime)
  {
    if (lidStage == 0)
      startBlink(true, false);
    nextBehaviorTime = now + random(2000, 3400);
  }

  updateLidAction(now);

  if (now - lastStepTime >= STEP_INTERVAL_MS)
  {
    lastStepTime = now;
    bool allAtTarget = true;

    for (uint8_t i = 0; i < 6; ++i)
    {
      int stepSize = activeEyeStepDeg;
      if (i == 0 || i == 3)
      {
        if (currentLidAction == LID_SLOW_BLINK)
          stepSize = SLOW_BLINK_STEP_DEG;
        else if (currentLidAction == LID_BLINK)
          stepSize = BLINK_STEP_DEG;
        else
          stepSize = LID_STEP_DEG;
      }

      if (eyeServos[i].currentAngle < eyeServos[i].targetAngle)
      {
        allAtTarget = false;
        writeServoCalibrated(i, std::min(eyeServos[i].currentAngle + stepSize, eyeServos[i].targetAngle));
      }
      else if (eyeServos[i].currentAngle > eyeServos[i].targetAngle)
      {
        allAtTarget = false;
        writeServoCalibrated(i, std::max(eyeServos[i].currentAngle - stepSize, eyeServos[i].targetAngle));
      }
    }

    if (currentMode == MODE_SLEEP && sleepRelaxEnabled && allAtTarget && lidStage == 0 && !servosRelaxed)
    {
      relaxAllServos();
    }
  }
}