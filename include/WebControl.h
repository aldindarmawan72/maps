#ifndef WEB_CONTROL_H
#define WEB_CONTROL_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

#ifndef WEB_USE_STA
#define WEB_USE_STA 0
#endif

class WebControl {
public:
    using CommandHandler = void (*)(int);
    using StatusProvider = String (*)();

    static WebControl& getInstance() {
        static WebControl instance;
        return instance;
    }

    void init(const char* apSsid, const char* apPassword,
              const char* staSsid, const char* staPassword,
              bool useSta, unsigned long staTimeoutMs, CommandHandler handler) {
        if (_started) {
            return;
        }
        _handler = handler;
        _apSsid = apSsid;
        _apPassword = apPassword;
        _useSta = useSta;
        _staTimeoutMs = staTimeoutMs;

        WiFi.persistent(false);

        if (_useSta) {
            WiFi.mode(WIFI_STA);
            WiFi.setHostname("arviwatch");
            WiFi.setTxPower(WIFI_POWER_8_5dBm);
            WiFi.setAutoReconnect(true);
            WiFi.begin(staSsid, staPassword);
            _staStart = millis();
            Serial.printf("[WEB] menghubungkan ke WiFi '%s'...\n", staSsid);
        } else {
            startAp();
        }

        _server.on("/", HTTP_GET, [this]() {
            _server.send_P(200, PSTR("text/html"), INDEX_HTML);
        });

        _server.on("/status", HTTP_GET, [this]() {
            const String json = _statusProvider != nullptr ? _statusProvider() : String("{}");
            _server.send(200, "application/json", json);
        });

        _server.on("/cmd", HTTP_GET, [this]() {
            int command = _server.arg("m").toInt();
            _pendingCommand = command;
            _server.send(200, "text/plain", "OK");
        });

        _server.onNotFound([this]() {
            _server.send(404, "text/plain", "Not found");
        });

        _server.begin();
        _started = true;
    }

    void setStatusProvider(StatusProvider provider) {
        _statusProvider = provider;
    }

    void update() {
        if (!_started) {
            return;
        }

        if (_useSta && !_staConnected && !_fallback) {
            if (WiFi.status() == WL_CONNECTED) {
                _staConnected = true;
                Serial.printf("[WEB] STA '%s' terhubung, buka http://%s\n",
                              WiFi.SSID().c_str(),
                              WiFi.localIP().toString().c_str());
                startMdns();
            } else if (millis() - _staStart >= _staTimeoutMs) {
                Serial.println("[WEB] STA gagal, beralih ke AP ArviWatch");
                _fallback = true;
                startAp();
            }
        }

        _server.handleClient();

        int command = _pendingCommand;
        if (command >= 0) {
            _pendingCommand = -1;
            if (_handler != nullptr) {
                _handler(command);
            }
        }
    }

private:
    WebControl() {}

    void startAp() {
        WiFi.mode(WIFI_AP);
        if (!WiFi.softAP(_apSsid, _apPassword)) {
            Serial.println("[WEB] gagal membuat access point");
            return;
        }
        Serial.printf("[WEB] AP '%s' aktif, buka http://%s\n", _apSsid,
                      WiFi.softAPIP().toString().c_str());
        startMdns();
    }

    void startMdns() {
        if (_mdnsStarted) {
            return;
        }
        if (MDNS.begin("arviwatch")) {
            MDNS.addService("http", "tcp", 80);
            _mdnsStarted = true;
            Serial.println("[WEB] mDNS aktif: http://arviwatch.local");
        }
    }

    WebServer _server{80};
    CommandHandler _handler = nullptr;
    StatusProvider _statusProvider = nullptr;
    volatile int _pendingCommand = -1;
    bool _started = false;
    bool _useSta = false;
    bool _staConnected = false;
    bool _fallback = false;
    bool _mdnsStarted = false;
    unsigned long _staStart = 0;
    unsigned long _staTimeoutMs = 15000;
    const char* _apSsid = nullptr;
    const char* _apPassword = nullptr;

