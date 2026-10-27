// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#ifdef SUPLA_BME280

// Dependency: Adafruid BME280 library - use library manager to install it
#include <Adafruit_BME280.h>

#include <supla/sensor/therm_hygro_press_meter.h>

namespace Supla {
namespace Sensor {
class BME280 : public ThermHygroPressMeter {
 public:
  explicit BME280(int8_t address = 0x77, TwoWire *wire = &Wire, float altitude = NAN)
      : address(address), sensorStatus(false), altitude(altitude), wire(wire) {
  }

  double getTemp() {
    const bool canRetry = sensorStatus;
    if (!sensorStatus) sensorStatus = bme.begin(address, wire);
    float value = sensorStatus ? bme.readTemperature() : TEMPERATURE_NOT_AVAILABLE;
    if (canRetry && isnan(value)) {
      sensorStatus = bme.begin(address, wire);
      value = sensorStatus ? bme.readTemperature() : TEMPERATURE_NOT_AVAILABLE;
    }
    return value;
  }

  double getHumi() {
    const bool canRetry = sensorStatus;
    if (!sensorStatus) sensorStatus = bme.begin(address, wire);
    float value = sensorStatus ? bme.readHumidity() : HUMIDITY_NOT_AVAILABLE;
    if (canRetry && isnan(value)) {
      sensorStatus = bme.begin(address, wire);
      value = sensorStatus ? bme.readHumidity() : HUMIDITY_NOT_AVAILABLE;
    }
    return value;
  }

  double getPressure() {
    const bool canRetry = sensorStatus;
    if (!sensorStatus) sensorStatus = bme.begin(address, wire);
    float value = sensorStatus ? bme.readPressure() / 100.0 : PRESSURE_NOT_AVAILABLE;
    if (canRetry && isnan(value)) {
      sensorStatus = bme.begin(address, wire);
      value = sensorStatus ? bme.readPressure() / 100.0 : PRESSURE_NOT_AVAILABLE;
    }
    if (!isnan(altitude)) {
      value = bme.seaLevelForAltitude(altitude, value);
    }
    return value;
  }

  void onInit() {
    sensorStatus = bme.begin(address, wire);

    pressureChannel.setNewValue(getPressure());
    channel.setNewValue(getTemp(), getHumi());
  }

  void setAltitude(float newAltitude) {
    altitude = newAltitude;
  }

 protected:
  int8_t address;
  bool sensorStatus;
  float altitude;
  TwoWire *wire;
  Adafruit_BME280 bme;  // I2C
};

};  // namespace Sensor
};  // namespace Supla

#endif  // SUPLA_BME280
