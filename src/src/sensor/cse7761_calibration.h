// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <stdint.h>

namespace Supla {
namespace Sensor {
namespace Cse7761Calibration {

struct Coefficients {
  uint16_t values[8] = {};

  uint16_t checksum() const {
    uint16_t sum = 0xFFFF;
    for (uint8_t i = 0; i < 8; ++i) sum += values[i];
    return static_cast<uint16_t>(~sum);
  }

  bool valid(uint16_t storedChecksum, bool requireInputB = true) const {
    if (!storedChecksum || checksum() != storedChecksum) return false;
    for (uint8_t i = 0; i < 5; ++i) {
      if (!requireInputB && (i == 1 || i == 4)) continue;
      if (!values[i] || values[i] == 0xFFFF) return false;
    }
    return true;
  }

  bool useFactoryOrDefaults(uint16_t storedChecksum, bool requireInputB = true) {
    if (valid(storedChecksum, requireInputB)) return true;
    values[0] = values[1] = 52241;
    values[2] = 42563;
    values[3] = values[4] = 44513;
    return false;
  }

  double voltage(uint32_t raw) const {
    return raw < 0x800000 ? raw * static_cast<double>(values[2]) / 419430400.0 : 0;
  }

  double current(uint8_t input, uint32_t raw) const {
    return input < 2 && raw < 0x800000 ?
        raw * static_cast<double>(values[input]) / 8388608000.0 : 0;
  }

  double power(uint8_t input, uint32_t raw) const {
    const int64_t signedRaw = raw & 0x80000000UL ?
        static_cast<int64_t>(raw) - 0x100000000LL : raw;
    return input < 2 ? signedRaw * static_cast<double>(values[3 + input]) /
        2147483648.0 : 0;
  }
};

}  // namespace Cse7761Calibration
}  // namespace Sensor
}  // namespace Supla
