#include <LittleFS.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <EEPROM.h>
#include <DHT.h>

#define DHTPIN D4  // GPIO2
#define DHTTYPE DHT22

ESP8266WebServer server(80);
DHT dht(DHTPIN, DHTTYPE);

// -----------------------------------------------------------------
// Wi-Fi credentials are no longer hardcoded. Instead they're stored
// in EEPROM and set through a setup page served by the ESP8266 itself.
//
// First boot / no saved network -> ESP8266 starts its own Wi-Fi
// network ("WeSense-Setup"). Connect to it, open http://192.168.4.1,
// fill in your router's SSID/password (and optionally a static IP),
// submit -> ESP8266 saves it and reboots onto your home network.
//
// Once connected, the ESP8266 also serves the dashboard itself
// (index.html = connect page, dashboard.html = the actual dashboard,
// public/icons/*.png) straight from LittleFS, so no separate web
// host is required.
// -----------------------------------------------------------------

#define EEPROM_SIZE 256
#define EEPROM_MAGIC 0xAB  // marks "valid config saved" in EEPROM
#define AP_SSID "WeSense-Setup"
#define AP_PASSWORD "wesense123"  // must be 8+ chars, or "" for an open AP
#define WIFI_CONNECT_TIMEOUT_MS 15000
#define MDNS_HOSTNAME "wesense"  // reachable at http://wesense.local once connected

struct WifiConfig {
  uint8_t magic;
  char ssid[32];
  char password[64];
  bool useStaticIP;
  uint32_t ip;
  uint32_t gateway;
  uint32_t subnet;
};

WifiConfig wifiConfig;
bool inSetupMode = false;
bool fsReady = false; // tracks whether LittleFS mounted OK (dashboard files only)

// ---------------------------------------------------------------
// Controllers — one entry per device shown on the dashboard.
// ---------------------------------------------------------------
struct Device {
  const char* id;
  uint8_t pin;
};

Device devices[] = {
  { "light", D2 },
  { "fan", D1 },
  { "door", D3 },
  { "heater", D5 }
};
const uint8_t deviceCount = sizeof(devices) / sizeof(devices[0]);

// Set to true if your relay board switches ON when the pin goes LOW.
const bool ACTIVE_LOW = false;

void sendCorsHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
}

// =================== EEPROM helpers ===================

void loadWifiConfig() {
  EEPROM.get(0, wifiConfig);
  if (wifiConfig.magic != EEPROM_MAGIC) {
    // Nothing saved yet — clear the struct so ssid/password are empty.
    memset(&wifiConfig, 0, sizeof(wifiConfig));
  }
}

void saveWifiConfig() {
  wifiConfig.magic = EEPROM_MAGIC;
  EEPROM.put(0, wifiConfig);
  EEPROM.commit();
}

void clearWifiConfig() {
  memset(&wifiConfig, 0, sizeof(wifiConfig));
  EEPROM.put(0, wifiConfig);
  EEPROM.commit();
}

// =================== Setup (AP mode) page ===================

