#if defined(WONK_E_ENABLE_WIFI)

#include "wifi_control.h"

namespace wonke_wifi
{

    WebServer g_server(80);
    WiFiMulti g_wifiMulti;
    bool g_apMode = false;
    String g_hostname = "wonk-e-32s";
    unsigned long g_lastReconnectCheck = 0;

    namespace
    {

        const char kIndexHtml[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
  <title>Wonk-E 32S Console</title>
  <style>
    :root{
      --bg:#0b0f17;--panel:#131a26;--panel2:#192233;--line:#28354d;
      --text:#e6edf7;--muted:#8fa2bf;--accent:#38bdf8;--accent2:#34d399;--warn:#f59e0b;
    }
    *{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
    body{margin:0;background:radial-gradient(circle at top,#142033,var(--bg) 55%);color:var(--text);font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
    .wrap{max-width:920px;margin:0 auto;padding:16px}
    header{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:12px;margin-bottom:16px}
    .title h1{margin:0;font-size:1.25rem;letter-spacing:.02em}
    .title small{color:var(--muted)}
    .pill{display:inline-flex;align-items:center;gap:8px;padding:6px 12px;border-radius:999px;background:var(--panel);border:1px solid var(--line);font-size:.85rem}
    .dot{width:9px;height:9px;border-radius:50%;background:var(--warn)}
    .dot.ok{background:var(--accent2);box-shadow:0 0 10px var(--accent2)}
    .layout{display:grid;grid-template-columns:1.05fr 1fr;gap:14px}
    @media(max-width:760px){.layout{grid-template-columns:1fr}}
    .card{background:color-mix(in srgb,var(--panel) 92%,transparent);border:1px solid var(--line);border-radius:14px;padding:14px;backdrop-filter:blur(8px)}
    .card h2{margin:0 0 10px;font-size:.9rem;text-transform:uppercase;letter-spacing:.08em;color:var(--muted)}
    .card-head{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:10px}
    .card-head h2{margin:0}
    .pad-wrap{display:flex;flex-direction:column;align-items:center;gap:10px}
    #pad{position:relative;width:240px;height:240px;border-radius:18px;background:
      linear-gradient(to right,transparent 49.5%,var(--line) 50%,transparent 50.5%),
      linear-gradient(to bottom,transparent 49.5%,var(--line) 50%,transparent 50.5%),
      var(--panel2);border:1px solid var(--line);touch-action:none;cursor:crosshair}
    #reticle{position:absolute;width:22px;height:22px;margin:-11px 0 0 -11px;left:50%;top:50%;border-radius:50%;border:2px solid var(--accent);background:rgba(56,189,248,.22);pointer-events:none}
    .coords{font-family:ui-monospace,Consolas,monospace;font-size:.85rem;color:var(--muted)}
    .grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(112px,1fr));gap:8px}
    button{appearance:none;border:1px solid var(--line);background:var(--panel2);color:var(--text);padding:10px 11px;border-radius:10px;font-size:.9rem;font-weight:500;cursor:pointer;transition:transform .06s,border-color .15s,background .15s}
    button.mini{padding:6px 10px;font-size:.78rem;border-radius:8px;color:var(--muted)}
    button:hover{border-color:var(--accent);color:var(--text)}
    button:active{transform:scale(.97);background:#22314a}
    button.primary{background:rgba(56,189,248,.16);border-color:rgba(56,189,248,.55)}
    button.sleep{background:rgba(245,158,11,.14);border-color:rgba(245,158,11,.45)}
    .section{margin-top:14px}
    #log{margin:0;padding:10px 12px;border-radius:10px;background:#070a10;border:1px solid var(--line);height:210px;overflow:auto;font-family:ui-monospace,Consolas,monospace;font-size:.82rem;line-height:1.45;color:#cbd5e1;white-space:pre-wrap}
  </style>
</head>
<body>
  <div class="wrap">
    <header>
      <div class="title">
        <h1>Wonk-E 32S</h1>
        <small>Firmware v7.2 &bull; Multi-SSID Web Console</small>
      </div>
      <div class="pill">
        <span id="dot" class="dot"></span>
        <span id="net">Connecting&hellip;</span>
      </div>
    </header>

    <div class="layout">
      <section class="card">
        <h2>Gaze Pad</h2>
        <div class="pad-wrap">
          <div id="pad"><div id="reticle"></div></div>
          <div class="coords" id="coords">h: 0.00  v: 0.00</div>
          <div class="grid" style="width:100%">
            <button class="primary" onclick="sendCmd('auto')">Auto Gaze</button>
            <button onclick="centerPad()">Center</button>
            <button onclick="sendCmd('roll')">Eye Roll</button>
          </div>
        </div>
      </section>

      <section class="card">
        <h2>Eyelids &amp; Sequences</h2>
        <div class="grid">
          <button onclick="sendCmd('blink')">Blink</button>
          <button onclick="sendCmd('doubleblink')">2x Blink</button>
          <button onclick="sendCmd('slowblink')">Slow Blink</button>
          <button onclick="sendCmd('wink left')">Wink L</button>
          <button onclick="sendCmd('wink right')">Wink R</button>
          <button onclick="sendCmd('wake')">Wake</button>
          <button onclick="sendCmd('scan')">Scan</button>
          <button class="sleep" onclick="sendCmd('sleep')">Sleep</button>
        </div>

        <h2 class="section">Moods</h2>
        <div class="grid">
          <button onclick="sendCmd('squint')">Squint</button>
          <button onclick="sendCmd('sideeye left')">Side-Eye L</button>
          <button onclick="sendCmd('sideeye right')">Side-Eye R</button>
          <button onclick="sendCmd('surprised')">Surprised</button>
          <button onclick="sendCmd('drowsy')">Drowsy</button>
        </div>

        <h2 class="section">Diagnostics</h2>
        <div class="grid">
          <button onclick="sendCmd('status')">Status</button>
          <button onclick="sendCmd('limits')">Limits</button>
          <button onclick="sendCmd('relax')">Toggle Relax</button>
        </div>
      </section>
    </div>

    <section class="card section">
      <div class="card-head">
        <h2>Command Log</h2>
        <button class="mini" type="button" onclick="clearLog()">Clear Log</button>
      </div>
      <pre id="log"></pre>
    </section>
  </div>

  <script>
    const pad = document.getElementById('pad');
    const reticle = document.getElementById('reticle');
    const coords = document.getElementById('coords');
    const logEl = document.getElementById('log');
    const dot = document.getElementById('dot');
    const net = document.getElementById('net');
    let dragging = false, lastSent = 0;

    function addLog(msg) {
      const ts = new Date().toLocaleTimeString([], {hour12:false});
      const lines = String(msg).split('\n');
      logEl.textContent += `[${ts}] ${lines[0]}\n`;
      for (let i = 1; i < lines.length; i++) {
        logEl.textContent += `           ${lines[i]}\n`;
      }
      logEl.scrollTop = logEl.scrollHeight;
    }

    function clearLog() {
      logEl.textContent = '';
    }

    async function sendCmd(cmd) {
      try {
        const res = await fetch('/api/cmd', {
          method: 'POST',
          headers: {'Content-Type': 'text/plain'},
          body: cmd
        });
        const txt = await res.text();
        addLog(res.ok ? txt : `ERR ${res.status}: ${txt}`);
      } catch (e) {
        addLog(`NET ERR: ${e.message}`);
      }
    }

    function setPadFromClient(clientX, clientY, forceSend) {
      const r = pad.getBoundingClientRect();
      const x = Math.max(0, Math.min(r.width, clientX - r.left));
      const y = Math.max(0, Math.min(r.height, clientY - r.top));
      const h = ((x / r.width) * 2 - 1);
      const v = (1 - (y / r.height) * 2);
      reticle.style.left = `${x}px`;
      reticle.style.top = `${y}px`;
      coords.textContent = `h: ${h.toFixed(2)}  v: ${v.toFixed(2)}`;
      const now = performance.now();
      if (forceSend || now - lastSent > 200) {
        lastSent = now;
        sendCmd(`look ${h.toFixed(2)} ${v.toFixed(2)}`);
      }
    }

    function centerPad() {
      reticle.style.left = '50%';
      reticle.style.top = '50%';
      coords.textContent = 'h: 0.00  v: 0.00';
      sendCmd('center');
    }

    pad.addEventListener('pointerdown', e => { dragging = true; pad.setPointerCapture(e.pointerId); setPadFromClient(e.clientX, e.clientY, true); });
    pad.addEventListener('pointermove', e => { if (dragging) setPadFromClient(e.clientX, e.clientY, false); });
    pad.addEventListener('pointerup', e => { if (dragging) { dragging = false; setPadFromClient(e.clientX, e.clientY, true); } });

    async function refreshStatus() {
      try {
        const r = await fetch('/api/status');
        if (!r.ok) return;
        const s = await r.json();
        dot.className = s.connected || s.ap_mode ? 'dot ok' : 'dot';
        net.textContent = s.ap_mode ? `AP ${s.ip}` : `${s.ssid} (${s.ip})`;
      } catch (_) {
        dot.className = 'dot';
        net.textContent = 'Offline';
      }
    }
    refreshStatus();
    setInterval(refreshStatus, 5000);
  </script>
</body>
</html>
)HTML";

        void startMdns()
        {
            if (MDNS.begin(g_hostname.c_str()))
            {
                MDNS.addService("http", "tcp", 80);
                Serial.printf("[mDNS] http://%s.local\n", g_hostname.c_str());
            }
        }

    } // namespace

