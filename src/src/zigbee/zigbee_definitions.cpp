// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zigbee_definitions.h"

#ifdef SUPLA_ZIGBEE

#include <string.h>

namespace {
constexpr ZigbeeDefinitions::Definition definitions[] = {
    // {.id = 1,
    //  .manufacturer = "_TZE200_vvmbj46n",
    //  .model = "TS0601",
    //  .signature = ZigbeeInterview::kTuyaSignature,
    //  .measurementType = ZigbeeBridge::MeasurementType::TemperatureHumidity,
    //  .temperature = {.dp = 1, .divisor = 10},
    //  .humidity = {.dp = 2, .divisor = 1},
    //  .batteryDp = 4,
    //  .flags = ZigbeeDefinitions::Query},
    // // {.id = 2,
    // //  .manufacturer = "_TZE200_3towulqd",
    // //  .model = "TS0601",
    // //  .measurementType = ZigbeeBridge::MeasurementType::VirtualBinary,
    // //  .batteryDp = 4,
    // //  .flags = ZigbeeDefinitions::Query,
    // //  .binaryDp = 1,
    // //  .kpop = {.dp = 12, .divisor = 1},
    // //  .kpopUnit = 1},
    // {.id = 3,
    //  .model = "TS0041",
    //  .measurementType = ZigbeeBridge::MeasurementType::ActionTrigger,
    //  .buttonProtocol = ZigbeeDefinitions::ButtonProtocol::TuyaOnOff,
    //  .buttonCount = 1},
    // {.id = 4,
    //  .manufacturer = "_TZE200_yjjdcqsq",
    //  .model = "TS0601",
    //  .signature = ZigbeeInterview::kTuyaSignature,
    //  .measurementType = ZigbeeBridge::MeasurementType::TemperatureHumidity,
    //  .temperature = {.dp = 1, .divisor = 10},
    //  .humidity = {.dp = 2, .divisor = 1},
    //  .flags = ZigbeeDefinitions::Query},
    // {.id = 5,
    //  .manufacturer = "_TZE200_9yapgbuv",
    //  .model = "TS0601",
    //  .signature = ZigbeeInterview::kTuyaSignature,
    //  .measurementType = ZigbeeBridge::MeasurementType::TemperatureHumidity,
    //  .temperature = {.dp = 1, .divisor = 10},
    //  .humidity = {.dp = 2, .divisor = 1},
    //  .flags = ZigbeeDefinitions::Query},
    // {.id = 6,
    //  .manufacturer = "_TZE200_utkemkbs",
    //  .model = "TS0601",
    //  .signature = ZigbeeInterview::kTuyaSignature,
    //  .measurementType = ZigbeeBridge::MeasurementType::TemperatureHumidity,
    //  .temperature = {.dp = 1, .divisor = 10},
    //  .humidity = {.dp = 2, .divisor = 1},
    //  .flags = ZigbeeDefinitions::Query},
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
                  uint8_t endpoint,
                  ZigbeeBridge::PhysicalButtonIdentity *button,
                  ButtonAction *action) {
  if (!button || !action || !endpoint || !payload || !length ||
      !definition.buttonCount) return false;
  if (definition.buttonProtocol == ButtonProtocol::TuyaOnOff &&
      cluster == 0x0006 && command == 0xFD && payload[0] <= 2) {
    button->known = true;
    button->value = 1;
    *action = static_cast<ButtonAction>(payload[0]);
    return true;
  }
  return false;
}
}

#endif
