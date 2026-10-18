// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_BL0939
#include "BL0939.h"
#include <math.h>
#include <supla/log_wrapper.h>
#include <supla/storage/storage.h>

#ifndef SUPLA_BL0939_VOLTAGE_REFERENCE
#define SUPLA_BL0939_VOLTAGE_REFERENCE (79931.0 * 0.51 * 1000 / (1.218 * (1950 + 0.51)))
#endif
#ifndef SUPLA_BL0939_CURRENT_REFERENCE
#define SUPLA_BL0939_CURRENT_REFERENCE (324004.0 / 1.218)
#endif
#ifndef SUPLA_BL0939_POWER_REFERENCE
#define SUPLA_BL0939_POWER_REFERENCE (4046.0 * 0.51 * 1000 / (1.218 * 1.218 * (1950 + 0.51)))
#endif

namespace Supla {
namespace Sensor {
namespace {
// Sonoff Dual R3 v2: 1 mOhm shunt, 1950/0.51 kOhm divider, 1.218 V reference.
constexpr double voltageReference = SUPLA_BL0939_VOLTAGE_REFERENCE;
constexpr double currentReference = SUPLA_BL0939_CURRENT_REFERENCE;
constexpr double powerReference = SUPLA_BL0939_POWER_REFERENCE;
constexpr uint8_t registers[] = {0x19, 0x1A, 0x18};
constexpr uint32_t values[] = {0x5A5A5A, 0x55, 0x1000};

uint32_t read24(const uint8_t *bytes) {
  return static_cast<uint32_t>(bytes[0]) |
         (static_cast<uint32_t>(bytes[1]) << 8) |
         (static_cast<uint32_t>(bytes[2]) << 16);
}
}

void BL0939Meter::onInit() {
  extChannel.setFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);
  setFwdActEnergy(0, forwardEnergy);
}

void BL0939Meter::onSaveState() {
  Supla::Storage::WriteState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                           sizeof(forwardEnergy));
  Supla::Storage::WriteState(reinterpret_cast<unsigned char *>(&forwardFraction),
                           sizeof(forwardFraction));
}

void BL0939Meter::onLoadState() {
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                          sizeof(forwardEnergy));
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardFraction),
                          sizeof(forwardFraction));
  if (!isfinite(forwardFraction) || forwardFraction < 0 || forwardFraction >= 1)
    forwardFraction = 0;
}

void BL0939Meter::resetStorage() {
  forwardEnergy = 0;
  forwardFraction = 0;
  setFwdActEnergy(0, 0);
  Supla::Storage::ScheduleSave(1000);
  updateChannelValues();
}

void BL0939Meter::acceptSample(double voltage, double current, double power,
                              uint32_t elapsedMs) {
  setVoltage(0, static_cast<uint16_t>(voltage));
  setCurrent(0, static_cast<uint32_t>(current));
  setPowerActive(0, static_cast<int64_t>(power));
  if (power > 0) {
    forwardFraction += power * elapsedMs / 3600000000.0;
    const uint64_t whole = static_cast<uint64_t>(forwardFraction);
    forwardEnergy += whole;
    forwardFraction -= whole;
  }
  setFwdActEnergy(0, forwardEnergy);
  updateChannelValues();
}

BL0939::BL0939(Stream &serial, BL0939Meter *inputA,
               BL0939Meter *inputB)
    : serial(serial), meters{inputA, inputB} {}

void BL0939::onInit() {
  nextAction = millis();
  if (voltageReference <= 0 || currentReference <= 0 || powerReference <= 0)
    SUPLA_LOG_WARNING("BL0939: board scaling missing, measurements disabled");
}

void BL0939::iterateAlways() {
  pollSerial();
}

void BL0939::pollSerial() {
  const uint32_t now = millis();
  if (pending) {
    for (uint8_t i = 0; i < sizeof(response) && serial.available(); ++i) {
      const int byte = serial.read();
      if (byte < 0) break;
      if (!received && byte != 0x55) continue;
      response[received++] = static_cast<uint8_t>(byte);
      if (received == sizeof(response)) {
        uint8_t sum = 0x55;
        for (uint8_t j = 0; j < sizeof(response) - 1; ++j)
          sum += response[j];
        if (response[34] == static_cast<uint8_t>(~sum))
          publishSample();
        else
          sampleValid = false;
        received = 0;
        pending = false;
        nextAction = now + 1000;
        return;
      }
    }
    if (now - requestedAt >= 250) {
      sampleValid = false;
      received = 0;
      pending = false;
      nextAction = now + 1000;
    }
    return;
  }
  if (static_cast<int32_t>(now - nextAction) < 0) return;
  if (step < sizeof(registers)) {
    const uint32_t value = values[step];
    uint8_t command[6] = {0xA5, registers[step],
                         static_cast<uint8_t>(value),
                         static_cast<uint8_t>(value >> 8),
                         static_cast<uint8_t>(value >> 16), 0};
    uint8_t sum = 0;
    for (uint8_t i = 0; i < sizeof(command) - 1; ++i) sum += command[i];
    command[5] = static_cast<uint8_t>(~sum);
    serial.write(command, sizeof(command));
    ++step;
    nextAction = now + (step == sizeof(registers) ? 1000 : 20);
    return;
  }
  for (uint8_t i = 0; i < sizeof(response) && serial.available(); ++i)
    serial.read();
  if (serial.available()) {
    nextAction = now + 1;
    return;
  }
  const uint8_t request[] = {0x55, 0xAA};
  serial.write(request, sizeof(request));
  requestedAt = millis();
  received = 0;
  pending = true;
}

void BL0939::publishSample() {
  if (voltageReference <= 0 || currentReference <= 0 || powerReference <= 0)
    return;
  const double voltage = read24(response + 10) / voltageReference * 100;
  const uint32_t now = millis();
  const uint32_t elapsedMs = sampleValid && now - lastSample <= 1500
                                 ? now - lastSample : 0;
  bool valid = true;
  for (uint8_t input = 0; input < 2; ++input) {
    const double current = read24(response + 4 + input * 3) / currentReference * 1000;
    const uint32_t rawPower = read24(response + 16 + input * 3);
    const int32_t signedPower = static_cast<int32_t>(rawPower) -
                                ((rawPower & 0x800000) ? 0x1000000 : 0);
    const double power = signedPower / powerReference * 100000;
    if (!isfinite(voltage) || !isfinite(current) || !isfinite(power) ||
        voltage < 0 || voltage > 65535 || current < 0 ||
        current > 2147483647.0 || fabs(power) > 9.0e18) {
      valid = false;
      continue;
    }
    meters[input]->acceptSample(voltage, current, power, elapsedMs);
  }
  lastSample = now;
  sampleValid = valid;
}

}  // namespace Sensor
}  // namespace Supla
#endif
