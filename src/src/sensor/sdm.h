// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_SDM
#include "../device/device_types.h"

namespace Sdm {

constexpr uint8_t maxMeters = 9;
constexpr uint16_t baudRates[] = {1200, 2400, 4800, 9600, 19200, 38400};
constexpr uint8_t baudCount = sizeof(baudRates) / sizeof(baudRates[0]);

enum Model : uint8_t {
  Disabled, SDM120, SDM230, SDM630V2, SDM72V2,
  SDM630MCT_V2, SDM72V1, SDM220, DDM18SD, SDM220Standard, SDM72V1Meter, ModelCount
};

struct MeterConfig {
  uint8_t model = Disabled;
  uint8_t address = 0;

  bool separateTotals() const {
    return model == SDM72V1 || model == SDM72V1Meter || model == SDM72V2;
  }
  bool powerChannel() const { return model == SDM72V1; }
  uint8_t width() const { return separateTotals() ? 3 : 1; }
  uint8_t phases() const {
    if (model == SDM72V1 || model == SDM72V1Meter) return 0;
    return model == SDM630V2 || model == SDM630MCT_V2 || model == SDM72V2 ? 3 : 1;
  }
  bool hasPhaseReadings() const { return phases() > 0 && model != SDM220Standard; }
};

struct Settings {
  uint8_t version = 1;
  uint8_t baud = 3;
  uint8_t format = 0;
  uint8_t interval = 2;
  MeterConfig meters[maxMeters];

  uint8_t count() const;
  uint8_t channels() const;
};

struct Diagnostics {
  MeterConfig meter;
  uint8_t channel = 0;
  uint32_t samples = 0;
  uint32_t lastSample = 0;
  uint32_t timeouts = 0;
  uint32_t crcErrors = 0;
  uint32_t errors = 0;
  uint16_t failedRegister = 0;
  uint8_t exception = 0;
  bool requested = false;
};

extern Settings settings;
const Diagnostics *diagnostics(uint8_t index);
const Diagnostics *findByChannel(int number);
void load();
uint8_t channelSpan();
bool validAssignment(ChannelType type, int gpio);
const ChannelConfig *pins(int8_t &tx);
void begin();
void poll();
void requestRead();

}
#endif
