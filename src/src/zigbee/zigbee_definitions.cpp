#include "zigbee_definitions.h"

#ifdef SUPLA_ZIGBEE

#include <string.h>

namespace {
constexpr ZigbeeDefinitions::Definition definitions[] = {
    {1, "_TZE200_vvmbj46n", "TS0601", ZigbeeInterview::kTuyaSignature,
     ZigbeeBridge::MeasurementType::TemperatureHumidity, {1, 10}, {2, 1},
     4, ZigbeeDefinitions::Query, 0, {}},
    {2, "_TZE200_3towulqd", "TS0601", 0,
     ZigbeeBridge::MeasurementType::MotionIlluminance, {}, {},
     4, ZigbeeDefinitions::Query | ZigbeeDefinitions::ManualOnly, 1, {12, 1}},
};
}

namespace ZigbeeDefinitions {
const Definition *find(const ZigbeeInterview::Info &device) {
  if (!device.manufacturer[0] || !device.model[0]) return nullptr;
  for (const auto &definition : definitions)
    if (!(definition.flags & ManualOnly) &&
        strcmp(device.manufacturer, definition.manufacturer) == 0 &&
        strcmp(device.model, definition.model) == 0 &&
        (device.signature & definition.signature) == definition.signature)
      return &definition;
  return nullptr;
}

const Definition *suggestedMapping(const char *manufacturer, const char *model) {
  if (!manufacturer || !model) return nullptr;
  for (const auto &definition : definitions)
    if (strcmp(manufacturer, definition.manufacturer) == 0 &&
        strcmp(model, definition.model) == 0)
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
