// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#ifdef SUPLA_BL0942
#include <Arduino.h>
#include <supla/sensor/one_phase_electricity_meter.h>
#include "../device/meter_state_eeprom.h"

struct ChannelConfig;

namespace Supla {
namespace Sensor {
class BL0942 : public OnePhaseElectricityMeter {
 public:
  static void begin(const ChannelConfig &rx, const ChannelConfig &tx);
  explicit BL0942(Stream &serial, bool signedPower = false);
  void onInit() override;
  void onSaveState() override;
  void onLoadState() override;
  void resetStorage() override;
  void iterateAlways() override;

 private:
  void publishSample();
  Stream &serial;
  bool signedPower;
  uint64_t forwardEnergy = 0;
  double forwardFraction = 0;
  uint64_t savedEnergy[2] = {0, 0};
  uint32_t lastSample = 0;
  uint32_t nextAction = 0;
  uint32_t requestedAt = 0;
  uint8_t response[23] = {};
  uint8_t received = 0;
  bool pending = false;
  bool sampleValid = false;
};
}  // namespace Sensor
}  // namespace Supla
#endif
