# BougeRV ChargePro MPPT — BLE Protocol Documentation

Reverse-engineered BLE/Modbus protocol for BougeRV ChargePro MPPT solar charge
controllers (tested on model MS-4840N, 40A). This protocol is shared across
several OEM variants using the same Beken BLE chipset, including devices sold
under the Lumiax, Volt Polska, and BougeRV brands, all using the **ChargePro
2.0** Android/iOS app.

---

## BLE Transport

### Device Identification

| Field | Value |
|---|---|
| Advertised name | `ChargePro` |
| BLE chip | Beken BK-BLE-1.0 (BCM4375B1 host) |
| Firmware | 6.1.2 / 6.3.0 |
| Manufacturer string | `BEKEN SAS` |

### GATT Services

The device exposes several standard and proprietary GATT services. Only one is
relevant for data access:

| Service UUID | Description |
|---|---|
| `0x1800` | Generic Access |
| `0x1801` | Generic Attribute |
| `0x180A` | Device Information |
| `0x180F` | Battery Service |
| `0000ffe0-0000-1000-8000-00805f9b34fb` | **HM-10 UART — data pipe** |
| `f000ffc0-0451-4000-b000-000000000000` | TI OAD (firmware update, ignore) |

### Data Characteristic

All communication happens on a single characteristic within service `0xffe0`:

| Characteristic UUID | Properties | Direction |
|---|---|---|
| `0000ffe1-0000-1000-8000-00805f9b34fb` | Read, Write, Notify | Bidirectional |
| `0000ffe2-0000-1000-8000-00805f9b34fb` | Write, Notify | Not used by app |

**The device is a pure Modbus slave.** It does not push data autonomously. The
client must write Modbus RTU request frames to `0xffe1` and the device responds
via notifications on the same characteristic.

### Connection Procedure

1. Scan for device named `ChargePro`
2. Connect (no pairing required)
3. Subscribe to notifications on `0xffe1` (write `0x0100` to its CCCD,
   descriptor `0x2902`)
4. Begin sending Modbus RTU request frames — the device will respond to each

> **Note:** The device only accepts one BLE connection at a time. Ensure the
> ChargePro app is fully closed before connecting with a third-party client.

---

## Protocol — Modbus RTU over BLE

Standard Modbus RTU frames are written directly to `0xffe1`. Function code
`0x03` (Read Holding Registers) is the only function code observed in normal
operation.

### Request Frame Format

```
[device_addr] [func] [reg_hi] [reg_lo] [count_hi] [count_lo] [crc_lo] [crc_hi]
```

| Byte | Value | Description |
|---|---|---|
| 0 | `0x01` | Device address |
| 1 | `0x03` | Function: Read Holding Registers |
| 2–3 | e.g. `0x01 0x01` | Start register (big-endian) |
| 4–5 | e.g. `0x00 0x13` | Register count (big-endian) |
| 6–7 | CRC | Modbus CRC-16 (little-endian) |

### Response Frame Format

```
[device_addr] [func] [byte_count] [data...] [crc_lo] [crc_hi]
```

| Byte | Value | Description |
|---|---|---|
| 0 | `0x01` | Device address |
| 1 | `0x03` | Function echo |
| 2 | N | Byte count (= register count × 2) |
| 3..N+2 | — | Register data, big-endian 16-bit words |
| N+3..N+4 | CRC | Modbus CRC-16 (little-endian) |

### CRC Calculation

Standard Modbus CRC-16 (polynomial `0xA001`, init `0xFFFF`), appended
little-endian:

```cpp
uint16_t modbusRTUCRC(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) crc = (crc >> 1) ^ 0xA001;
            else crc >>= 1;
        }
    }
    return crc;
}
```

---

## Register Map

### Region 1 — Live Telemetry (`0x0101`, count `0x13` = 19 registers)

Request frame: `01 03 01 01 00 13 54 3B`

Response byte count: `0x26` (38 bytes). Response data starts at byte offset 3.