    void begin(const char *hostname)
    {
        g_hostname = hostname ? hostname : "wonk-e-32s";
        WiFi.mode(WIFI_STA);
        WiFi.setHostname(g_hostname.c_str());
        WiFi.setSleep(false);

        for (size_t i = 0; i < kWonkEWifiNetworkCount; ++i)
        {
            g_wifiMulti.addAP(kWonkEWifiNetworks[i].ssid, kWonkEWifiNetworks[i].pass);
        }

        const unsigned long start = millis();
        uint8_t status = WL_IDLE_STATUS;
        while (millis() - start < 15000)
        {
            status = g_wifiMulti.run(2000);
            if (status == WL_CONNECTED)
                break;
            delay(250);
        }

        if (status == WL_CONNECTED)
        {
            g_apMode = false;
            Serial.printf("[WiFi] Connected to %s | IP: %s\n",
                          WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
            startMdns();
        }
        else
        {
            g_apMode = true;
            WiFi.mode(WIFI_AP);
            WiFi.softAP("WonkE-32S-Setup");
            Serial.printf("[WiFi] AP fallback: %s\n", WiFi.softAPIP().toString().c_str());
        }

        g_server.on("/", HTTP_GET, []()
                    { g_server.send_P(200, "text/html", kIndexHtml); });

        g_server.on("/api/status", HTTP_GET, []()
                    {
    const bool connected = (WiFi.status() == WL_CONNECTED);
    const String ip = g_apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
    String json = "{";
    json += "\"connected\":" + String(connected ? "true" : "false") + ",";
    json += "\"ap_mode\":" + String(g_apMode ? "true" : "false") + ",";
    json += "\"ssid\":\"" + WiFi.SSID() + "\",";
    json += "\"ip\":\"" + ip + "\",";
    json += "\"rssi\":" + String(connected ? WiFi.RSSI() : 0);
    json += "}";
    g_server.send(200, "application/json", json); });

        g_server.on("/api/cmd", HTTP_POST, []()
                    {
    String cmd = g_server.hasArg("plain") ? g_server.arg("plain") : "";
    cmd.trim();
    cmd.toLowerCase();
    if (cmd.isEmpty()) {
      g_server.send(400, "text/plain", "EMPTY");
      return;
    }

    if (cmd == "status" || cmd == "limits") {
      String report;
      if (wonkeExecuteDiagnosticSync(cmd, report, 1500)) {
        Serial.println(report);
        g_server.send(200, "text/plain", report);
      } else {
        g_server.send(504, "text/plain", "DIAG_TIMEOUT");
      }
      return;
    }

    const bool ok = wonkeEnqueueCommand(cmd);
    g_server.send(ok ? 200 : 503, "text/plain", ok ? ("QUEUED: " + cmd) : "QUEUE_FULL"); });

        g_server.onNotFound([]()
                            { g_server.send(404, "text/plain", "Not found"); });

        g_server.begin();
    }

    void loop()
    {
        g_server.handleClient();

        const unsigned long now = millis();
        if (!g_apMode && WiFi.status() != WL_CONNECTED && now - g_lastReconnectCheck > 10000)
        {
            g_lastReconnectCheck = now;
            if (g_wifiMulti.run(1000) == WL_CONNECTED)
            {
                Serial.printf("[WiFi] Roamed to %s | IP: %s\n",
                              WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
                startMdns();
            }
        }
    }

} // namespace wonke_wifi

#endif