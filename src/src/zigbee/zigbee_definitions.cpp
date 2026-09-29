#include "zigbee_definitions.h"

#ifdef SUPLA_ZIGBEE

#include <string.h>

namespace {
constexpr ZigbeeDefinitions::Definition definitions[] = {
    {1, "_TZE200_vvmbj46n", "TS0601", ZigbeeInterview::kTuyaSignature,
     ZigbeeBridge::MeasurementType::TemperatureHumidity, {1, 10}, {2, 1},
     4, ZigbeeDefinitions::Query},
};
}

namespace ZigbeeDefinitions {
const Definition *find(const ZigbeeInterview::Info &device) {
  if (!device.manufacturer[0] || !device.model[0]) return nullptr;
  for (const auto &definition : definitions)
    if (strcmp(device.manufacturer, definition.manufacturer) == 0 &&
        strcmp(device.model, definition.model) == 0 &&
        (device.signature & definition.signature) == definition.signature)
      return &definition;
  return nullptr;
}

const Definition *byProfileId(uint8_t profileId) {
  for (const auto &definition : definitions)
    if (profileId == kProfileBase + definition.id) return &definition;
  return nullptr;
}

uint8_t profileId(const Definition &definition) {
  return kProfileBase + definition.id;
}
}

#endif
