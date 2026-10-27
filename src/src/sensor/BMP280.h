// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O., malarz
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#ifdef SUPLA_BMP280

// Dependency: Adafruid BMP280 library - use library manager to install it
#include <Adafruit_BMP280.h>

#include <supla/sensor/therm_press_meter.h>

namespace Supla {
namespace Sensor {
class BMP280 : public ThermPressMeter {
 public:
  explicit BMP280(int8_t address = 0x76, TwoWire *wire = &Wire, float altitude = NAN)
      : address(address), sensorStatus(false), altitude(altitude), bmp(wire) {
  }

  double getTemp() {
    const bool canRetry = sensorStatus;
    if (!sensorStatus) sensorStatus = bmp.begin(address);
    float value = sensorStatus ? bmp.readTemperature() : TEMPERATURE_NOT_AVAILABLE;
    if (canRetry && isnan(value)) {
      sensorStatus = bmp.begin(address);
      value = sensorStatus ? bmp.readTemperature() : TEMPERATURE_NOT_AVAILABLE;
    }
    return value;
  }

  double getPressure() {
    const bool canRetry = sensorStatus;
    if (!sensorStatus) sensorStatus = bmp.begin(address);
    float value = sensorStatus ? bmp.readPressure() / 100.0 : PRESSURE_NOT_AVAILABLE;
    if (canRetry && isnan(value)) {
      sensorStatus = bmp.begin(address);
      value = sensorStatus ? bmp.readPressure() / 100.0 : PRESSURE_NOT_AVAILABLE;
    }
    if (!isnan(altitude)) {
      value = bmp.seaLevelForAltitude(altitude, value);
    }
    return value;
  }

  void onInit() {
    sensorStatus = bmp.begin(address);

    channel.setNewValue(getTemp());
    pressureChannel.setNewValue(getPressure());
  }

  void setAltitude(float newAltitude) {
    altitude = newAltitude;
  }

 protected:
  int8_t address;
  bool sensorStatus;
  float altitude;
  Adafruit_BMP280 bmp;  // I2C
};

};  // namespace Sensor
};  // namespace Supla

#endif  // SUPLA_BMP280
