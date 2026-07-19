# WeSense — User Manual

A self-hosted smart-home dashboard for ESP8266: control four relay/GPIO devices (Light, Fan, Door, Heater), monitor temperature and humidity from a DHT22 sensor, and set it up on any Wi-Fi network without editing code.

---

## 1. What You're Working With

WeSense has three parts, all running **on the ESP8266 itself** — no external server or hosting required:

| Part | File | Purpose |
|---|---|---|
| Firmware | `WeSense_ESP8266.ino` | Runs the web server, controls devices, reads sensors, handles Wi-Fi setup |
| Connect page | `index.html` | The page you land on; finds/verifies the device |
| Dashboard | `dashboard.html` | Controllers, live temperature/humidity chart, gauges |

The firmware serves both HTML pages itself from its onboard flash (LittleFS), so once it's flashed, everything lives on the device.

---

## 2. Hardware You'll Need

- An ESP8266 board (NodeMCU, Wemos D1 Mini, or similar)
- A DHT22 temperature/humidity sensor
- Up to 4 relay modules or GPIO-driven loads (for Light, Fan, Door, Heater — use only as many as you need)
- USB cable + a computer with the Arduino IDE

### Default pin mapping

| Device | GPIO (NodeMCU label) |
|---|---|
| Light | D2 |
| Fan | D1 |
| Door | D3 |
| Heater | D5 |
| DHT22 data | D4 |

You can change any of these in the firmware's `devices[]` array near the top of the file. D4 is reserved for the DHT22 — avoid reusing it.

### Relay wiring note

Most cheap 1/2/4-channel relay boards are **active LOW** (they switch ON when the GPIO pin goes LOW, not HIGH). The firmware defaults to `ACTIVE_LOW = false`. If your relay clicks "backwards" — ON when the dashboard says OFF — change this line near the top of the sketch:

```cpp
const bool ACTIVE_LOW = true;
```

---

## 3. Arduino IDE Setup

