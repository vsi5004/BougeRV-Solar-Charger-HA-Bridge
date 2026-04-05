#pragma once

// ── BLE ───────────────────────────────────────────────────────────────────────
#define BLE_TARGET_NAME  "ChargePro"
#define SERVICE_UUID     "0000ffe0-0000-1000-8000-00805f9b34fb"
#define CHAR_UUID        "0000ffe1-0000-1000-8000-00805f9b34fb"

// ── Modbus register addresses ─────────────────────────────────────────────────
constexpr uint16_t REG_TELEMETRY         = 0x0101;  // 19 registers — live data
constexpr uint16_t REG_DAILY             = 0x0400;  // 5 registers  — daily stats

// ── Timing ────────────────────────────────────────────────────────────────────
constexpr unsigned long POLL_INTERVAL_MS      = 10000;  // ms between Modbus poll cycles
constexpr unsigned long HEARTBEAT_INTERVAL_MS =  10000;  // ms between Serial heartbeat lines

// ── User Configuration ───────────────────────────────────────────────────────────────────
inline const char* WIFI_SSID   = "YOUR_SSID";
inline const char* WIFI_PASS   = "YOUR_PASSWORD";
inline const char* MQTT_BROKER = "192.168.x.x";
inline constexpr int MQTT_PORT  = 1883;
inline const char* MQTT_USER   = "";
inline const char* MQTT_PASS_  = "";
inline const char* MQTT_PREFIX = "solar";
