// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zigbee_capabilities.h"

#ifdef SUPLA_ZIGBEE

namespace {
struct Definition {
  uint16_t cluster;
  uint16_t attribute;
  uint8_t datatype;
  uint8_t capability;
  uint16_t invalid;
  int16_t minimum;
  int16_t maximum;
  uint8_t divisor;
};

constexpr Definition definitions[] = {
    {0x0402, 0x0000, 0x29, ZigbeeCapabilities::Temperature, 0x8000, -10000, 10000, 100},
    {0x0405, 0x0000, 0x21, ZigbeeCapabilities::Humidity, 0xFFFF, 0, 10000, 100},
    {0x0001, 0x0021, 0x20, ZigbeeCapabilities::Battery, 0x00FF, 0, 200, 2},
};
}  // namespace

namespace ZigbeeCapabilities {
#ifdef SUPLA_ZIGBEE_GENERIC
const char *clusterName(uint16_t cluster) {
  switch (cluster) {
    case 0x0000: return "Basic";
    case 0x0001: return "Power Configuration";
    case 0x0006: return "On/Off";
    case 0x0008: return "Level Control";
    case 0x0402: return "Temperature Measurement";
    case 0x0403: return "Pressure Measurement";
    case 0x0405: return "Relative Humidity";
    case 0x0406: return "Occupancy Sensing";
    case 0x0500: return "IAS Zone";
    case 0x0702: return "Metering";
    case 0x0B04: return "Electrical Measurement";
    case 0xEF00: return "Tuya (mapping required)";
    default: return "Unknown";
  }
}

const char *genericName(uint8_t capability) {
  switch (capability) {
    case 1: return "Switch";
    case 2: return "Dimmer";
    case 4: return "Pressure";
    case 8: return "Occupancy / motion";
    case 16: return "Security sensor (zone type unknown)";
    case 32: return "Metering (units and scaling unknown)";
    case 64: return "Electrical measurement (attributes and scaling unknown)";
    default: return "Unknown";
  }
}

uint8_t genericCandidates(const uint16_t *inputClusters, uint8_t count) {
  if (!inputClusters) return 0;
  uint8_t result = 0;
  for (uint8_t i = 0; i < count; ++i) {
    switch (inputClusters[i]) {
      case 0x0006: result |= 1; break;
      case 0x0008: result |= 2; break;
      case 0x0403: result |= 4; break;
      case 0x0406: result |= 8; break;
      case 0x0500: result |= 16; break;
      case 0x0702: result |= 32; break;
      case 0x0B04: result |= 64; break;
    }
  }
  return result;
}
#endif

uint8_t candidates(const uint16_t *inputClusters, uint8_t count) {
  if (!inputClusters) return 0;
  uint8_t result = 0;
  for (uint8_t i = 0; i < count; ++i)
    for (const auto &definition : definitions)
      if (inputClusters[i] == definition.cluster)
        result |= definition.capability;
  return result;
}

bool normalize(uint16_t cluster, uint16_t attribute, uint8_t datatype,
               uint16_t raw, Measurement *measurement) {
  if (!measurement) return false;
  for (const auto &definition : definitions) {
    if (cluster != definition.cluster || attribute != definition.attribute ||
        datatype != definition.datatype || raw == definition.invalid)
      continue;
    const int32_t value = datatype == 0x29 && raw >= 0x8000
                              ? static_cast<int32_t>(raw) - 0x10000
                              : raw;
    if (value < definition.minimum || value > definition.maximum) return false;
    measurement->capability = definition.capability;
    measurement->value = static_cast<float>(value) / definition.divisor;
    return true;
  }
  return false;
}
}  // namespace ZigbeeCapabilities

#endif
