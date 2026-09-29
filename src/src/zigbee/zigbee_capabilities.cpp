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
