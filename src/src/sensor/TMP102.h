// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_TMP102
#include <Wire.h>
#include <supla/sensor/thermometer.h>

namespace Supla {
namespace Sensor {

class TMP102 : public Thermometer {
 public:
  TMP102(uint8_t address, TwoWire *wire) : address(address), wire(wire) {}

  static bool detect(TwoWire *wire, uint8_t address) {
    return isConfiguration(readRegister(wire, address, 0x01));
  }

  double getValue() override {
    if (!wire) return TEMPERATURE_NOT_AVAILABLE;
    const int config = readRegister(wire, address, 0x01);
    if (!isConfiguration(config) || (config & 0x0100))
      return TEMPERATURE_NOT_AVAILABLE;

    const int raw = readRegister(wire, address, 0x00);
    if (raw < 0) return TEMPERATURE_NOT_AVAILABLE;
    const int step = (config & 0x0010) ? 8 : 16;
    const int data = raw & ~(step - 1);
    const int signedRaw = data < 0x8000 ? data : data - 0x10000;
    const double temperature = signedRaw / step * 0.0625;
    return temperature >= -40 && temperature <= 125 ?
        temperature : TEMPERATURE_NOT_AVAILABLE;
  }

 private:
  static bool isConfiguration(int value) {
    return value >= 0 && (value & 0x600F) == 0x6000;
  }

  static int readRegister(TwoWire *wire, uint8_t address, uint8_t reg) {
    wire->beginTransmission(address);
    wire->write(reg);
    if (wire->endTransmission(false) != 0 ||
        wire->requestFrom(address, uint8_t(2)) != 2) return -1;
    const int msb = wire->read();
    const int lsb = wire->read();
    return msb < 0 || lsb < 0 ? -1 : (msb << 8) | lsb;
  }

  uint8_t address;
  TwoWire *wire;
};

}  // namespace Sensor
}  // namespace Supla
#endif