const char SETUP_PAGE_HEAD[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html>

<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>WeSense — Wi-Fi Setup</title>
    <style>


 :root {
        --bg: #0d0d0d;
        --card: #141414;
        --border: #2a2a2a;
        --text: #ffffff;
        --muted: #9b9b9b;
        --accent: #41C8FF;
        --accent-ink: #00131b;
        --danger: #ff6b6b;
        --ok: #5cd68a;
        --btn-bg: #141414;
        --btn-border: #333333;
         --btn-hover-bg: #202020;
            --btn-hover-border: #555555;
    }


        body {
            font-family: Arial, sans-serif;
            background: #0d0d0d;
            color: #fff;
            display: flex;
            justify-content: center;
            padding: 40px 16px;
        }


        
        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
            font-family: "Segoe UI", Arial, sans-serif;
            -webkit-tap-highlight-color: transparent;
        }

        
    .brand {
        display: flex;
        align-items: center;
        gap: 12px;
        margin-bottom: 22px;
    }

     .brand-logo {
            width: 22px;
            height: 22px;
            filter: invert(100%);
            transition: filter .3s ease;
        }

    .brand-mark {
        width: 42px;
        height: 42px;
        border-radius: 12px;
        border-radius: 12px;
        border: 1px solid var(--btn-border);
        background: var(--btn-bg);
        display: flex;
        align-items: center;
        justify-content: center;
        font-size: 20px;
    }

    .brand-text h1 {
        margin: 0;
        font-size: 19px;
        letter-spacing: 0.2px;
    }

    .brand-text span {
        font-size: 12px;
        color: var(--muted);
    }

        .card {
            background: #141414;
            border: 1px solid #2a2a2a;
            border-radius: 16px;
            padding: 26px;
            width: 100%;
            max-width: 380px;
        }

        h1 {
            font-size: 20px;
            margin-bottom: 4px;
        }

        p.sub {
            color: #9b9b9b;
            font-size: 13px;
            margin-bottom: 20px;
        }

        label {
            display: block;
            font-size: 13px;
            color: #cfcfcf;
            margin: 14px 0 6px;
        }

        input[type=text],
        input[type=password] {
            width: 100%;
            padding: 10px 12px;
            border-radius: 10px;
            border: 1px solid #333;
            background: #0d0d0d;
            color: #fff;
            font-size: 14px;
        }

        .row {
            display: flex;
            align-items: center;
            gap: 8px;
            margin-top: 16px;
        }

        .row input {
            width: auto;
        }

        #staticFields {
            display: none;
            margin-top: 6px;
        }
button {
        width: 100%;
        margin-top: 20px;
        padding: 12px;
        border: 1px solid var(--btn-border);
        border-radius: 10px;
        background: var(--btn-bg);
        color: white;
        font-weight: 700;
        font-size: 15px;
        cursor: pointer;
    }

    button:hover {
          border: 1px solid var(--btn-hover-border);
      
        background: var(--btn-hover-bg);
    }

    button:active { opacity: 0.85; }

    button:disabled {
        opacity: 0.55;
        cursor: not-allowed;
    }
        .hint {
            font-size: 11.5px;
            color: #7a7a7a;
            margin-top: 14px;
            line-height: 1.5;
        }

        .device-info {
            margin-top: 18px;
            padding: 12px 14px;
            border: 1px solid #2a2a2a;
            border-radius: 10px;
            background: #0d0d0d;
            font-size: 12px;
            color: #cfcfcf;
            line-height: 1.7;
        }

        .device-info b {
            color: #fff;
            font-weight: 600;
        }
    </style>
</head>

<body>
    <div class="card">
         <div class="brand">
            <div class="brand-mark">
                <img class="brand-logo" src="public/icons/temperature-control.png" alt="" srcset="">
            </div>
            <div class="brand-text">
                <h1>WeSense</h1>
                <span>Connect to your device</span>
            </div>
        </div>
        <p class="sub">Connect this ESP8266 to your router.</p>

        <div class="device-info" id="deviceInfo">Loading device info&hellip;</div>

        <form action="/save" method="POST">
            <label for="ssid">Router SSID</label>
            <input type="text" id="ssid" name="ssid" required maxlength="31" placeholder="Your Wi-Fi name">

            <label for="password">Router Password</label>
            <input type="password" id="password" name="password" maxlength="63" placeholder="Your Wi-Fi password">

            <div class="row">
                <input type="checkbox" id="staticip" name="staticip" onclick="toggleStatic()">
                <label style="margin:0;" for="staticip">Use a static IP (optional)</label>
            </div>

            <div id="staticFields">
                <label for="ip">Device IP</label>
                <input type="text" id="ip" name="ip" placeholder="192.168.1.50">
                <label for="gateway">Gateway</label>
                <input type="text" id="gateway" name="gateway" placeholder="192.168.1.1">
                <label for="subnet">Subnet Mask</label>
                <input type="text" id="subnet" name="subnet" placeholder="255.255.255.0">
            </div>

            <button type="submit">Save &amp; Connect</button>
        </form>
        <p class="hint">The board will reboot and try to join that network.
            If it can't connect within 15s, it falls back to this setup page
            (network: )HTML";

            const char SETUP_PAGE_TAIL[] PROGMEM = R"HTML(). </p>
    </div>
    <script>
        function toggleStatic() {
            document.getElementById('staticFields').style.display =
                document.getElementById('staticip').checked ? 'block' : 'none';
        }

        // Shows the same info you'd otherwise only see on Serial Monitor —
        // handy when you're setting this up from a phone with no serial
        // access at all.
        async function loadDeviceInfo() {
            try {
                const res = await fetch('/info');
                const d = await res.json();
                document.getElementById('deviceInfo').innerHTML =
                    `Network: <b>${d.ssid}</b><br>` +
                    `Device IP: <b>${d.ip}</b><br>` +
                    `MAC address: <b>${d.mac}</b><br>` +
                    `Chip ID: <b>${d.chipId}</b>`;
            } catch (err) {
                document.getElementById('deviceInfo').textContent = "Couldn't load device info.";
            }
        }
        loadDeviceInfo();
    </script>
