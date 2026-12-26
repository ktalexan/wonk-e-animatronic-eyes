#pragma once
#if defined(WONK_E_ENABLE_WIFI)

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include "secrets.h"

bool wonkeEnqueueCommand(const String &raw);
bool wonkeExecuteDiagnosticSync(const String &cmd, String &outText, uint32_t timeoutMs = 1500);

namespace wonke_wifi
{

    extern WebServer g_server;
    extern WiFiMulti g_wifiMulti;
    extern bool g_apMode;
    extern String g_hostname;
    extern unsigned long g_lastReconnectCheck;

    void begin(const char *hostname = "wonk-e-32s");
    void loop();

} // namespace wonke_wifi

#endif