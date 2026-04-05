# BougeRV ChargePro MPPT → Home Assistant Bridge

An Arduino sketch for **Adafruit ESP32-S3 boards** that connects to a BougeRV ChargePro MPPT solar charge controller over BLE, polls it for live data using the Modbus RTU protocol, and publishes all readings to an MQTT broker. Home Assistant auto-discovers all sensors via MQTT Discovery.

---

## Compatibility

This project works with any MPPT solar charge controller that uses the **ChargePro 2.0** Android/iOS app. These devices share the same BLE UART (HM-10 / `0xffe1`) + Modbus RTU protocol across several OEM brands:

- **BougeRV** (tested on MS-4840N 40A)
- **Lumiax**
- **Volt Polska**
- Other Beken BLE chip-based variants with the "ChargePro" BLE device name

> If your charger shows up as `ChargePro` in Bluetooth and is controlled by the ChargePro app, this sketch will likely work.

---

## What You Get in Home Assistant

18 sensors auto-discovered via MQTT Discovery, grouped under a single **ChargePro MPPT** device:

| Sensor | Unit | Notes |
|--------|------|-------|
| Battery SOC | % | State of charge |
| Battery Voltage | V | |
| Battery Current | A | |
| Battery Power | W | |
| Battery Temperature | °C | |
| Controller Temperature | °C | |
| PV Voltage | V | Solar panel input |
| PV Power | W | |
| Charge Energy Today | Wh | Resets daily |
| Charge Status | — | `off` / `mppt` / `float` / `boost` / etc. |
| Load Voltage | V | DC output load |
| Load Current | A | |
| Load Power | W | |
| Daily Charge Energy | Wh | |
| Daily Discharge Energy | Wh | |
| Daily Max Charge Power | W | |
| Daily Highest Battery Voltage | V | |
| Daily Lowest Battery Voltage | V | |

---

## Hardware Required