</body>

</html>
)HTML";

void handleSetupRoot() {



  String page;
  page.reserve(3200);
  page += FPSTR(SETUP_PAGE_HEAD);
  page += AP_SSID;
  page += FPSTR(SETUP_PAGE_TAIL);
  server.send(200, "text/html", page);
}

void handleSave() {
  String ssid = server.arg("ssid");
  String password = server.arg("password");
  bool useStatic = server.hasArg("staticip");

  if (ssid.length() == 0 || ssid.length() > 31) {
    server.send(400, "text/plain", "Invalid SSID");
    return;
  }

  memset(&wifiConfig, 0, sizeof(wifiConfig));
  ssid.toCharArray(wifiConfig.ssid, sizeof(wifiConfig.ssid));
  password.toCharArray(wifiConfig.password, sizeof(wifiConfig.password));
  wifiConfig.useStaticIP = useStatic;

  if (useStatic) {
    IPAddress ip, gw, sn;
    ip.fromString(server.arg("ip"));
    gw.fromString(server.arg("gateway"));
    sn.fromString(server.arg("subnet"));
    wifiConfig.ip = (uint32_t)ip;
    wifiConfig.gateway = (uint32_t)gw;
    wifiConfig.subnet = (uint32_t)sn;
  }

  saveWifiConfig();

  server.send(200, "text/html",
              "<html><body style='font-family:sans-serif;background:#0d0d0d;color:#fff;"
              "display:flex;align-items:center;justify-content:center;height:100vh;'>"
              "<div style='text-align:center;'><h2>Saved.</h2>"
              "<p>Rebooting and connecting to your router&hellip;</p></div></body></html>");

  delay(800);
  ESP.restart();
}

// Lets you wipe saved Wi-Fi credentials and go back to setup mode,
// e.g. http://<device-ip>/wifi/reset
void handleWifiReset() {
  sendCorsHeaders();
  clearWifiConfig();
  server.send(200, "text/plain", "Wi-Fi settings cleared. Rebooting...");
  delay(500);
  ESP.restart();
}

// Lets the connect page / dashboard confirm "yes, this really is a
// WeSense device" before trusting a saved IP or a freshly typed one.
// FIX: this route didn't exist before, so every fetch('/verify') from
// index.html and dashboard.html was silently failing.
void handleVerify() {
  sendCorsHeaders();
  String json = "{\"device\":\"WeSense\",\"ip\":\"" + WiFi.localIP().toString() + "\"}";
  server.send(200, "application/json", json);
}

// Reports the same info that's normally only visible on Serial Monitor
// (network name, IP, MAC, chip ID) so it can be shown right on the
// setup page — useful when setting up from a phone with no serial
// access. Works in both AP setup mode and normal connected mode.
void handleInfo() {
  sendCorsHeaders();

  String ip = inSetupMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  String mac = inSetupMode ? WiFi.softAPmacAddress() : WiFi.macAddress();
  String ssid = inSetupMode ? String(AP_SSID) : String(wifiConfig.ssid);

  String json = "{";
  json += "\"mode\":\"" + String(inSetupMode ? "setup" : "connected") + "\",";
  json += "\"ssid\":\"" + ssid + "\",";
  json += "\"ip\":\"" + ip + "\",";
  json += "\"mac\":\"" + mac + "\",";
  json += "\"chipId\":\"" + String(ESP.getChipId(), HEX) + "\",";
  json += "\"freeHeap\":" + String(ESP.getFreeHeap());
  json += "}";

  server.send(200, "application/json", json);
}

