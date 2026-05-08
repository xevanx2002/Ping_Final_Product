#include <bluefruit.h>

#define SCAN_RATE 300     // Interval of starting a scan
#define SCAN_DUR 200       // Scan duration
#define WINDOW_DUR 5      // Window duration
#define MAX_DEVICES 100    // Max number of unique devices in storage
#define MAX_LEN 32         // Max name length for storage
#define RSSI_LIMIT -65      // RSSI value of -65 equates to about 5-7ft detection

BLEService countService ("f3641400-00b0-4240-ba50-05ca45bf8abc");
BLECharacteristic countChar("f3641401-00b0-4240-ba50-05ca45bf8abc");
BLECharacteristic devListChar("f3641402-00b0-4240-ba50-05ca45bf8abc");

struct Devices {
    uint32_t id;
    int8_t maxRssi;
    char name[MAX_LEN];
    uint16_t manuId;        // Manufacturer ID if present
    uint8_t  manuPrefix[4]; // First 4 bytes after the manufacturer id
    bool manuPresent;
};

struct CountPacket {
    uint32_t timestamp;
    uint16_t total;
};

Devices deviceList[MAX_DEVICES];
uint16_t deviceCount = 0;
uint32_t windowStart = 0;
uint32_t lastScan = 0;

// Function take BLE data and creates a unique device ID from the MAC Address
uint32_t macConvert (const uint8_t* data, uint16_t len) {
    uint32_t convert = 0XFFFFFFFF;
    for (uint16_t i = 0; i < len; i++) {
        convert ^= *data++;
        for (uint8_t j = 0; j < 8; j++) {
            convert = (convert >> 1) ^ (0xEDB88320 & -(convert & 1));
        }
    }
    return ~convert;
}

// Function for creating a unique ID for devices
uint32_t makeID (ble_gap_evt_adv_report_t* report) {
    const uint8_t ADDRESS_BYTES = 6;
    const uint8_t MAX_BYTES = 20;

    uint8_t temp[ADDRESS_BYTES + MAX_BYTES];
    uint8_t count = 0;

    for (uint8_t i = 0; i < ADDRESS_BYTES; i++) {
        temp[(i + 1)] = report->peer_addr.addr[i];
        count++;
    }

    uint8_t advLen = min(report->data.len, MAX_BYTES);
    for (uint8_t j = 0; j < advLen; j++) {
        temp[count] = report->data.p_data[j];
        count++;
    }
    
    return macConvert(temp, count);
}

// Search device list for an existing ID
Devices* findDevice(uint32_t idCheck) {
    for (uint16_t i = 0; i < deviceCount; i++) {
        if (deviceList[i].id == idCheck) {
            return &deviceList[i];
        }
    }

    return NULL;
}

// Extract manufacturer data from BLE transmissions if it present
bool extractManu (ble_gap_evt_adv_report_t* report, uint16_t* inputManuId, uint8_t inputManuPrefix[4]) {
    *inputManuId = 0;
    inputManuPrefix[0] = 0;
    inputManuPrefix[1] = 0;
    inputManuPrefix[2] = 0;
    inputManuPrefix[3] = 0;

    const uint8_t* data = report->data.p_data;
    uint8_t totalLen = report->data.len;
    uint8_t i = 0;
    
    while (i < totalLen) {
        uint8_t fieldLen = data[i];

        if (fieldLen == 0) {
            break;
        }

        if (i + fieldLen >= totalLen) {
            break;
        }

        uint8_t fieldType = data[i + 1];
        const uint8_t* fieldData = &data[i + 2];
        uint8_t fieldDataLen = fieldLen - 1;

        if (fieldType == 0xFF && fieldDataLen >= 2) {
            *inputManuId = (uint16_t)fieldData[0] | ((uint16_t)fieldData[1] << 8);

            for (uint8_t j = 0; j < 4; j++) {
                uint8_t index = 2 + j;
                if (index < fieldDataLen) {
                    inputManuPrefix[j] = fieldData[index];
                }
                else {
                    inputManuPrefix[j] = 0;
                }
            }

            return true;
        }

        i += (fieldLen + 1);
    }

    return false;
}

// Function to extract name of device if possible
bool extractName(ble_gap_evt_adv_report_t* report, char* nameFound, size_t nameLen) {
    if (nameLen == 0) {
        return false;
    }

    nameFound[0] = 0;

    if (Bluefruit.Scanner.parseReportByType(report, BLE_GAP_AD_TYPE_COMPLETE_LOCAL_NAME, (uint8_t*)nameFound, nameLen)) {
        nameFound[nameLen - 1] = 0;
        return true;
    }

    if (Bluefruit.Scanner.parseReportByType(report, BLE_GAP_AD_TYPE_SHORT_LOCAL_NAME, (uint8_t*)nameFound, nameLen)) {
        nameFound[nameLen - 1] = 0;
        return true;
    }

    return false;
}

