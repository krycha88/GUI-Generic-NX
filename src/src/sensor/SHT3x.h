// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_SHT3X

#include <Wire.h>
#include <supla/sensor/therm_hygro_meter.h>

namespace Supla {
namespace Sensor {
class SHT3x : public ThermHygroMeter {
 public:
  explicit SHT3x(uint8_t address = 0x44, TwoWire *wire = &Wire)
      : address(address), wire(wire) {}

  static bool detect(TwoWire *wire, uint8_t address) {
    uint8_t status[3];
    return read(wire, address, 0xF32D, status, sizeof(status));
  }

  void onInit() override {
    start();
    lastReadTime = millis();
    channel.setNewValue(temperature, humidity);
  }

  void iterateAlways() override {
    if (millis() - lastReadTime <= refreshIntervalMs) return;
    lastReadTime = millis();
    uint8_t data[6];
    if (read(wire, address, 0xE000, data, sizeof(data))) {
      temperature = -45.0 + 175.0 * ((uint16_t(data[0]) << 8) | data[1]) / 65535.0;
      humidity = 100.0 * ((uint16_t(data[3]) << 8) | data[4]) / 65535.0;
      retryCount = 0;
    } else if (++retryCount > 3) {
      temperature = TEMPERATURE_NOT_AVAILABLE;
      humidity = HUMIDITY_NOT_AVAILABLE;
      retryCount = 0;
      start();
    }
    channel.setNewValue(temperature, humidity);
  }

  double getTemp() override { return temperature; }
  double getHumi() override { return humidity; }

 private:
  static bool command(TwoWire *wire, uint8_t address, uint16_t value) {
    wire->beginTransmission(address);
    wire->write(uint8_t(value >> 8));
    wire->write(uint8_t(value));
    return wire->endTransmission() == 0;
  }

  static bool read(TwoWire *wire, uint8_t address, uint16_t value,
                   uint8_t *data, uint8_t size) {
    if (!command(wire, address, value) || wire->requestFrom(address, size) != size)
      return false;
    for (uint8_t i = 0; i < size; ++i) data[i] = wire->read();
    for (uint8_t i = 0; i < size; i += 3) {
      uint8_t crc = 0xFF;
      for (uint8_t j = 0; j < 2; ++j) {
        crc ^= data[i + j];
        for (uint8_t bit = 0; bit < 8; ++bit)
          crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
      }
      if (crc != data[i + 2]) return false;
    }
    return true;
  }

  void start() { command(wire, address, 0x2130); }

  uint8_t address;
  TwoWire *wire;
  double temperature = TEMPERATURE_NOT_AVAILABLE;
  double humidity = HUMIDITY_NOT_AVAILABLE;
  uint8_t retryCount = 0;
};
}  // namespace Sensor
}  // namespace Supla

#endif  // SUPLA_SHT3X
