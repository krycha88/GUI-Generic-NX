// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#ifdef SUPLA_AHT10

#include <Adafruit_AHTX0.h>

#include <supla/sensor/therm_hygro_meter.h>

namespace Supla {
namespace Sensor {
class AHT : public ThermHygroMeter {
 public:
  explicit AHT(TwoWire *wire = &Wire) : wire(wire) {}

  void onInit() {
    aht.begin(wire);
  }

  double getTemp() {
    double value = TEMPERATURE_NOT_AVAILABLE;
    aht.getEvent(&humidity, &temp);
    value = temp.temperature;
    if (isnan(value)) {
      value = TEMPERATURE_NOT_AVAILABLE;
    }
    if (value == TEMPERATURE_NOT_AVAILABLE) {
      retryCountTemp++;
      if (retryCountTemp > 3) {
        retryCountTemp = 0;
      } else {
        value = lastValidTemp;
      }
    } else {
      retryCountTemp = 0;
    }
    lastValidTemp = value;
    return value;
  }

  double getHumi() {
    double value = HUMIDITY_NOT_AVAILABLE;
    value = humidity.relative_humidity;
    if (isnan(value)) {
      value = HUMIDITY_NOT_AVAILABLE;
    }
    if (value == HUMIDITY_NOT_AVAILABLE) {
      retryCountHumi++;
      if (retryCountHumi > 3) {
        retryCountHumi = 0;
      } else {
        value = lastValidHumi;
      }
    } else {
      retryCountHumi = 0;
    }
    lastValidHumi = value;
    return value;
  }

 protected:
  TwoWire *wire;
  Adafruit_AHTX0 aht;
  double lastValidTemp = TEMPERATURE_NOT_AVAILABLE;
  double lastValidHumi = HUMIDITY_NOT_AVAILABLE;
  int8_t retryCountTemp = 0;
  int8_t retryCountHumi = 0;
  sensors_event_t temp;
  sensors_event_t humidity;
};
};      // namespace Sensor
};      // namespace Supla
#endif  // SUPLA_AHT10
