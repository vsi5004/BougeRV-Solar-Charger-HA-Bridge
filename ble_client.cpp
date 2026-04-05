#include <Arduino.h>
#include "ble_client.h"
#include "config.h"
#include "status_led.h"
#include "mqtt_client.h"

NimBLEClient*               pClient      = nullptr;
NimBLERemoteCharacteristic* pChar        = nullptr;
bool                        bleConnected = false;
unsigned long               lastDataMs   = 0;
unsigned long               lastPollMs   = 0;
uint8_t                     pollPhase    = 0;


static uint16_t modbusRTUCRC(const uint8_t* data, size_t len) {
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

void sendModbus(uint16_t startReg, uint8_t count) {
    uint8_t frame[6] = {
        0x01, 0x03,
        (uint8_t)(startReg >> 8), (uint8_t)(startReg & 0xFF),
        0x00, count
    };
    uint16_t crc = modbusRTUCRC(frame, 6);
    uint8_t request[8];
    memcpy(request, frame, 6);
    request[6] = crc & 0xFF;
    request[7] = (crc >> 8) & 0xFF;

    Serial.print("TX: ");
    for (int i = 0; i < 8; i++) Serial.printf("%02x ", request[i]);
    Serial.println();

    pChar->writeValue(request, 8, false);
}

static const char* chargeStatusStr(uint16_t code) {
    switch (code) {
        case 0: return "off";
        case 1: return "activation";
        case 2: return "mppt";
        case 3: return "equalizing";
        case 4: return "boost";
        case 5: return "float";
        case 6: return "current_limiting";
        default: return "unknown";
    }
}

// 0x26 response (19 regs at 0x0101) — live telemetry
static void parseTelemetry(const uint8_t* d) {
    // d[0]=addr d[1]=func d[2]=bytecount, data starts at d[3]
    uint16_t soc         = (d[3]  << 8) | d[4];
    uint16_t batV_raw    = (d[5]  << 8) | d[6];   // ÷10 → V
    uint16_t batA_raw    = (d[7]  << 8) | d[8];   // ÷100 → A
    uint16_t batW        = (d[9]  << 8) | d[10];  // W
    uint8_t  ctrlTemp    = d[11];                  // °C
    uint8_t  batTemp     = d[12];                  // °C
    uint16_t loadV_raw   = (d[13] << 8) | d[14];  // ÷10 → V
    uint16_t loadA_raw   = (d[15] << 8) | d[16];  // ÷100 → A
    uint16_t loadW       = (d[17] << 8) | d[18];  // W
    uint16_t pvV_raw     = (d[19] << 8) | d[20];  // ÷10 → V
    uint16_t pvW         = (d[21] << 8) | d[22];  // W
    uint16_t energyToday = (d[23] << 8) | d[24];  // Wh
    uint16_t statusCode  = (d[27] << 8) | d[28];

    Serial.printf("[Telemetry] SOC=%d%%  Bat=%.1fV %.2fA %dW  Temps=bat%d ctrl%d\n",
        soc, batV_raw/10.0, batA_raw/100.0, batW, batTemp, ctrlTemp);
    Serial.printf("            PV=%.1fV %dW  Load=%.1fV %.2fA %dW  Energy=%dWh  Status=%s\n",
        pvV_raw/10.0, pvW, loadV_raw/10.0, loadA_raw/100.0, loadW,
        energyToday, chargeStatusStr(statusCode));

    pub("battery/soc",         soc,              0);
    pub("battery/voltage",     batV_raw  / 10.0   );
    pub("battery/current",     batA_raw  / 100.0  );
    pub("battery/power",       batW,             0);
    pub("battery/temp",        batTemp,          0);
    pub("controller/temp",     ctrlTemp,         0);
    pub("pv/voltage",          pvV_raw   / 10.0   );
    pub("pv/power",            pvW,              0);
    pub("charge/energy_today", energyToday,      0);
    pub("load/voltage",        loadV_raw / 10.0   );
    pub("load/current",        loadA_raw / 100.0  );
    pub("load/power",          loadW,            0);
    pubStr("charge/status",    chargeStatusStr(statusCode));
}

// 0x0A response (5 regs at 0x0400) — daily stats
static void parseDailyStats(const uint8_t* d) {
    uint16_t chargeEnergy    = (d[3]  << 8) | d[4];   // Wh
    uint16_t dischargeEnergy = (d[5]  << 8) | d[6];   // Wh
    uint16_t maxPower        = (d[7]  << 8) | d[8];   // W
    uint16_t maxVoltage      = (d[9]  << 8) | d[10];  // ÷10 → V
    uint16_t minVoltage      = (d[11] << 8) | d[12];  // ÷10 → V

    Serial.printf("[Daily]     Charge=%dWh  Discharge=%dWh  MaxPwr=%dW  V=%.1f-%.1fV\n",
        chargeEnergy, dischargeEnergy, maxPower,
        minVoltage/10.0, maxVoltage/10.0);

    pub("daily/charge_energy",    chargeEnergy,    0);
    pub("daily/discharge_energy", dischargeEnergy, 0);
    pub("daily/max_power",        maxPower,        0);
    pub("daily/max_voltage",      maxVoltage / 10.0);
    pub("daily/min_voltage",      minVoltage / 10.0);
}


static void notifyCallback(NimBLERemoteCharacteristic* pChr, uint8_t* pData, size_t length, bool isNotify) {
    Serial.printf("RX %d bytes: ", length);
    for (size_t i = 0; i < length; i++) Serial.printf("%02x ", pData[i]);
    Serial.println();

    if (length < 5 || pData[1] != 0x03) return;

    lastDataMs = millis();
    flashPixel(COL_GREEN, COL_BLUE);

    uint8_t byteCount = pData[2];
    if      (byteCount == 0x26 && length >= 41) parseTelemetry(pData);
    else if (byteCount == 0x0A && length >= 13) parseDailyStats(pData);
}


class ClientCallbacks : public NimBLEClientCallbacks {
    void onConnect(NimBLEClient* c) override {
        Serial.println("BLE: connected");
        bleConnected = true;
        setPixel(COL_BLUE);
    }
    void onDisconnect(NimBLEClient* c, int reason) override {
        Serial.printf("BLE: disconnected (reason %d)\n", reason);
        bleConnected = false;
        pChar = nullptr;
        setPixel(COL_RED);
    }
};


bool bleConnect() {
    const int MAX_ATTEMPTS = 3;

    for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
        Serial.printf("BLE: scan attempt %d/%d...\n", attempt, MAX_ATTEMPTS);
        setPixel(COL_YELLOW);

        NimBLEScan* pScan = NimBLEDevice::getScan();
        pScan->setActiveScan(true);
        pScan->clearResults();
        NimBLEScanResults results = pScan->getResults(10 * 1000);

        const NimBLEAdvertisedDevice* target = nullptr;
        for (int i = 0; i < results.getCount(); i++) {
            const NimBLEAdvertisedDevice* dev = results.getDevice(i);
            if (dev->getName() == BLE_TARGET_NAME) { target = dev; break; }
        }

        if (!target) {
            Serial.println("BLE: not found in scan");
            if (attempt < MAX_ATTEMPTS) delay(2000);
            continue;
        }

        pScan->stop();
        delay(200);

        if (pClient) { NimBLEDevice::deleteClient(pClient); pClient = nullptr; }
        pClient = NimBLEDevice::createClient();
        pClient->setClientCallbacks(new ClientCallbacks(), false);
        pClient->setConnectTimeout(15000);
        pClient->setConnectionParams(16, 16, 0, 200);

        if (!pClient->connect(target)) {
            Serial.printf("BLE: connect failed (attempt %d)\n", attempt);
            if (attempt < MAX_ATTEMPTS) delay(2000);
            continue;
        }

        NimBLERemoteService* pSvc = pClient->getService(SERVICE_UUID);
        if (!pSvc) { Serial.println("BLE: service not found"); continue; }

        pChar = pSvc->getCharacteristic(CHAR_UUID);
        if (!pChar) { Serial.println("BLE: characteristic not found"); continue; }

        if (!pChar->subscribe(true, notifyCallback)) {
            Serial.println("BLE: subscribe FAILED");
            continue;
        }

        Serial.printf("BLE: connected on attempt %d — starting polls\n", attempt);
        pollPhase  = 0;
        lastPollMs = 0;
        setPixel(COL_BLUE);
        return true;
    }

    Serial.println("BLE: all attempts failed");
    setPixel(COL_RED);
    return false;
}
