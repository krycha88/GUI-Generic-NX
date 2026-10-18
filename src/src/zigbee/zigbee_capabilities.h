// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ZIGBEE

#ifndef SUPLA_ZIGBEE_GENERIC
#define SUPLA_ZIGBEE_GENERIC
#endif

#include <stdint.h>

namespace ZigbeeCapabilities {
enum : uint8_t { Temperature = 1, Humidity = 2, Battery = 4 };

struct Measurement {
  uint8_t capability;
  float value;
};

uint8_t candidates(const uint16_t *inputClusters, uint8_t count);
#ifdef SUPLA_ZIGBEE_GENERIC
uint8_t genericCandidates(const uint16_t *inputClusters, uint8_t count);
const char *genericName(uint8_t capability);
const char *clusterName(uint16_t cluster);
#endif
bool normalize(uint16_t cluster, uint16_t attribute, uint8_t datatype,
               uint16_t raw, Measurement *measurement);
}

#endif