| Offset (bytes) | Register | Field | Scale | Unit | Notes |
|---|---|---|---|---|---|
| 3–4 | 0x0101 | Battery SOC | ÷1 | % | 0–100 |
| 5–6 | 0x0102 | Battery voltage | ÷10 | V | e.g. `0x0114` = 27.6V |
| 7–8 | 0x0103 | Battery current | ÷100 | A | charge current into battery |
| 9–10 | 0x0104 | Battery power | ÷1 | W | |
| 11 | 0x0105 high byte | Controller temperature | ÷1 | °C | |
| 12 | 0x0105 low byte | Battery temperature | ÷1 | °C | |
| 13–14 | 0x0106 | Load voltage | ÷10 | V | |
| 15–16 | 0x0107 | Load current | ÷100 | A | |
| 17–18 | 0x0108 | Load power | ÷1 | W | |
| 19–20 | 0x0109 | PV voltage | ÷10 | V | |
| 21–22 | 0x010A | PV power | ÷1 | W | instantaneous |
| 23–24 | 0x010B | Charge energy today | ÷1 | Wh | resets at midnight |
| 25–26 | 0x010C | (reserved) | — | — | observed as 0 |
| 27–28 | 0x010D | Charge status code | ÷1 | — | see table below |
| 29–30 | 0x010E | (reserved) | — | — | |
| 31–32 | 0x010F | (reserved) | — | — | |
| 33–34 | 0x0110 | (reserved) | — | — | |
| 35–36 | 0x0111 | (reserved) | — | — | |
| 37–38 | 0x0112 | (reserved) | — | — | |

#### Charge Status Codes

| Code | String | Description |
|---|---|---|
| 0 | `off` | Night / no solar input |
| 1 | `activation` | Startup / waking |
| 2 | `mppt` | MPPT charging |
| 3 | `equalizing` | Equalizing charge |
| 4 | `boost` | Boost charge |
| 5 | `float` | Float charge |
| 6 | `current_limiting` | Input current limiting |

---

### Region 2 — Daily Statistics (`0x0400`, count `0x05` = 5 registers)

Request frame: `01 03 04 00 00 05 84 F9`

Response byte count: `0x0A` (10 bytes). Response data starts at byte offset 3.

| Offset (bytes) | Register | Field | Scale | Unit |
|---|---|---|---|---|
| 3–4 | 0x0400 | Charge energy today | ÷1 | Wh |
| 5–6 | 0x0401 | Discharge energy today | ÷1 | Wh |
| 7–8 | 0x0402 | Max charge power today | ÷1 | W |
| 9–10 | 0x0403 | Highest battery voltage today | ÷10 | V |
| 11–12 | 0x0404 | Lowest battery voltage today | ÷10 | V |

---

### Region 3 — Configuration / Thresholds (`0x0200`, count `0x15` = 21 registers)

Request frame: `01 03 02 00 00 15 85 BD`

Response byte count: `0x2A` (42 bytes). This region contains charge voltage
thresholds, battery type settings, and load control parameters. The values are
static (set via the app) and do not change during normal operation. Full
decoding of this region is pending — contributions welcome.

---

### Additional Regions (observed, not fully decoded)

During initial scan the following were observed to contain data:

| Start register | Observed content |
|---|---|
| `0x0000` | Appears to contain model name string: `MS-4840N` in ASCII |
| `0x0008` | Partial ASCII strings, possibly firmware info |
| `0x0018` | Single non-zero value, possibly max charge voltage |

---

## Polling Strategy

The recommended polling pattern (as used by the ChargePro app) is:

1. Poll live telemetry (`0x0101`) every ~5 seconds
2. Poll daily stats (`0x0400`) every ~5 seconds, interleaved with telemetry
3. Poll config (`0x0200`) once on connect (values are static)

```
t=0s   → send 0x0101 request → receive telemetry response
t=5s   → send 0x0400 request → receive daily stats response
t=10s  → send 0x0101 request → receive telemetry response
t=15s  → send 0x0400 request → receive daily stats response
...
```

---

## Example Frames

### Telemetry Request
```
01 03 01 01 00 13 54 3B
```

### Telemetry Response (annotated)
```
01 03 26 00 64 01 14 00 17 00 04 14 11 00 00 00 00 00 00 01 BD 00 1B 00 5D 00 00 00 05 ...
         ^SOC  ^BatV  ^BatA  ^BatW ^CT ^BT ^LoadV ^LoadA ^LoadW ^PVV  ^PVW  ^Engy     ^Status
         100%  27.6V  0.23A  4W   20C 17C  0.0V   0.0A   0W    44.5V 27W   93Wh      float
```