- Any **Adafruit ESP32-S3** board with an onboard NeoPixel — for example:
  - [QT Py ESP32-S3](https://www.adafruit.com/product/5426) *(recommended — compact, easy to hide)*
  - [Feather ESP32-S3](https://www.adafruit.com/product/5477)
  - [ESP32-S3 TFT Feather](https://www.adafruit.com/product/5483)
- USB-C cable for flashing
- WiFi network with an MQTT broker (e.g. Mosquitto add-on in Home Assistant)

The NeoPixel is used as a status indicator and is fully optional. The sketch detects at compile time whether the board defines `PIN_NEOPIXEL` — if not, all LED calls become no-ops and everything else works normally. This means the sketch will compile and run on **any ESP32-S3 board**, or even other ESP32 variants, as long as the board package provides the standard WiFi/BLE APIs.

The ESP32-S3 sits within BLE range of your charge controller (typically up to ~10 m) and connects to your WiFi/MQTT broker. No wiring to the charger is needed — it's all wireless.

---

## Prerequisites

### Arduino IDE Setup

1. Install [Arduino IDE 2.x](https://www.arduino.cc/en/software)
2. Add the ESP32 board package — in **File → Preferences → Additional Board Manager URLs** add:
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
3. In **Tools → Board → Board Manager**, install **esp32 by Espressif Systems**
4. Select your board under **Tools → Board → esp32** (e.g. `Adafruit QT Py ESP32-S3`)

### Required Libraries

Install via **Sketch → Include Library → Manage Libraries**:

| Library | Author | Version | Required |
|---------|--------|---------|----------|
| NimBLE-Arduino | h2zero | 2.4.0+ | Yes |
| PubSubClient | Nick O'Leary | any recent | Yes |
| Adafruit NeoPixel | Adafruit | any recent | Optional* |

*The NeoPixel library is only needed on boards that have `PIN_NEOPIXEL` defined (all Adafruit ESP32-S3 boards). On other boards it can be omitted entirely.

---

## Configuration

Open `config.h` and edit the user configuration block at the bottom:

```cpp
inline const char* WIFI_SSID   = "YOUR_SSID";    // Your WiFi network name
inline const char* WIFI_PASS   = "YOUR_PASSWORD"; // Your WiFi password
inline const char* MQTT_BROKER = "192.168.x.x";  // IP of your MQTT broker
inline constexpr int MQTT_PORT  = 1883;           // MQTT port (default 1883)
inline const char* MQTT_USER   = "";             // MQTT username (blank if none)
inline const char* MQTT_PASS_  = "";             // MQTT password (blank if none)
inline const char* MQTT_PREFIX = "solar";        // Topic prefix
```

The poll interval and heartbeat interval are also adjustable in `config.h`:

```cpp
constexpr unsigned long POLL_INTERVAL_MS      = 10000;  // ms between Modbus polls
constexpr unsigned long HEARTBEAT_INTERVAL_MS = 10000;  // ms between Serial status lines
```

Everything else — BLE device name, UUIDs, Modbus register addresses — should not need to be changed.

---

## Flashing

1. Plug in your ESP32-S3 board via USB-C
2. Select the correct board under **Tools → Board** and port under **Tools → Port**
3. Click **Upload**

On first boot the NeoPixel will turn **yellow** while scanning for the BLE device. Make sure the **ChargePro app is closed** on your phone — the charger only allows one BLE connection at a time.

---

## NeoPixel Status Indicator

| Color | Meaning |
|-------|---------|
| Yellow (pulsing) | Scanning for BLE device / connecting to WiFi |
| Blue solid | BLE connected, waiting for next poll |
| Green flash | Data received successfully |
| Red | Error — BLE disconnected or MQTT unreachable |

---

## MQTT Topics

All topics are prefixed with `solar/` (configurable via `MQTT_PREFIX`). All values are published with `retain = true`.

```
solar/battery/soc
solar/battery/voltage
solar/battery/current
solar/battery/power
solar/battery/temp
solar/controller/temp
solar/pv/voltage
solar/pv/power
solar/charge/energy_today
solar/charge/status
solar/load/voltage
solar/load/current
solar/load/power
solar/daily/charge_energy
solar/daily/discharge_energy
solar/daily/max_power
solar/daily/max_voltage
solar/daily/min_voltage
```

---


## How It Works

The charger exposes a standard **Modbus RTU slave** interface tunnelled over a BLE UART characteristic (`0xffe1` on service `0xffe0`). The ESP32-S3 acts as the Modbus master:

1. **BLE scan** — finds the device named `ChargePro`
2. **Connect & subscribe** — subscribes to BLE notifications on `0xffe1`
3. **Poll loop** — alternates every `POLL_INTERVAL_MS` between two register reads:
   - `0x0101` (19 registers) — live telemetry (voltage, current, power, SOC, temps, status)
   - `0x0400` (5 registers) — daily stats (accumulated energy, min/max voltage)
4. **Parse response** — decodes big-endian 16-bit Modbus registers into engineering values
5. **Publish to MQTT** — sends each value to its topic with `retain = true`

WiFi is disabled during BLE scanning (the ESP32-S3 shares a single 2.4 GHz radio) and re-enabled once BLE is connected. If BLE drops, the sketch disables WiFi, re-scans, reconnects, and then re-enables WiFi/MQTT automatically.

For the full reverse-engineered protocol documentation see [chargepro-ble-protocol.md](chargepro-ble-protocol.md).

---

## Home Assistant MQTT Broker

If you don't already have an MQTT broker, the easiest option is the **Mosquitto broker** add-on:

1. In Home Assistant go to **Settings → Add-ons → Add-on Store**
2. Install **Mosquitto broker**
3. Create a dedicated user under **Settings → People → Users** for the ESP32 (optional but recommended)
4. Set `MQTT_BROKER` to your Home Assistant IP, and `MQTT_USER` / `MQTT_PASS_` if using authentication

Once the ESP32 connects and publishes discovery payloads, the sensors will appear automatically under **Settings → Devices & Services → MQTT**.

---

## Troubleshooting

**BLE not finding device**
- Close the ChargePro app completely on all phones/tablets — the charger only allows one client
- Reduce distance between ESP32 and charger
- Check Serial Monitor (115200 baud) for scan output

**MQTT not connecting**
- Verify the broker IP and port
- Check firewall rules on your router/HA host
- Confirm the MQTT broker is running (`mosquitto` service/add-on)

**Sensors not appearing in Home Assistant**
- Enable MQTT integration in HA if not already done
- Check that `retain = true` is supported by your broker (Mosquitto supports it by default)
- Watch the Serial Monitor — it prints every discovery payload and whether it was accepted

**Data looks wrong / fixed at zero**
- Open Serial Monitor and watch for `RX` lines — you should see raw hex bytes arriving
- The sketch prints parsed telemetry values every poll cycle for easy verification

**Device appears stuck / no output**
- The sketch prints a `[Heartbeat]` line every 10 seconds (configurable via `HEARTBEAT_INTERVAL_MS` in `config.h`) regardless of BLE or MQTT state — if you see heartbeats but no data, BLE is connecting but no Modbus responses are arriving
- If you see no heartbeats at all, the sketch has crashed or the board isn't running — reflash and check Serial Monitor immediately after boot

---

## License

MIT License — see [LICENSE](LICENSE) for details.

Contributions welcome. If you have a different ChargePro-compatible charger model and can confirm it works (or identify register differences), please open an issue or PR.
