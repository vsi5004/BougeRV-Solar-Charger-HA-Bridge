#include <Arduino.h>
#include <WiFi.h>
#include "mqtt_client.h"
#include "config.h"
#include "status_led.h"

static WiFiClient wifiClient;
PubSubClient      mqtt(wifiClient);


void pub(const char* subtopic, float value, int decimals) {
    if (!mqtt.connected()) return;
    char topic[64], payload[16];
    snprintf(topic, sizeof(topic), "%s/%s", MQTT_PREFIX, subtopic);
    dtostrf(value, 1, decimals, payload);
    mqtt.publish(topic, payload, true);
}

void pubStr(const char* subtopic, const char* value) {
    if (!mqtt.connected()) return;
    char topic[64];
    snprintf(topic, sizeof(topic), "%s/%s", MQTT_PREFIX, subtopic);
    mqtt.publish(topic, value, true);
}


void publishHADiscovery() {
    Serial.println("MQTT: publishing HA discovery...");

    auto pubDisc = [](const char* component, const char* id, const char* name,
                      const char* stateTopic, const char* unit,
                      const char* deviceClass, const char* stateClass = nullptr) {
        char topic[128];
        snprintf(topic, sizeof(topic), "homeassistant/%s/%s/config", component, id);

        char payload[512];
        int len = snprintf(payload, sizeof(payload),
            "{"
            "\"name\":\"%s\","
            "\"state_topic\":\"%s\","
            "\"unique_id\":\"%s\","
            "\"device\":{"
                "\"identifiers\":[\"chargepro_mppt\"],"
                "\"name\":\"ChargePro MPPT\","
                "\"model\":\"MS-4840N\","
                "\"manufacturer\":\"BougeRV\""
            "}",
            name, stateTopic, id);

        if (unit && strlen(unit) > 0)
            len += snprintf(payload + len, sizeof(payload) - len, ",\"unit_of_measurement\":\"%s\"", unit);
        if (deviceClass && strlen(deviceClass) > 0)
            len += snprintf(payload + len, sizeof(payload) - len, ",\"device_class\":\"%s\"", deviceClass);
        if (stateClass && strlen(stateClass) > 0)
            len += snprintf(payload + len, sizeof(payload) - len, ",\"state_class\":\"%s\"", stateClass);

        len += snprintf(payload + len, sizeof(payload) - len, "}");

        bool ok = mqtt.publish(topic, payload, true);
        Serial.printf("  disc: %s → %s (%d bytes) %s\n", topic, ok ? "ok" : "FAILED", len, payload);
        delay(50);  // small gap between publishes
    };

    pubDisc("sensor", "chargepro_bat_soc",        "Battery SOC",              "solar/battery/soc",            "%",        "battery",     "measurement");
    pubDisc("sensor", "chargepro_bat_voltage",     "Battery Voltage",          "solar/battery/voltage",        "V",        "voltage",     "measurement");
    pubDisc("sensor", "chargepro_bat_current",     "Battery Current",          "solar/battery/current",        "A",        "current",     "measurement");
    pubDisc("sensor", "chargepro_bat_power",       "Battery Power",            "solar/battery/power",          "W",        "power",       "measurement");
    pubDisc("sensor", "chargepro_bat_temp",        "Battery Temperature",      "solar/battery/temp",           "\\u00b0C", "temperature", "measurement");
    pubDisc("sensor", "chargepro_ctrl_temp",       "Controller Temperature",   "solar/controller/temp",        "\\u00b0C", "temperature", "measurement");
    pubDisc("sensor", "chargepro_pv_voltage",      "PV Voltage",               "solar/pv/voltage",             "V",        "voltage",     "measurement");
    pubDisc("sensor", "chargepro_pv_power",        "PV Power",                 "solar/pv/power",               "W",        "power",       "measurement");
    pubDisc("sensor", "chargepro_charge_energy",   "Charge Energy Today",      "solar/charge/energy_today",    "Wh",       "energy",      "total_increasing");
    pubDisc("sensor", "chargepro_load_voltage",    "Load Voltage",             "solar/load/voltage",           "V",        "voltage",     "measurement");
    pubDisc("sensor", "chargepro_load_current",    "Load Current",             "solar/load/current",           "A",        "current",     "measurement");
    pubDisc("sensor", "chargepro_load_power",      "Load Power",               "solar/load/power",             "W",        "power",       "measurement");
    pubDisc("sensor", "chargepro_charge_status",   "Charge Status",            "solar/charge/status",          "",         "",            nullptr);
    pubDisc("sensor", "chargepro_daily_charge",    "Daily Charge Energy",      "solar/daily/charge_energy",    "Wh",       "energy",      "total_increasing");
    pubDisc("sensor", "chargepro_daily_discharge", "Daily Discharge Energy",   "solar/daily/discharge_energy", "Wh",       "energy",      "total_increasing");
    pubDisc("sensor", "chargepro_daily_maxpwr",    "Daily Max Power",          "solar/daily/max_power",        "W",        "power",       "measurement");
    pubDisc("sensor", "chargepro_daily_maxvolt",   "Daily Max Voltage",        "solar/daily/max_voltage",      "V",        "voltage",     "measurement");
    pubDisc("sensor", "chargepro_daily_minvolt",   "Daily Min Voltage",        "solar/daily/min_voltage",      "V",        "voltage",     "measurement");

    Serial.println("MQTT: discovery published");
}


void wifiConnect() {
    setPixel(COL_YELLOW);
    Serial.printf("WiFi: connecting to %s\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);  // re-enable radio (may have been turned off for BLE scan)
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
    Serial.printf("\nWiFi: connected, IP=%s\n", WiFi.localIP().toString().c_str());
}

void mqttReconnect() {
    mqtt.setBufferSize(512);
    mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    while (!mqtt.connected()) {
        Serial.print("MQTT: connecting...");
        if (mqtt.connect("esp32-solar", MQTT_USER, MQTT_PASS_)) {
            Serial.println("connected");
            publishHADiscovery();
        } else {
            Serial.printf("failed (rc=%d), retry in 5s\n", mqtt.state());
            setPixel(COL_RED);
            delay(5000);
        }
    }
    setPixel(COL_BLUE);
}