### Daily Stats Request
```
01 03 04 00 00 05 84 F9
```

### Daily Stats Response (annotated)
```
01 03 0A 00 5D 00 00 00 1B 01 23 01 0F ...
         ^ChgWh ^DisWh ^MaxW  ^HiV   ^LoV
         93Wh   0Wh    27W    29.1V  27.1V
```

---

## Implementation Notes

### ESP32 (Arduino / NimBLE-Arduino)

Tested on Adafruit QT Py ESP32-S3 with NimBLE-Arduino v2.4.0. Key points:

- Use `NimBLEScan::getResults(ms)` — takes **milliseconds** in v2.x, not seconds
- Call `pScan->clearResults()` before each scan attempt to avoid stale results
- Call `pScan->stop()` + `delay(200)` before `pClient->connect()`
- Delete and recreate the client on each reconnect attempt:
  ```cpp
  NimBLEDevice::deleteClient(pClient);
  pClient = NimBLEDevice::createClient();
  ```
- `setClientCallbacks(cb, false)` — the second argument `false` prevents NimBLE
  from deleting the client object on disconnect (important for reconnect loops)
- Recommended connection parameters: `setConnectionParams(16, 16, 0, 200)`
- Connect timeout: 15000 ms (`setConnectTimeout(15000)`)
- Retry up to 3 attempts with a 2 s delay between failures
- The BLE scan will fail when WiFi is active on ESP32-S3 due to radio
  coexistence. Solutions:
  - Call `WiFi.mode(WIFI_OFF)` before scanning; call `WiFi.mode(WIFI_STA)` +
    `WiFi.begin(...)` after BLE connects
  - On reconnect: disconnect MQTT, call `WiFi.mode(WIFI_OFF)`, scan/reconnect
    BLE, then let WiFi/MQTT reconnect on the next loop iteration
  - Use a PoE Ethernet board (e.g. LILYGO T-ETH-POE) to eliminate the conflict
- Subscribe to notifications on `0xffe1` before sending any requests
- Write requests to `0xffe1` (same characteristic as notifications)
- `0xffe2` is not used by the app

### Python (bleak)

The same approach works on Linux/macOS/Windows with the `bleak` library. Note
that BlueZ on Linux can be unreliable for BLE central role — macOS or Windows
may give a more stable experience for development.

---

## Verification

All register definitions were verified against live data captured simultaneously
from the ChargePro Android app (Android HCI snoop log, Wireshark) and cross-
referenced with the real-time display values shown in the app UI.

| Decoded value | App display | Match |
|---|---|---|
| SOC 100% | Battery SOC 100% | ✓ |
| Bat 27.6V | Battery Voltage 27.6V | ✓ |
| Bat 0.17A | Battery Current 0.17A | ✓ |
| Bat 4W | Battery Power 4W | ✓ |
| Controller 20°C | Controller 20°C / 68.0°F | ✓ |
| Battery 17°C | Battery 17°C / 62.6°F | ✓ |
| PV 44.5V | Solar Input 44.5V | ✓ |
| Status float (5) | Status FLOAT | ✓ |
| Energy 93Wh | Charge Amount 93WH | ✓ |
| Max power 27W | Max Charge Power 27W | ✓ |
| High V 29.1V | Highest Voltage 29.1V | ✓ |
| Low V 27.1V | Lowest Voltage 27.1V | ✓ |

---

## Related Projects

- [zNitche/mppt-solar-regulator-btle-communication](https://github.com/zNitche/mppt-solar-regulator-btle-communication)
  — MicroPython implementation for a similar OEM controller (different register
  addresses, same BLE transport)

---

## Contributing

If you have a different BougeRV or ChargePro model and can capture HCI snoop
logs or nRF Connect logs, please open an issue or PR with your findings. Areas
where contributions would be most useful:

- Full decode of the `0x0200` configuration region
- Register map for other models (20A, 60A variants)
- Verification of discharge current register location
- Write commands for load control on/off