void scanner(ble_gap_evt_adv_report_t* report) {
    int8_t rssi = report->rssi;

    // Ignore devices that are too far away
    if (rssi < RSSI_LIMIT) {
        Bluefruit.Scanner.resume();
        return;
    }

    uint32_t id = makeID(report);
    Devices* existing = findDevice(id);
    uint16_t manuId = 0;
    uint8_t manuPrefix[4] = {0, 0, 0, 0};
    bool manuPresent = extractManu(report, &manuId, manuPrefix);
    char nameFound[MAX_LEN];
    bool hasName = extractName(report, nameFound, sizeof(nameFound));
    
    // If new device is found
    if (existing == NULL && deviceCount < MAX_DEVICES) {
        deviceList[deviceCount].id = id;
        deviceList[deviceCount].maxRssi = rssi;
        deviceList[deviceCount].manuPresent = manuPresent;
        deviceList[deviceCount].manuId = manuId;

        if (manuPresent) {
            for (uint8_t i = 0; i < 4; i++) {
                deviceList[deviceCount].manuPrefix[i] = manuPrefix[i];
            }
        }
        else {
            for (uint8_t j = 0; j < 4; j++) {
                deviceList[deviceCount].manuPrefix[j] = 0;
            }
        }

        deviceCount++;
    }
    // Device already exists
    else if (existing != NULL) {
        if (rssi > existing->maxRssi) {
            existing->maxRssi = rssi;
        }

        if (existing->name[0] == 0 && hasName) {
            strncpy(existing->name, nameFound, MAX_LEN);
            existing->name[(MAX_LEN - 1)] = 0;
        }

        if (!existing->manuPresent && manuPresent) {
            existing->manuPresent = true;
            existing->manuId = manuId;

            for (uint8_t k = 0; k < 4; k++) {
                existing->manuPrefix[k] = manuPrefix[k];
            }
        }
    }

    Bluefruit.Scanner.resume();
}

// Sends the full device list
void sendList() {
    if (!Bluefruit.connected()) {
        return;
    }

    const uint8_t NAME_BYTES = 8;
    uint8_t packet[12 + NAME_BYTES];

    for (uint16_t i =0; i < deviceCount; i++) {
        uint32_t id = deviceList[i].id;
        int8_t rssi = deviceList[i].maxRssi;
        uint16_t manuId = deviceList[i].manuPresent ? deviceList[i].manuId : 0;

        packet[0] = (uint8_t)(id & 0xFF);
        packet[1] = (uint8_t)((id >> 8) & 0xFF);
        packet[2] = (uint8_t)((id >> 16) & 0xFF);
        packet[3] = (uint8_t)((id >> 24) & 0xFF);
        packet[4] = (uint8_t)rssi;
        packet[5] = (uint8_t)(manuId & 0xFF);
        packet[6] = (uint8_t)((manuId >> 8) & 0xFF);
        packet[7] = deviceList[i].manuPrefix[0];
        packet[8] = deviceList[i].manuPrefix[1];
        packet[9] = deviceList[i].manuPrefix[2];
        packet[10] = deviceList[i].manuPrefix[3];

        uint8_t nameLen = 0;

        if (deviceList[i].name[0] != 0) {
            nameLen = (uint8_t)min((int)strlen(deviceList[i].name), (int)NAME_BYTES);
            memcpy(&packet[12], deviceList[i].name, nameLen);
        }

        packet[11] = nameLen;
        devListChar.notify(packet, (12 + nameLen));
        delay(5);
    }

    // End of packet
    uint8_t endPacket[12];
    memset(endPacket, 0, sizeof(endPacket));
    endPacket[11] = 0xFF;
    devListChar.notify(endPacket, sizeof(endPacket));
}

// Send count of devices
void sendCount() {
    CountPacket packet;
    packet.timestamp = (millis() / 1000);
    packet.total = deviceCount;

    if (Bluefruit.connected()) {
        countChar.notify((uint8_t*)&packet, sizeof(packet));
        sendList();
    }

    // Start new scan window
    deviceCount = 0;
}

void setup() {
    Serial.begin(115200);
    while (!Serial) {
        delay(10);
    }
    
    // Setup Bluefruit for exectution
    Bluefruit.begin();
    Bluefruit.setTxPower(4);
    Bluefruit.setName("BLE-SCANNER");

    // Start main service
    countService.begin();

    // Setting count characteristics
    countChar.setProperties(CHR_PROPS_READ | CHR_PROPS_NOTIFY);
    countChar.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
    countChar.setFixedLen(sizeof(CountPacket));
    countChar.begin();

    // Setting device list characteristics
    devListChar.setProperties(CHR_PROPS_NOTIFY);
    devListChar.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
    devListChar.begin();

    // Activating BLE advertising
    Bluefruit.Advertising.addService(countService);
    Bluefruit.Advertising.setInterval(160, 160);
    Bluefruit.Advertising.start(0);

    // Setting scanner details
    Bluefruit.Scanner.setRxCallback(scanner);
    Bluefruit.Scanner.setInterval(160, 80);
    Bluefruit.Scanner.useActiveScan(true);

    windowStart = millis();
}

// Main function loop
void loop() {
    uint32_t now = millis();

    if ((now - lastScan) >= SCAN_RATE) {
        lastScan = now;
        Bluefruit.Scanner.start(SCAN_DUR);
    }

    if ((now - windowStart) >= (WINDOW_DUR * 1000UL)) {
        sendCount();
        windowStart = now;
    }
}