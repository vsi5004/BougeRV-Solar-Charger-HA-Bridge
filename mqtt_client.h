#pragma once
#include <WiFi.h>
#include <PubSubClient.h>

extern PubSubClient mqtt;

// Publish a float value to MQTT with retain=true.
void pub(const char* subtopic, float value, int decimals = 2);

// Publish a string value to MQTT with retain=true.
void pubStr(const char* subtopic, const char* value);

// Connect (or reconnect) to WiFi. Blocks until connected.
void wifiConnect();

// Connect (or reconnect) to the MQTT broker and publish HA discovery payloads.
void mqttReconnect();

// Publish Home Assistant MQTT Discovery config topics for all sensors.
void publishHADiscovery();
