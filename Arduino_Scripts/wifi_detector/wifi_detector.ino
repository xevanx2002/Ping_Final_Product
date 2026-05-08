#include <WiFi.h>
#include "esp_wifi.h"

#define MAX_DEVICES 300        // Max number of unique devices in storage
#define MAC_LEN 6              // MAC Address Length
#define CHANNEL_HOP 400        // Channel hops duration
#define DEVICE_TTL 12000       // Time to live for each device from detection
#define REPORT_INTERVAL 1000   // Interval of printing information
#define RSSI_LIMIT -100         // RSSI value of -65 equates to about 5-7ft detection

const uint8_t CHANNELS[] = {1, 6, 11};
const uint8_t NUM_CHANNELS = sizeof(CHANNELS) / sizeof(CHANNELS[0]);

struct WifiDevice {
  uint8_t macAddr[MAC_LEN];    // Storage for device's MAC Address
  int8_t lastRssi;             // Current RSSI Value on detection
  uint8_t channel;             // Channel frequency device detected on
  uint32_t lastSeen;
  bool active;
};

// Structure for WIFI Frame Headers
typedef struct {
  uint16_t frameCtrl;
  uint16_t durationID;
  uint8_t addr1[6];
  uint8_t addr2[6];
  uint8_t addr3[6];
  uint16_t seqCtrl;
} wifiFrameHeader;

// Structure for WIFI Packets
typedef struct {
  wifiFrameHeader hdr;
  uint8_t payload[0];
} wifiFullPacket;

WifiDevice devices[MAX_DEVICES];
volatile uint32_t packetCount = 0;
uint32_t lastHop = 0;
uint32_t lastPrint = 0;
uint8_t currentChannelIndex = 0;

// Function that checks if a MAC Address is detected again
bool macEqual(const uint8_t* a, const uint8_t* b) {
  for (uint8_t i = 0; i < MAC_LEN; i++) {
    if (a[i] != b[i]) {
      return false;
    }
  }

  return true;
}

// Function to determine if the MAC Address is the broadcast MAC Address
bool isBroadcastMac(const uint8_t* macAddr) {
  for (uint8_t i = 0; i < MAC_LEN; i++) {
    if (macAddr[i] != 0xFF) {
      return false;
    }
  }

  return true;
}

// Function to check for invalid MAC Addresses
bool isZeroMac(const uint8_t* macAddr) {
  for (uint8_t i = 0; i < MAC_LEN; i++) {
    if (macAddr[i] != 0x00) {
      return false;
    }
  }

  return true;
}

// Function to copy the MAC Address from source
void copyMac(uint8_t* dest, const uint8_t* source) {
  for (uint8_t i = 0; i < MAC_LEN; i++) {
    dest[i] = source[i];
  }
}

void clearDevice(WifiDevice* dev) {
  for (uint8_t i = 0; i < MAC_LEN; i++) {
    dev->macAddr[i] = 0;
  }

  dev->lastRssi = 0;
  dev->channel = 0;
  dev->lastSeen = 0;
  dev->active = false;
}

void clearAllDevices() {
  for (int i = 0; i < MAX_DEVICES; i++) {
    clearDevice(&devices[i]);
  }
}

void macToString(const uint8_t* macAddr, char* out, size_t outSize) {
  snprintf(out, outSize, "%02X:%02X:%02X:%02X:%02X:%02X", 
    macAddr[0], macAddr[1], macAddr[2], macAddr[3], macAddr[4], macAddr[5]
  );
}

WifiDevice* findDevice(const uint8_t* macAddr) {
  for (int i = 0; i < MAX_DEVICES; i++) {
    if(devices[i].active && macEqual(devices[i].macAddr, macAddr)) {
      return &devices[i];
    }
  }

  return NULL;
}

WifiDevice* findEmptySlot() {
  for (int i = 0; i < MAX_DEVICES; i++) {
    if (!devices[i].active) {
      return &devices[i];
    }
  }

  return NULL;
}

