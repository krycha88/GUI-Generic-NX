// SPDX-FileCopyrightText: 2021 Theo Arends
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ADE7953

#include <Arduino.h>
#include <Wire.h>
#include <supla/element.h>
#include <supla/sensor/one_phase_electricity_meter.h>

namespace Supla {
class WebSender;

namespace Sensor {

class ADE7953Meter : public OnePhaseElectricityMeter {
 public:
  void onInit() override;
  void onSaveState() override;
  void onLoadState() override;
  void resetStorage() override;
  void acceptSample(double voltage, double current, double power,
                    uint32_t elapsedMs);
  void setOffline();

 private:
  uint64_t forwardEnergy = 0;
  double forwardFraction = 0;
};

class ADE7953 : public Supla::Element {
 public:
  ADE7953(TwoWire &wire, int8_t irqPin, int8_t resetPin,
          ADE7953Meter *inputA, ADE7953Meter *inputB);
  void onInit() override;
  void iterateAlways() override;

  static void sendCalibration(Supla::WebSender *sender);
  static bool handleCalibration(const char *key, const char *value);
  static void finishCalibration();

 private:
  struct __attribute__((packed)) Calibration {
    uint8_t version;
    uint32_t voltage;
    uint32_t currentA;
    uint32_t currentB;
    uint32_t powerA;
    uint32_t powerB;
  };

  enum class State : uint8_t { Disabled, ResetLow, WaitReady, Running, Retry };

  static void loadCalibration();
  static bool validCalibration(const Calibration &value);
  static bool defaultCalibration(const Calibration &value);

  void startReset(uint32_t now);
  bool initialize();
  bool readSample(uint32_t now);
  bool writeRegister(uint16_t reg, uint32_t value, uint8_t size);
  bool readRegister(uint16_t reg, uint32_t *value, uint8_t size);
  void communicationError(uint32_t now);
  void setMetersOffline();

  static Calibration calibration;
  static Calibration pendingCalibration;
  static bool calibrationLoaded;
  static bool calibrationPending;
  static bool calibrationInvalid;

  TwoWire &wire;
  int8_t irqPin;
  int8_t resetPin;
  ADE7953Meter *meters[2];
  State state = State::Disabled;
  uint32_t nextAction = 0;
  uint32_t lastSample = 0;
  uint8_t failures = 0;
  bool sampleValid = false;
  bool unavailableLogged = false;
};

}  // namespace Sensor
}  // namespace Supla

#endif