    static constexpr const char* INDEX_HTML = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Kontrol ArviWatch</title>
<style>
  * { box-sizing: border-box; }
  body {
    margin: 0;
    min-height: 100vh;
    font-family: system-ui, -apple-system, "Segoe UI", sans-serif;
    background: #101418;
    color: #e8eef2;
    display: flex;
    justify-content: center;
    padding: 24px 16px;
  }
  .wrap { width: 100%; max-width: 420px; }
  h1 { margin: 0 0 4px; font-size: 22px; }
  .sub { color: #8fa3b0; font-size: 13px; margin-bottom: 14px; }
  .stats { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin-bottom: 16px; }
  .stats div { background: #18212a; border: 1px solid #26323c; border-radius: 10px; padding: 8px 10px; min-width: 0; }
  .stats .wide { grid-column: 1 / -1; }
  .stats span { display: block; color: #8fa3b0; font-size: 11px; margin-bottom: 2px; }
  .stats b { display: block; font-size: 14px; font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .on { color: #4c8df6; }
  .off { color: #ff6b6b; }
  .grid { display: grid; grid-template-columns: 1fr 1fr; gap: 12px; }
  button {
    border: 0;
    border-radius: 14px;
    padding: 18px 12px;
    font-size: 16px;
    font-weight: 600;
    color: #fff;
    background: #1f6feb;
  }
  button:active { transform: scale(0.98); }
  button.secondary { background: #26323c; color: #d7e2ea; }
  button.warn { background: #8b2e2e; }
  button.full { grid-column: 1 / -1; }
  #status {
    margin-top: 18px;
    min-height: 22px;
    color: #7ee2a8;
    font-size: 14px;
  }
</style>
</head>
<body>
<div class="wrap">
  <h1>Kontrol ArviWatch</h1>
  <div class="sub">Pilih mode tampilan jam.</div>
  <div class="stats">
    <div><span>Mode</span><b id="s-mode">-</b></div>
    <div><span>BLE</span><b id="s-ble">-</b></div>
    <div><span>WiFi</span><b id="s-net">-</b></div>
    <div><span>Sinyal</span><b id="s-rssi">-</b></div>
    <div class="wide"><span>IP</span><b id="s-ip">-</b></div>
    <div><span>Heap</span><b id="s-heap">-</b></div>
    <div><span>Uptime</span><b id="s-uptime">-</b></div>
  </div>
  <div class="grid">
    <button onclick="send(1)">Video</button>
    <button onclick="send(2)">Jam</button>
    <button onclick="send(3)">Navigasi</button>
    <button class="secondary" onclick="send(0)">Auto</button>
    <button class="warn full" onclick="restart()">Restart Jam</button>
  </div>
  <div id="status"></div>
</div>
<script>
  const statusEl = document.getElementById('status');
  const el = id => document.getElementById(id);
  function setLive(s) {
    el('s-mode').textContent = s.mode || '-';
    const ble = el('s-ble');
    ble.textContent = s.ble ? 'Terhubung' : 'Terputus';
    ble.className = s.ble ? 'on' : 'off';
    const net = el('s-net');
    net.textContent = s.net === 'STA' ? 'STA' : s.net === 'AP' ? 'AP' : 'Off';
    net.className = s.net === 'OFF' ? 'off' : 'on';
    el('s-rssi').textContent = s.net === 'STA' ? s.rssi + ' dBm' : '-';
    el('s-ip').textContent = s.ip || '-';
    el('s-heap').textContent = Math.round((s.heap || 0) / 1024) + ' KB';
    const sec = s.uptime || 0;
    el('s-uptime').textContent =
      Math.floor(sec / 3600) + 'j ' +
      Math.floor((sec % 3600) / 60) + 'm ' + (sec % 60) + 's';
  }
  function refreshStatus() {
    fetch('/status', { cache: 'no-store' })
      .then(r => r.json())
      .then(setLive)
      .catch(() => { el('s-net').textContent = 'offline'; });
  }
  refreshStatus();
  setInterval(refreshStatus, 2000);
  function send(mode) {
    statusEl.textContent = 'Mengirim...';
    fetch('/cmd?m=' + mode, { cache: 'no-store' })
      .then(r => r.text())
      .then(() => { statusEl.textContent = 'Perintah dikirim.'; })
      .catch(() => { statusEl.textContent = 'Gagal mengirim.'; });
  }
  function restart() {
    if (!confirm('Restart jam sekarang?')) return;
    send(4);
  }
</script>
</body>
</html>
)rawliteral";
};

#endif // WEB_CONTROL_H
