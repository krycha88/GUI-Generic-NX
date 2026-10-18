// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ZIGBEE

#include <stdint.h>

namespace ZigbeeTuya {
constexpr uint16_t kCluster = 0xEF00;
struct Report {
  uint8_t dp;
  uint8_t datatype;
  int32_t value;
};

bool begin(const uint8_t *data, uint16_t size, uint16_t *offset);
bool next(const uint8_t *data, uint16_t size, uint16_t *offset,
          Report *report);
bool gatewayStatusRequested(const uint8_t *data, uint16_t size);
// Call while holding the ESP Zigbee stack lock.
bool sendQueryLocked(uint16_t shortAddress, uint8_t endpoint);
bool sendGatewayStatusLocked(uint16_t shortAddress, uint8_t endpoint,
                             uint8_t sequence);
}

#endif