// FIX (CORS): every route above is registered with HTTP_GET only, so an
// OPTIONS preflight request to e.g. /light/on doesn't match any handler
// and used to fall through to the library's default 404 responder, which
// never sends Access-Control-Allow-Origin. The browser then blocks the
// real request with a CORS error even though the GET handler itself was
// fine. This catch-all answers OPTIONS with 204 + CORS headers for any
// path, and still adds CORS headers to genuine 404s.
//
// It also doubles as the static file server: rather than
// server.serveStatic(), this streams files straight from LittleFS in
// small 512-byte chunks with a yield() between each one (see
// streamFileIfExists() below) — memory usage stays flat no matter how
// big index.html/dashboard.html get, instead of ever pulling the whole
// file into a String/buffer in RAM, and the yields keep the transfer
// from getting interrupted mid-send on larger files.
String getContentType(const String& path) {
  if (path.endsWith(".html")) return "text/html";
  if (path.endsWith(".css")) return "text/css";
  if (path.endsWith(".js")) return "application/javascript";
  if (path.endsWith(".json")) return "application/json";
  if (path.endsWith(".png")) return "image/png";
  if (path.endsWith(".jpg") || path.endsWith(".jpeg")) return "image/jpeg";
  if (path.endsWith(".svg")) return "image/svg+xml";
  if (path.endsWith(".ico")) return "image/x-icon";
  return "text/plain";
}

bool streamFileIfExists(String path) {
  if (path.endsWith("/")) path += "index.html";

  if (!LittleFS.exists(path)) return false;

  File file = LittleFS.open(path, "r");
  if (!file) return false;

  sendCorsHeaders();

  // FIX (ERR_CONTENT_LENGTH_MISMATCH): server.streamFile() promised a
  // Content-Length up front, then wrote the body in one internal pass
  // with no yield() in between. On anything but tiny files that can run
  // long enough for the Wi-Fi stack / watchdog to interrupt the transfer
  // partway through, so fewer bytes arrive than the header promised and
  // the browser reports a length mismatch. Sending it manually in small
  // chunks with an explicit yield() after each one gives the ESP8266
  // room to service Wi-Fi/watchdog between writes, so the transfer
  // reliably completes and the byte count matches what was declared.
  server.setContentLength(file.size());
  server.send(200, getContentType(path), "");

  WiFiClient client = server.client();
  uint8_t buf[512];
  while (file.available()) {
    size_t len = file.read(buf, sizeof(buf));
    if (len > 0) {
      client.write(buf, len);
    }
    yield();
  }

  file.close();
  return true;
}

void handleNotFound() {
  if (server.method() == HTTP_OPTIONS) {
    sendCorsHeaders();
    server.send(204);
    return;
  }

  if (fsReady && streamFileIfExists(server.uri())) return;
 

  sendCorsHeaders();
  server.send(404, "text/plain", "Not found");
}

// =================== Device (light/fan/door/heater) control ===================

void setDevice(uint8_t pin, bool on) {
  bool level = ACTIVE_LOW ? !on : on;
  digitalWrite(pin, level ? HIGH : LOW);
}

bool readDevice(uint8_t pin) {
  bool level = digitalRead(pin) == HIGH;
  return ACTIVE_LOW ? !level : level;
}

void registerDevice(const Device& d) {
  String base = "/" + String(d.id);
  uint8_t pin = d.pin;

  server.on(base + "/on", HTTP_GET, [pin]() {
    setDevice(pin, true);
    sendCorsHeaders();
    server.send(200, "text/plain", "ON");
  });

  server.on(base + "/off", HTTP_GET, [pin]() {
    setDevice(pin, false);
    sendCorsHeaders();
    server.send(200, "text/plain", "OFF");
  });

  server.on(base + "/status", HTTP_GET, [pin]() {
    sendCorsHeaders();
    server.send(200, "text/plain", readDevice(pin) ? "ON" : "OFF");
  });
}

