// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_VL53L0X
#include <VL53L0X.h>
#include "distance_sensor_parameter.h"
#include <math.h>
#include <supla/sensor/general_purpose_measurement.h>
#include <supla/log_wrapper.h>

namespace Supla {
namespace Sensor {
class Vl53l0x : public GeneralPurposeMeasurement {
 public:
  explicit Vl53l0x(TwoWire *wire = &Wire)
      : GeneralPurposeMeasurement(nullptr, false), settings(::Vl53l0x::getSettings()) {
    device.setBus(wire);
    setDefaultUnitAfterValue(settings.mode ? "%" : "cm");
    setDefaultValuePrecision(2);
    setDefaultRefreshIntervalMs(settings.intervalMs);
    getChannel()->setInitialCaption(settings.mode ? "Tank Level" : "VL53L0X");
  }

  void onInit() override {
    device.setTimeout(100);
    if (device.init()) {
      device.startContinuous(settings.intervalMs < 60 ? 60 : settings.intervalMs);
      initialized = device.last_status == 0;
    }
    if (!initialized) SUPLA_LOG_ERROR("VL53L0X: initialization failed");
    lastReady = millis();
    GeneralPurposeMeasurement::onInit();
  }

  double getValue() override { return Ultrasonic::distanceValue(value, settings); }

  void iterateAlways() override {
    const uint32_t now = millis();
    if (initialized && now - lastPoll >= 20) {
      lastPoll = now;
      const uint8_t ready = device.readReg(VL53L0X::RESULT_INTERRUPT_STATUS);
      if (device.last_status != 0 || ready == 0xFF) {
        value = NAN;
      } else if (ready & 7) {
        value = NAN;
        const uint8_t status = device.readReg(VL53L0X::RESULT_RANGE_STATUS);
        if (device.last_status == 0 && ((status & 0x78) >> 3) == 11) {
          const uint16_t mm = device.readReg16Bit(VL53L0X::RESULT_RANGE_STATUS + 10);
          if (device.last_status == 0 && mm < 8190 &&
              uint32_t(mm) * 10 >= settings.minDistance && uint32_t(mm) * 10 <= settings.maxDistance)
            value = mm / 10.0;
        }
        device.writeReg(VL53L0X::SYSTEM_INTERRUPT_CLEAR, 1);
        if (device.last_status != 0) value = NAN;
        lastReady = now;
      }
      if (now - lastReady > uint32_t(settings.intervalMs) + 500) value = NAN;
    }
    GeneralPurposeMeasurement::iterateAlways();
  }

 private:
  const Ultrasonic::Settings settings;
  VL53L0X device;
  double value = NAN;
  uint32_t lastPoll = 0;
  uint32_t lastReady = 0;
  bool initialized = false;
};
}
}
#endif
