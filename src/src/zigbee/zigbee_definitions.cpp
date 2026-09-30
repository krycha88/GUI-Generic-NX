#include "zigbee_definitions.h"

#ifdef SUPLA_ZIGBEE

#include <string.h>

namespace {
constexpr ZigbeeDefinitions::Definition definitions[] = {
    {1, "_TZE200_vvmbj46n", "TS0601", ZigbeeInterview::kTuyaSignature,
     ZigbeeBridge::MeasurementType::TemperatureHumidity, {1, 10}, {2, 1},
     4, ZigbeeDefinitions::Query, 0, {}, ZigbeeDefinitions::ButtonProtocol::None, 0},
    {2, "_TZE200_3towulqd", "TS0601", 0,
     ZigbeeBridge::MeasurementType::MotionIlluminance, {}, {},
     4, ZigbeeDefinitions::Query | ZigbeeDefinitions::ManualOnly, 1, {12, 1},
     ZigbeeDefinitions::ButtonProtocol::None, 0},
    {3, nullptr, "TS0041", 0, ZigbeeBridge::MeasurementType::ActionTrigger,
     {}, {}, 0, 0, 0, {}, ZigbeeDefinitions::ButtonProtocol::TuyaOnOff, 1},
};
}

namespace ZigbeeDefinitions {
const Definition *find(const ZigbeeInterview::Info &device) {
  if (!device.manufacturer[0] || !device.model[0]) return nullptr;
  for (const auto &definition : definitions)
    if (!(definition.flags & ManualOnly) &&
        (definition.manufacturer
             ? strcmp(device.manufacturer, definition.manufacturer) == 0
             : strncmp(device.manufacturer, "_TZ", 3) == 0) &&
        strcmp(device.model, definition.model) == 0 &&
        (device.signature & definition.signature) == definition.signature) {
      if (definition.buttonProtocol != ButtonProtocol::None) {
        bool hasOnOff = false;
        for (uint8_t i = 0; i < device.endpointCount; ++i)
          for (uint8_t j = 0; j < device.endpoints[i].outputCount; ++j)
            hasOnOff |= device.endpoints[i].output[j] == 0x0006;
        if (!hasOnOff) continue;
      }
      return &definition;
    }
  return nullptr;
}

const Definition *suggestedMapping(const char *manufacturer, const char *model) {
  if (!manufacturer || !model) return nullptr;
  for (const auto &definition : definitions)
    if ((definition.manufacturer
             ? strcmp(manufacturer, definition.manufacturer) == 0
             : strncmp(manufacturer, "_TZ", 3) == 0) &&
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

bool decodeButton(const Definition &definition, uint16_t cluster,
                  uint8_t command, const uint8_t *payload, uint16_t length,
                  uint8_t endpoint, uint8_t *button, ButtonAction *action) {
  if (!button || !action || !endpoint || !payload || !length ||
      !definition.buttonCount) return false;
  if (definition.buttonProtocol == ButtonProtocol::TuyaOnOff &&
      cluster == 0x0006 && command == 0xFD && payload[0] <= 2) {
    *button = 1;
    *action = static_cast<ButtonAction>(payload[0]);
    return true;
  }
  return false;
}
}

#endif