void recordDevice(const uint8_t* macAddr, int8_t rssi, uint8_t channel, uint32_t now) {
  if (isBroadcastMac(macAddr) || isZeroMac(macAddr)) {
    return;
  }

  if (rssi < RSSI_LIMIT) {
    return;
  }

  WifiDevice* existing = findDevice(macAddr);

  if (existing != NULL) {
    existing->lastSeen = now;
    existing->lastRssi = rssi;
    existing->channel = channel;
    return;
  }

  WifiDevice* emptySlot = findEmptySlot();

  if (emptySlot != NULL) {
    copyMac(emptySlot->macAddr, macAddr);
    emptySlot->lastSeen = now;
    emptySlot->lastRssi = rssi;
    emptySlot->channel = channel;
    emptySlot->active = true;
  }
}

void expireOldDevices(uint32_t now) {
  for (int i = 0; i < MAX_DEVICES; i++) {
    if (devices[i].active && (now - devices[i].lastSeen > DEVICE_TTL)) {
      clearDevice(&devices[i]);
    }
  }
}

int countActiveDevices(uint32_t now) {
  int count = 0;

  for (int i = 0; i < MAX_DEVICES; i++) {
    if (devices[i].active && (now - devices[i].lastSeen <= DEVICE_TTL)) {
      count++;
    }
  }

  return count;
}

void printActiveDevices(uint32_t now) {
  for (int i = 0; i < MAX_DEVICES; i++) {
    if (devices[i].active && (now - devices[i].lastSeen <= DEVICE_TTL)) {
      char macStr[18];
      macToString(devices[i].macAddr, macStr, sizeof(macStr));

      Serial.printf(" %s RSSI=%d dBm CH=%d age=%lu ms\n", macStr,
        devices[i].lastRssi, devices[i].channel, (now - devices[i].lastSeen));
    }
  }
}

void sendWifiSummary(uint32_t now) {
  int total = countActiveDevices(now);

  Serial.printf(
    "WIFI_COUNT|%lu|%d|%lu|%d\n",
    (now / 1000),
    total,
    packetCount,
    CHANNELS[currentChannelIndex]
  );

  for (int i = 0; i < MAX_DEVICES; i++) {
    if (devices[i].active && ((now - devices[i].lastSeen) <= DEVICE_TTL)) {
      char macStr[18];
      macToString(devices[i].macAddr, macStr, sizeof(macStr));

      Serial.printf(
        "WIFI_DEVICE|%s|%d|%d|%lu\n",
        macStr, devices[i].lastRssi, devices[i].channel, (now - devices[i].lastSeen)
      );
    }
  }

  Serial.println("WIFI_END");
}

void wifiScanner(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT && type != WIFI_PKT_DATA) {
    return;
  }

  const wifi_promiscuous_pkt_t* packet = (wifi_promiscuous_pkt_t*)buf;
  const wifiFullPacket* frame = (wifiFullPacket*)packet->payload;
  const wifiFrameHeader* header = &frame->hdr;

  int8_t rssi = packet->rx_ctrl.rssi;
  uint8_t channel = packet->rx_ctrl.channel;
  recordDevice(header->addr2, rssi, channel, millis());

  packetCount++;
}

void setup () {
  Serial.begin(115200);
  delay(2000);

  clearAllDevices();

  Serial.println();
  Serial.println("Starting Wifi Scanner...");
  WiFi.mode(WIFI_MODE_STA);
  WiFi.disconnect(true, true);

  esp_err_t err;
  err = esp_wifi_start();
  Serial.printf("esp_wifi_start() = %d\n", err);
  
  err = esp_wifi_set_channel(CHANNELS[currentChannelIndex], WIFI_SECOND_CHAN_NONE);
  Serial.printf("esp_wifi_set_channel() = %d\n", err);

  wifi_promiscuous_filter_t filter;
  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;

  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(&wifiScanner);
  esp_wifi_set_promiscuous(true);

  Serial.printf("Prmiscuous mode enabled on channel %d\n", CHANNELS[currentChannelIndex]);
}

void loop () {
  uint32_t now = millis();

  if ((now - lastHop) >= CHANNEL_HOP) {
    lastHop = now;
    currentChannelIndex = ((currentChannelIndex + 1) % NUM_CHANNELS);
    esp_wifi_set_channel(CHANNELS[currentChannelIndex], WIFI_SECOND_CHAN_NONE);
  }

  expireOldDevices(now);

  if ((now - lastPrint) >= REPORT_INTERVAL) {
    lastPrint = now;
    sendWifiSummary(now);
  }
}
