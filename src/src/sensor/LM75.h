// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_LM75

#include <Wire.h>
#include <supla/sensor/thermometer.h>

namespace Supla {
namespace Sensor {
class LM75 : public Thermometer {
 public:
  explicit LM75(uint8_t address = 0x48, TwoWire *wire = &Wire)
      : address(address), wire(wire) {}

  double getValue() override {
    wire->beginTransmission(address);
    wire->write(uint8_t(0x00));
    if (wire->endTransmission(false) != 0 ||
        wire->requestFrom(address, uint8_t(2)) != 2)
      return TEMPERATURE_NOT_AVAILABLE;

    const uint8_t msb = wire->read();
    const uint8_t lsb = wire->read();
    int16_t value = (uint16_t(msb) << 1) | (lsb >> 7);
    if (value & 0x100) value -= 0x200;
    const double temperature = value * 0.5;
    return temperature >= -55 && temperature <= 125 ?
        temperature : TEMPERATURE_NOT_AVAILABLE;
  }

 protected:
  uint8_t address;
  TwoWire *wire;
};

}  // namespace Sensor
}  // namespace Supla

#endif  // SUPLA_LM75
