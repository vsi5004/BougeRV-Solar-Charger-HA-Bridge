// ════════════════════════════════════════════════════════════════════
//  BougeRV ChargePro MPPT → MQTT Bridge
//  Edit config.h to set your WiFi, MQTT, and topic settings.
// ════════════════════════════════════════════════════════════════════
#include <NimBLEDevice.h>
#include <WiFi.h>
#include "config.h"
#include "status_led.h"
#include "ble_client.h"
#include "mqtt_client.h"

static unsigned long lastHeartMs = 0;


void setup() {
    Serial.begin(115200);
    delay(1000);

    pixelInit();
    setPixel(COL_YELLOW);

    WiFi.mode(WIFI_OFF);  // ensure radio is silent during BLE scan
    delay(200);

    NimBLEDevice::init("esp32-solar");
    bleConnect();

    wifiConnect();
    mqttReconnect();
}

void loop() {
    // WiFi / MQTT keepalive
    if (WiFi.status() != WL_CONNECTED) wifiConnect();
    if (!mqtt.connected()) mqttReconnect();
    mqtt.loop();

    // Modbus polling
    if (bleConnected && pChar && millis() - lastPollMs >= POLL_INTERVAL_MS) {
        lastPollMs = millis();
        if (pollPhase == 0) {
            sendModbus(REG_TELEMETRY, 0x13);  // 19 regs — live data
        } else {
            sendModbus(REG_DAILY, 0x05);      // 5 regs  — daily stats
        }
        pollPhase = (pollPhase + 1) % 2;
    }

    // Serial heartbeat every 10s
    if (millis() - lastHeartMs >= HEARTBEAT_INTERVAL_MS) {
        lastHeartMs = millis();
        Serial.printf("[Heartbeat] uptime=%lus  BLE=%s  MQTT=%s  last data %lus ago\n",
            millis() / 1000,
            bleConnected ? "ok" : "disconnected",
            mqtt.connected() ? "ok" : "disconnected",
            lastDataMs == 0 ? 0 : (millis() - lastDataMs) / 1000);
    }

    // BLE reconnect if dropped
    if (!bleConnected) {
        Serial.println("BLE: lost connection — turning WiFi off for scan...");
        mqtt.disconnect();
        WiFi.mode(WIFI_OFF);
        delay(500);
        bleConnect();
        // wifiConnect() and mqttReconnect() will fire on next iteration
    }

    delay(50);
}