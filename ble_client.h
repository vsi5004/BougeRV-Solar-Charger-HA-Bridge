#pragma once
#include <NimBLEDevice.h>

extern NimBLEClient*               pClient;
extern NimBLERemoteCharacteristic* pChar;
extern bool                        bleConnected;
extern unsigned long               lastDataMs;
extern unsigned long               lastPollMs;
extern uint8_t                     pollPhase;

// Scan for and connect to the ChargePro device, subscribe for notifications.
// Returns true on success. Retries up to 3 times.
bool bleConnect();

// Build and transmit a Modbus RTU read-holding-registers request.
void sendModbus(uint16_t startReg, uint8_t count);
