// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <stdint.h>
#include <supla/element.h>
#define SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS 1

namespace Supla {
namespace Sensor {
class OnePhaseElectricityMeter : public Element {
 public:
  struct Channel { void setFlag(int) {} } extChannel;
  uint16_t voltage = 0;
  uint32_t current = 0;
  int64_t power = 0;
  uint64_t forward = 0;
  uint64_t reverse = 0;
  virtual void resetStorage() {}
  void setVoltage(int, uint16_t value) { voltage = value; }
  void setCurrent(int, uint32_t value) { current = value; }
  void setPowerActive(int, int64_t value) { power = value; }
  void setFwdActEnergy(int, uint64_t value) { forward = value; }
  void setRvrActEnergy(int, uint64_t value) { reverse = value; }
  void updateChannelValues() {}
};
}
}
