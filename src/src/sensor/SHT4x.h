// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_SHT4X

#include <Wire.h>
#include <supla/sensor/therm_hygro_meter.h>

namespace Supla {
namespace Sensor {
class SHT4x : public ThermHygroMeter {
 public:
  explicit SHT4x(uint8_t address = 0x44, TwoWire *wire = &Wire)
      : address(address), wire(wire) {}

  void onInit() override {
    start();
    channel.setNewValue(temperature, humidity);
  }

  void iterateAlways() override {
    if (pending) {
      if (millis() - lastReadTime < 10) return;
      pending = false;
      uint8_t data[6];
      if (read(data)) {
        temperature = -45.0 + 175.0 * ((uint16_t(data[0]) << 8) | data[1]) / 65535.0;
        humidity = -6.0 + 125.0 * ((uint16_t(data[3]) << 8) | data[4]) / 65535.0;
        if (humidity < 0) humidity = 0;
        if (humidity > 100) humidity = 100;
      } else {
        temperature = TEMPERATURE_NOT_AVAILABLE;
        humidity = HUMIDITY_NOT_AVAILABLE;
      }
      channel.setNewValue(temperature, humidity);
      return;
    }
    if (millis() - lastReadTime <= refreshIntervalMs) return;
    start();
  }

  double getTemp() override { return temperature; }
  double getHumi() override { return humidity; }

 private:
  void start() {
    lastReadTime = millis();
    wire->beginTransmission(address);
    wire->write(uint8_t(0xFD));
    pending = wire->endTransmission() == 0;
    if (!pending) {
      temperature = TEMPERATURE_NOT_AVAILABLE;
      humidity = HUMIDITY_NOT_AVAILABLE;
      channel.setNewValue(temperature, humidity);
    }
  }

  bool read(uint8_t *data) {
    if (wire->requestFrom(address, uint8_t(6)) != 6) return false;
    for (uint8_t i = 0; i < 6; ++i) data[i] = wire->read();
    for (uint8_t i = 0; i < 6; i += 3) {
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

  uint8_t address;
  TwoWire *wire;
  double temperature = TEMPERATURE_NOT_AVAILABLE;
  double humidity = HUMIDITY_NOT_AVAILABLE;
  bool pending = false;
};
}  // namespace Sensor
}  // namespace Supla

#endif  // SUPLA_SHT4X
