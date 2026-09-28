#pragma once

#ifdef SUPLA_ZIGBEE

#include <stdint.h>

namespace ZigbeeBridge {
enum class MeasurementType : uint8_t {
  Temperature = 1,
  TemperatureHumidity = 2,
  Humidity = 3,
};
struct Source {
  uint8_t dp;
  uint8_t divisor;
};
struct RawDp {
  uint8_t dp;
  uint8_t datatype;
  int32_t value;
};
struct DeviceInfo {
  uint8_t ieee[8];
  uint8_t endpoint;
  uint8_t channel;
  MeasurementType measurementType;
};
struct DiscoveredDevice {
  uint8_t ieee[8];
  uint8_t endpoint;
  char manufacturer[33];
  char model[33];
  RawDp values[12];
  uint8_t valueCount;
  bool recognized;
  float temperature;
  float humidity;
  bool hasTemperature;
  bool hasHumidity;
};

void begin();
void loop();
uint8_t deviceCount();
bool getDevice(uint8_t index, DeviceInfo *info);
bool getDiscoveredDevice(DiscoveredDevice *info);
bool configureDiscovered(MeasurementType type, Source temperature,
                         Source humidity);
bool isReady();
bool isPairingOpen();
bool openPairing();
bool removeDevice(const uint8_t ieee[8], uint8_t endpoint);
}

#endif