// =================== Sensors ===================

void getTemperature() {
  float t = dht.readTemperature();
  if (isnan(t)) {
    sendCorsHeaders();
    server.send(500, "text/plain", "Failed to read DHT22");
    return;
  }
  sendCorsHeaders();
  server.send(200, "text/plain", String(t, 1));
}

void getHumidity() {
  float h = dht.readHumidity();
  if (isnan(h)) {
    sendCorsHeaders();
    server.send(500, "text/plain", "Failed to read DHT22");
    return;
  }
  sendCorsHeaders();
  server.send(200, "text/plain", String(h, 1));
}

// =================== Wi-Fi connect / AP fallback ===================

void startSetupAP() {
  inSetupMode = true;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println();
  Serial.println("Started setup AP:");
  Serial.print("  SSID: ");
  Serial.println(AP_SSID);
  Serial.print("  IP:   ");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, handleSetupRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/info", HTTP_GET, handleInfo);
  server.onNotFound(handleNotFound);
  
  server.begin();
}

bool tryConnectSTA() {
  WiFi.mode(WIFI_STA);

  if (wifiConfig.useStaticIP) {
    IPAddress ip(wifiConfig.ip), gw(wifiConfig.gateway), sn(wifiConfig.subnet);
    WiFi.config(ip, gw, sn);
  }

  WiFi.begin(wifiConfig.ssid, wifiConfig.password);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);

  Serial.print("Connecting to ");
  Serial.print(wifiConfig.ssid);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > WIFI_CONNECT_TIMEOUT_MS) {
      Serial.println();
      Serial.println("Connect timed out.");
      return false;
    }
    delay(400);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("Connected! IP: ");
  Serial.println(WiFi.localIP());
  return true;
}

void setup() {
  Serial.begin(9600);
  EEPROM.begin(EEPROM_SIZE);

  // FIX: previously `return;`'d out of setup() entirely on mount failure,
  // which meant a bad/unformatted filesystem also killed Wi-Fi and every
  // device/sensor route. Now a failed mount only costs you the dashboard
  // files — light/fan/door/heater control and sensors still work.
  fsReady = LittleFS.begin();
  if (!fsReady) {
    Serial.println("LittleFS Mount Failed — dashboard files won't be served, "
                    "but device control will still work.");
  }

  for (uint8_t i = 0; i < deviceCount; i++) {
    pinMode(devices[i].pin, OUTPUT);
    setDevice(devices[i].pin, false);
  }
  dht.begin();

  loadWifiConfig();

  bool connected = false;
  if (strlen(wifiConfig.ssid) > 0) {
    connected = tryConnectSTA();
  } else {
    Serial.println("No saved Wi-Fi credentials.");
  }

  if (connected) {
    inSetupMode = false;

    for (uint8_t i = 0; i < deviceCount; i++) {
      registerDevice(devices[i]);
    }

    server.on("/temperature", HTTP_GET, getTemperature);
    server.on("/humidity", HTTP_GET, getHumidity);
    server.on("/wifi/reset", HTTP_GET, handleWifiReset);
    server.on("/verify", HTTP_GET, handleVerify);
    server.on("/info", HTTP_GET, handleInfo);

    // Everything else — index.html, dashboard.html, public/icons/*, plus
    // OPTIONS preflights and real 404s — is handled by handleNotFound(),
    // which streams matching files from LittleFS instead of using
    // serveStatic(). Registered last so the explicit routes above always
    // win first.
    server.onNotFound(handleNotFound);

    server.begin();
    Serial.println("HTTP Server Started (device mode)");

    if (MDNS.begin(MDNS_HOSTNAME)) {
      MDNS.addService("http", "tcp", 80);
      Serial.print("mDNS responder started: http://");
      Serial.print(MDNS_HOSTNAME);
      Serial.println(".local");
    } else {
      Serial.println("mDNS responder failed to start");
    }
  } else {
    startSetupAP();
  }
}

void loop() {
  server.handleClient();
  MDNS.update();
}