1. **Install the ESP8266 board package** (if you haven't already): File → Preferences → Additional Board URLs → add `http://arduino.esp8266.com/stable/package_esp8266com_index.json`, then Tools → Board → Boards Manager → install "esp8266".
2. **Install the DHT sensor library**: Sketch → Include Library → Manage Libraries → search "DHT sensor library" (by Adafruit) → Install (it will ask to also install "Adafruit Unified Sensor" — accept).
3. Everything else (`ESP8266WiFi`, `ESP8266WebServer`, `ESP8266mDNS`, `EEPROM`, `LittleFS`) ships with the ESP8266 board package — no separate install needed.
4. **Install the LittleFS upload tool** for your IDE version:
   - **Arduino IDE 1.x**: install the "ESP8266 LittleFS Data Upload" plugin (drop the `.jar` into `<sketchbook>/tools/ESP8266LittleFS/tool/`, restart the IDE — it appears under Tools).
   - **Arduino IDE 2.x**: install the community "arduino-littlefs-upload" extension from the IDE's extension manager, or via VS Code if you're using PlatformIO.

---

## 4. Flashing the Device

### 4.1 Set up the file structure

Next to your `.ino` file, create a `data/` folder containing:

```
YourSketchFolder/
├── WeSense_ESP8266.ino
└── data/
    ├── index.html
    ├── dashboard.html
    └── public/
        └── icons/
            ├── led.png
            ├── fan.png
            ├── door.png
            ├── heater.png
            ├── chart.png
            ├── home.png
            ├── temperature.png
            ├── temperature-control.png
            ├── sleep-mode.png
            └── light-mode.png
```

Download matching PNG icons (e.g. from flaticon.com) and save them under these exact filenames, or edit the `icon` paths in `dashboard.html`'s `controllers` array to match whatever you use.

### 4.2 Flash the sketch

1. Select your board under Tools → Board, and the correct COM/serial port.
2. Click Upload. This flashes the firmware only — not the dashboard files yet.

### 4.3 Flash the filesystem (dashboard files)

1. **Close the Serial Monitor** if it's open (it locks the port).
2. Tools → "ESP8266 LittleFS Data Upload" (1.x) or the equivalent command in 2.x/PlatformIO.
3. Wait for it to finish — this uploads everything in `data/` to the device's flash.

Both steps are separate uploads. If you only flash the sketch, the device will control your relays fine over its raw IP, but visiting its address in a browser will 404 until the filesystem is also flashed.

---

## 5. First-Time Wi-Fi Setup

On first boot (or any time it has no saved Wi-Fi credentials), the ESP8266 creates its own network instead of trying to guess your router's details.

1. On your phone or laptop, open Wi-Fi settings and connect to the network:
   - **SSID:** `WeSense-Setup`
   - **Password:** `wesense123`
2. Open a browser and go to `http://192.168.4.1`.
3. You'll see a **Wi-Fi Setup** page with a device-info panel at the top (showing the setup network's IP and the device's MAC address — useful if you want to reserve that MAC a fixed IP on your router later).
4. Fill in:
   - **Router SSID** — your home Wi-Fi network name
   - **Router Password**
   - *(Optional)* check **Use a static IP** and fill in Device IP / Gateway / Subnet Mask if you don't want to rely on DHCP
5. Tap **Save & Connect**. The device saves your credentials and reboots.
6. If it connects successfully, it joins your home network and starts serving the dashboard there instead. If it can't connect within 15 seconds (wrong password, router out of range, etc.), it automatically falls back to `WeSense-Setup` mode so you can try again — you're never locked out.

---

## 6. Everyday Use

### 6.1 Finding the dashboard

Once connected to your router, reach the device at:

- `http://<its-ip-address>` — check Serial Monitor for the exact IP right after boot (`Connected! IP: ...`), or
- `http://wesense.local` — works on most desktop browsers and iOS, but **is unreliable on Android Chrome and on Windows without Bonjour installed**. If it doesn't resolve, use the numeric IP instead.

Visiting either address shows the **connect page** first. If you're already browsing directly to the device (not a page hosted somewhere else), it auto-detects and verifies itself, then drops you straight into the dashboard — no typing required.

### 6.2 The dashboard

- **Controllers card** — four buttons (Light, Fan, Door, Heater). Tap to toggle. Color is the state indicator: a red tint means OFF, a green tint means ON. The card also polls the device every 2 seconds to stay in sync if something was toggled another way.
- **Environment card** — live temperature (°C) and humidity (%) gauges, updating every 2 seconds.
- **Chart** — rolling history (last 30 readings) of temperature and humidity.
- **Theme toggle** (top right) — switches between dark and light mode.
- **⚙️ Settings icon** (top right) — opens a small modal to change the device's saved IP address, in case it ever changes (e.g. after a router reboot reassigns a new DHCP lease).

### 6.3 Resetting Wi-Fi credentials

If you need to move the device to a different network, visit:

```
http://<device-ip>/wifi/reset
```

This wipes the saved SSID/password and reboots the device back into `WeSense-Setup` mode — start again from **Section 5**.

---

## 7. API Reference

Useful if you want to script against the device directly, or build your own front end.

| Endpoint | Method | Returns |
|---|---|---|
| `/<device>/on` | GET | `ON` — turns a device on. `<device>` is `light`, `fan`, `door`, or `heater` |
| `/<device>/off` | GET | `OFF` — turns a device off |
| `/<device>/status` | GET | `ON` or `OFF` — current state |
| `/temperature` | GET | Current temperature reading (°C, 1 decimal) |
| `/humidity` | GET | Current humidity reading (%, 1 decimal) |
| `/verify` | GET | `{"device":"WeSense","ip":"..."}` — confirms this is a WeSense device |
| `/info` | GET | `{"mode","ssid","ip","mac","chipId","freeHeap"}` — device diagnostics |
| `/wifi/reset` | GET | Clears saved Wi-Fi credentials and reboots into setup mode |

All routes send permissive CORS headers, so they can be called from a browser page hosted anywhere, not just from the device's own dashboard.

---

## 8. Customization

### Adding a 5th device

In `dashboard.html`, add an entry to the `controllers` array:

```js
{ id: "pump", name: "Pump", icon: "./public/icons/pump.png" }
```

In the `.ino` file, add a matching entry (with a free GPIO pin) to the `devices[]` array:

```cpp
{ "pump", D6 }
```

Re-flash both the sketch and the filesystem, and it appears automatically — no other code changes needed.

### Changing the setup network name/password

Edit these two lines near the top of the `.ino` file:

```cpp
#define AP_SSID "WeSense-Setup"
#define AP_PASSWORD "wesense123"   // must be 8+ characters, or "" for an open network
```

---

## 9. Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| Browser shows a blank page or 404 at the device's IP | Filesystem (data/) wasn't flashed, or `index.html`/`dashboard.html` aren't named exactly that | Re-run the LittleFS upload; double-check filenames |
| `ERR_CONNECTION_REFUSED` | Device fell back to setup mode, or you're using a stale/wrong IP | Check Serial Monitor for the current IP; try it directly instead of `.local` |
| `wesense.local` doesn't load | mDNS not supported on your device/browser (common on Android Chrome, Windows without Bonjour) | Use the numeric IP shown on Serial Monitor instead |
| Controllers don't reflect real device state | Relay is wired active-low | Set `ACTIVE_LOW = true` in the sketch |
| CORS error in browser console | Old firmware without the `/verify` route or OPTIONS handling | Re-flash the latest sketch version |
| Temperature/humidity show nothing or an error | DHT22 wiring issue, or wrong `DHTPIN`/`DHTTYPE` | Check wiring; confirm `DHTTYPE` matches your sensor (DHT11 vs DHT22) |
| Device won't connect to your router at all | Wrong password, 5GHz-only network (ESP8266 is 2.4GHz only), or router client isolation | Re-run setup with correct 2.4GHz credentials; check router settings |

---

## 10. Quick Reference Card

- **Setup network:** `WeSense-Setup` / `wesense123` → `http://192.168.4.1`
- **Reset Wi-Fi:** `http://<device-ip>/wifi/reset`
- **Dashboard:** `http://<device-ip>` or `http://wesense.local`
- **Default pins:** Light=D2, Fan=D1, Door=D3, Heater=D5, DHT22=D4
