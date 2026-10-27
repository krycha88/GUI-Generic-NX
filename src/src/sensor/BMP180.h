// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O., malarz
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#ifdef SUPLA_BMP180

// Dependency: Adafruid BMP085 library - use library manager to install it
// BMP180 is upgraded version of BMP085
#include <Adafruit_BMP085.h>

#include <supla/sensor/therm_press_meter.h>

namespace Supla {
namespace Sensor {
class BMP180 : public ThermPressMeter {
 public:
  explicit BMP180(TwoWire *wire = &Wire)
      : sensorStatus(false), wire(wire) {
  }

  double getTemp() {
    const bool canRetry = sensorStatus;
    if (!sensorStatus) sensorStatus = bmp.begin(BMP085_ULTRAHIGHRES, wire);
    float value = sensorStatus ? bmp.readTemperature() : TEMPERATURE_NOT_AVAILABLE;
    if (canRetry && isnan(value)) {
      sensorStatus = bmp.begin(BMP085_ULTRAHIGHRES, wire);
      value = sensorStatus ? bmp.readTemperature() : TEMPERATURE_NOT_AVAILABLE;
    }
    return value;
  }

  double getPressure() {
    if (!sensorStatus) sensorStatus = bmp.begin(BMP085_ULTRAHIGHRES, wire);
    const float value = sensorStatus ? bmp.readPressure() / 100.0 : PRESSURE_NOT_AVAILABLE;
    return value;
  }

  void onInit() {
    sensorStatus = bmp.begin(BMP085_ULTRAHIGHRES, wire);

    channel.setNewValue(getTemp());
    pressureChannel.setNewValue(getPressure());
  }

 protected:
  bool sensorStatus;
  TwoWire *wire;
  Adafruit_BMP085 bmp;  // I2C
};

};  // namespace Sensor
};  // namespace Supla

#endif  // SUPLA_BMP180
