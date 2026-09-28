#pragma once

#ifdef SUPLA_ZIGBEE

#include <stdint.h>

namespace ZigbeeBridge {
struct DeviceInfo {
  uint8_t ieee[8];
  uint8_t endpoint;
  uint8_t channel;
};
struct DiscoveredDevice {
  uint8_t ieee[8];
  uint8_t endpoint;
  char manufacturer[33];
  char model[33];
};

void begin();
void loop();
uint8_t deviceCount();
bool getDevice(uint8_t index, DeviceInfo *info);
bool getDiscoveredDevice(DiscoveredDevice *info);
bool isReady();
bool isPairingOpen();
bool openPairing();
bool removeDevice(const uint8_t ieee[8], uint8_t endpoint);
}

#endif
