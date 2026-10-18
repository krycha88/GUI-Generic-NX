// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ACS758

#include <Arduino.h>
#include <ACS712.h>
#include <math.h>
#include <supla/sensor/general_purpose_measurement.h>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_adc/adc_oneshot.h>
#endif

#ifndef SUPLA_ACS758_SUPPLY_MV
#define SUPLA_ACS758_SUPPLY_MV 5000
#endif

#ifndef SUPLA_ACS758_DIVIDER
#ifdef ARDUINO_ARCH_ESP8266
#define SUPLA_ACS758_DIVIDER 5.0f
#else
#define SUPLA_ACS758_DIVIDER 2.0f
#endif
#endif

#ifndef SUPLA_ACS758_ADC_RANGE_MV
#define SUPLA_ACS758_ADC_RANGE_MV 1000
#endif

namespace Supla {
namespace Sensor {

class ACS758 : public GeneralPurposeMeasurement {
 public:
  static bool isAdcPin(int pin) {
#ifdef ARDUINO_ARCH_ESP8266
    return pin == A0;
#else
    adc_unit_t unit;
    adc_channel_t channel;
    return pin >= 0 && adc_oneshot_io_to_channel(pin, &unit, &channel) == ESP_OK &&
           unit == ADC_UNIT_1;
#endif
  }

  ACS758(uint8_t pin, bool ac)
      : GeneralPurposeMeasurement(nullptr, false),
#ifdef ARDUINO_ARCH_ESP8266
        sensor(pin, SUPLA_ACS758_ADC_RANGE_MV * SUPLA_ACS758_DIVIDER / 1000.0f,
               1023, 40.0f * SUPLA_ACS758_SUPPLY_MV / 5000.0f),
#else
        sensor(pin, 3.3f * SUPLA_ACS758_DIVIDER, 3300,
               40.0f * SUPLA_ACS758_SUPPLY_MV / 5000.0f),
#endif
        pin(pin), ac(ac) {
    static_assert(SUPLA_ACS758_SUPPLY_MV >= 3000 && SUPLA_ACS758_SUPPLY_MV <= 5500,
                  "ACS758 supply must be between 3000 and 5500 mV");
    static_assert(SUPLA_ACS758_DIVIDER > 0, "ACS758 divider must be positive");
#ifdef ARDUINO_ARCH_ESP8266
    static_assert(SUPLA_ACS758_ADC_RANGE_MV > 0, "ACS758 ADC range must be positive");
    sensor.setMidPoint(lroundf(1023.0f * SUPLA_ACS758_SUPPLY_MV /
        (2.0f * SUPLA_ACS758_ADC_RANGE_MV * SUPLA_ACS758_DIVIDER)));
#else
    sensor.setADC(readMillivolts, 3.3f * SUPLA_ACS758_DIVIDER, 3300);
    sensor.setMidPoint(lroundf(SUPLA_ACS758_SUPPLY_MV /
        (2.0f * SUPLA_ACS758_DIVIDER)));
#endif
    setDefaultUnitAfterValue("A");
    setDefaultValuePrecision(2);
    setDefaultRefreshIntervalMs(1000);
    getChannel()->setInitialCaption(ac ? "ACS758 AC RMS" : "ACS758 DC");
  }

  void onInit() override {
#ifdef ARDUINO_ARCH_ESP32
    analogRead(pin);
    analogSetPinAttenuation(pin, ADC_11db);
#endif
    lastSample = windowStart = millis();
    GeneralPurposeMeasurement::onInit();
  }

  double getValue() override {
    return value;
  }

  void iterateAlways() override {
    const uint32_t now = millis();
    const uint32_t gap = now - lastSample;
    if (gap >= 1) {
      lastSample = now;
      if (gap > 5)
        sparse = true;
      const float current = sensor.mA_DC(1) / 1000.0f;
      ++samples;
      const float delta = current - mean;
      mean += delta / samples;
      squared += delta * (current - mean);
    }
    if (now - windowStart >= 1000) {
      value = ac ? (samples >= 200 && !sparse ? sqrtf(fmaxf(0, squared / samples)) : NAN)
                 : (samples ? mean : NAN);
      windowStart = now;
      samples = 0;
      mean = squared = 0;
      sparse = false;
    }
    GeneralPurposeMeasurement::iterateAlways();
  }

 private:
#ifdef ARDUINO_ARCH_ESP32
  static uint16_t readMillivolts(uint8_t pin) {
    return analogReadMilliVolts(pin);
  }
#endif
  ACS712 sensor;
  uint8_t pin;
  bool ac;
  bool sparse = false;
  uint32_t lastSample = 0;
  uint32_t windowStart = 0;
  uint32_t samples = 0;
  float mean = 0;
  float squared = 0;
  double value = NAN;
};

}  // namespace Sensor
}  // namespace Supla

#endif
