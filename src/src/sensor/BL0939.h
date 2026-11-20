// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#ifdef SUPLA_BL0939

#include <Arduino.h>
#include <supla/element.h>
#include <supla/sensor/one_phase_electricity_meter.h>
#include "../device/meter_state_eeprom.h"

namespace Supla {
namespace Sensor {

class BL0939Meter : public OnePhaseElectricityMeter {
 public:
  void onInit() override;
  void onSaveState() override;
  void onLoadState() override;
  void resetStorage() override;
  void acceptSample(double voltage, double current, double power,
                    uint32_t elapsedMs);

 private:
  uint64_t forwardEnergy = 0;
  double forwardFraction = 0;
  uint64_t savedEnergy[2] = {0, 0};
};

class BL0939 : public Supla::Element {
 public:
  explicit BL0939(Stream &serial, BL0939Meter *inputA,
                  BL0939Meter *inputB);
  void onInit() override;
  void iterateAlways() override;

 private:
  void pollSerial();
  void publishSample();

  Stream &serial;
  BL0939Meter *meters[2];
  uint32_t lastSample = 0;
  bool sampleValid = false;
  uint32_t nextAction = 0;
  uint32_t requestedAt = 0;
  uint8_t response[35] = {};
  uint8_t received = 0;
  uint8_t step = 0;
  bool pending = false;
};

}  // namespace Sensor
}  // namespace Supla
#endif
