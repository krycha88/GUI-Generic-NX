#pragma once

#ifdef SUPLA_ZIGBEE

#include "zigbee_bridge.h"

namespace ZigbeeDefinitions {
constexpr uint8_t kProfileBase = 0x80;
enum : uint8_t { Query = 1, ManualOnly = 2 };

struct Definition {
  uint8_t id;
  const char *manufacturer;
  const char *model;
  uint8_t signature;
  ZigbeeBridge::MeasurementType measurementType;
  ZigbeeBridge::Source temperature;
  ZigbeeBridge::Source humidity;
  uint8_t batteryDp;
  uint8_t flags;
  uint8_t motionDp;
  ZigbeeBridge::Source illuminance;
};

const Definition *find(const ZigbeeInterview::Info &device);
const Definition *suggestedMapping(const char *manufacturer, const char *model);
const Definition *byProfileId(uint8_t profileId);
uint8_t profileId(const Definition &definition);
}

#endif
