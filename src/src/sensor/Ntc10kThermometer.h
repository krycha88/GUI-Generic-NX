// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_NTC10K
#include <Arduino.h>
#include <math.h>
#include <supla/sensor/thermometer.h>

#ifndef SUPLA_NTC10K_BETA
#if defined(CONFIG_IDF_TARGET_ESP32C3) || defined(ARDUINO_ESP32C3_DEV)
#define SUPLA_NTC10K_BETA 4000
#else
#define SUPLA_NTC10K_BETA 3350
#endif
#endif

#ifndef SUPLA_NTC10K_SERIES_OHM
#ifdef ARDUINO_ARCH_ESP8266
#define SUPLA_NTC10K_SERIES_OHM 32000
#else
#define SUPLA_NTC10K_SERIES_OHM 10000
#endif
#endif

#ifndef SUPLA_NTC10K_SUPPLY_MV
#define SUPLA_NTC10K_SUPPLY_MV 3300
#endif

#ifndef SUPLA_NTC10K_ADC_RANGE_MV
#define SUPLA_NTC10K_ADC_RANGE_MV 1000
#endif

namespace Supla {
namespace Sensor {
class Ntc10kThermometer : public Thermometer {
 public:
  explicit Ntc10kThermometer(uint8_t pin) : pin(pin) {
    static_assert(SUPLA_NTC10K_BETA > 0 && SUPLA_NTC10K_SERIES_OHM > 0 &&
                  SUPLA_NTC10K_SUPPLY_MV > 0 && SUPLA_NTC10K_ADC_RANGE_MV > 0,
                  "NTC 10K parameters must be positive");
    getChannel()->setInitialCaption("NTC 10K");
  }

  void onInit() override {
#ifdef ARDUINO_ARCH_ESP32
    analogRead(pin);
    analogSetPinAttenuation(pin, ADC_11db);
#endif
    Thermometer::onInit();
  }

  double getValue() override {
    const int raw = analogRead(pin);
#ifdef ARDUINO_ARCH_ESP8266
    if (raw <= 0 || raw >= 1023) return TEMPERATURE_NOT_AVAILABLE;
    const float mv = raw * (SUPLA_NTC10K_ADC_RANGE_MV / 1023.0f);
#else
    if (raw <= 0 || raw >= 4095) return TEMPERATURE_NOT_AVAILABLE;
    const float mv = analogReadMilliVolts(pin);
#endif
    if (mv <= 0 || mv >= SUPLA_NTC10K_SUPPLY_MV) return TEMPERATURE_NOT_AVAILABLE;
    const float resistance = SUPLA_NTC10K_SERIES_OHM * mv / (SUPLA_NTC10K_SUPPLY_MV - mv);
    const float kelvin = 1.0f / (1.0f / 298.15f + logf(resistance / 10000.0f) / SUPLA_NTC10K_BETA);
    return isfinite(kelvin) && kelvin > 0 ? kelvin - 273.15f : TEMPERATURE_NOT_AVAILABLE;
  }

 private:
  const uint8_t pin;
};
}
}
#endif
