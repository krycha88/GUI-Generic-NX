// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#ifdef SUPLA_CSE7761

#include <Arduino.h>
#include <supla/element.h>
#include <supla/sensor/one_phase_electricity_meter.h>
#include "../device/meter_state_eeprom.h"
#include "cse7761_calibration.h"

namespace Supla {
namespace Sensor {

class CSE7761Meter : public OnePhaseElectricityMeter {
 public:
  void onInit() override;
  void onSaveState() override;
  void onLoadState() override;
  void resetStorage() override;
  void acceptSample(double voltage, double current, double power,
                    uint32_t elapsedMs);

 private:
  uint64_t forwardEnergy = 0;
  uint64_t reverseEnergy = 0;
  uint64_t savedEnergy[2] = {0, 0};
  double forwardFraction = 0;
  double reverseFraction = 0;
};

class CSE_7761 : public Supla::Element {
 public:
  explicit CSE_7761(Stream &serial, CSE7761Meter *inputA,
                    CSE7761Meter *inputB, bool powCt = false);
  void onInit() override;
  void iterateAlways() override;
  bool setInputScaling(uint8_t input, double currentScale, double powerScale);
  bool setVoltageScaling(double scale);
  int calibrationChannel(uint8_t input) const;
  bool calibrateInput(uint8_t input, double referenceCurrent, double referencePower);
  void setConsumptionOnly(bool enabled) { consumptionOnly = enabled; }
  bool isReady() const { return step >= 18; }

 private:
  bool writeRegister(uint8_t reg, uint16_t value, uint8_t size);
  void requestRead(uint8_t reg, uint8_t size);
  void communicationFailure();
  void loadCalibration();
  uint16_t configurationValue(uint8_t index) const;
  void acceptRead(uint32_t value);
  void publishSample();

  Stream &serial;
  CSE7761Meter *meters[2];
  const bool powCt;
  Cse7761Calibration::Coefficients coefficients;
  double voltageScale = 1;
  double currentScale[2] = {1, 1};
  double powerScale[2] = {1, 1};
  float lastCurrent[2] = {};
  float lastPower[2] = {};
  uint32_t sample[5] = {};
  uint32_t nextAction = 0;
  uint32_t requestedAt = 0;
  uint32_t lastSample = 0;
  uint8_t response[5] = {};
  uint8_t received = 0;
  uint8_t readSize = 0;
  uint8_t readRegister = 0;
  uint8_t retries = 0;
  uint8_t step = 0;
  bool pending = false;
  bool errorLogged = false;
  bool verifyWrite = false;
  bool consumptionOnly = false;
};

}  // namespace Sensor
}  // namespace Supla
#endif
