// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_BL0942
#include "BL0942.h"
#include <math.h>
#include "../device/device_config.h"
#include "../device/device_utils.h"
#include <supla/storage/storage.h>

#ifndef SUPLA_BL0942_VOLTAGE_REFERENCE
#define SUPLA_BL0942_VOLTAGE_REFERENCE 15187.0
#endif
#ifndef SUPLA_BL0942_CURRENT_REFERENCE
#define SUPLA_BL0942_CURRENT_REFERENCE 251213.0
#endif
#ifndef SUPLA_BL0942_POWER_REFERENCE
#define SUPLA_BL0942_POWER_REFERENCE 596.0
#endif

namespace Supla {
namespace Sensor {
namespace {
constexpr double voltageReference = SUPLA_BL0942_VOLTAGE_REFERENCE;
constexpr double currentReference = SUPLA_BL0942_CURRENT_REFERENCE;
constexpr double powerReference = SUPLA_BL0942_POWER_REFERENCE;
uint32_t read24(const uint8_t *bytes) {
  return static_cast<uint32_t>(bytes[0]) |
         (static_cast<uint32_t>(bytes[1]) << 8) |
         (static_cast<uint32_t>(bytes[2]) << 16);
}
}

void BL0942::begin(const ChannelConfig &rx, const ChannelConfig &tx) {
  const uint8_t option = rx.group >= 1 && rx.group <= 8 ? rx.group - 1 : 0;
  const unsigned long baud = 4800UL << (option & 3);
#if defined(ARDUINO_ARCH_ESP8266)
  auto *uart = DeviceUtils::createSoftwareSerial(rx.gpio, tx.gpio, baud,
                                                SWSERIAL_8N1);
#else
  auto *uart = DeviceUtils::requestHardwareSerial(CHANNEL_BL0942_RX, rx.gpio,
                                                 tx.gpio, baud, SERIAL_8N1);
#endif
  if (!uart) return;
  auto *meter = new BL0942(*uart, option >= 4);
  meter->getChannel()->setChannelNumber(rx.suplaChannelNumber);
}

BL0942::BL0942(Stream &serial, bool signedPower)
    : serial(serial), signedPower(signedPower) {}

void BL0942::onInit() {
  extChannel.setFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);
  setFwdActEnergy(0, forwardEnergy);
}

void BL0942::onSaveState() {
  Supla::Storage::WriteState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                           sizeof(forwardEnergy));
  Supla::Storage::WriteState(reinterpret_cast<unsigned char *>(&forwardFraction),
                           sizeof(forwardFraction));
}

void BL0942::onLoadState() {
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                          sizeof(forwardEnergy));
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardFraction),
                          sizeof(forwardFraction));
  if (!isfinite(forwardFraction) || forwardFraction < 0 || forwardFraction >= 1)
    forwardFraction = 0;
}

void BL0942::resetStorage() {
  forwardEnergy = 0;
  forwardFraction = 0;
  setFwdActEnergy(0, 0);
  Supla::Storage::ScheduleSave(1000);
  updateChannelValues();
}

void BL0942::iterateAlways() {
  const uint32_t now = millis();
  if (pending) {
    for (uint8_t i = 0; i < sizeof(response) && serial.available(); ++i) {
      const int byte = serial.read();
      if (byte < 0) break;
      if (!received && byte != 0x55) continue;
      response[received++] = static_cast<uint8_t>(byte);
      if (received == sizeof(response)) {
        uint8_t sum = 0x58;
        for (uint8_t j = 0; j < sizeof(response) - 1; ++j)
          sum += response[j];
        if (response[sizeof(response) - 1] == static_cast<uint8_t>(~sum))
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
  for (uint8_t i = 0; i < sizeof(response) && serial.available(); ++i)
    serial.read();
  if (serial.available()) {
    nextAction = now + 1;
    return;
  }
  const uint8_t request[] = {0x58, 0xAA};
  serial.write(request, sizeof(request));
  requestedAt = millis();
  received = 0;
  pending = true;
}

void BL0942::publishSample() {
  if (!isfinite(voltageReference) || !isfinite(currentReference) ||
      !isfinite(powerReference) || voltageReference <= 0 ||
      currentReference <= 0 || powerReference <= 0) {
    sampleValid = false;
    return;
  }
  const double voltage = read24(response + 4) / voltageReference * 100;
  const double current = read24(response + 1) / currentReference * 1000;
  const uint32_t rawPower = read24(response + 10);
  const int32_t value = static_cast<int32_t>(rawPower) -
                       ((rawPower & 0x800000) ? 0x1000000 : 0);
  const double power = (signedPower ? value : fabs(value)) / powerReference * 100000;
  if (!isfinite(voltage) || !isfinite(current) || !isfinite(power) ||
      voltage < 0 || voltage > 65535 || current < 0 ||
      current > 2147483647.0 || fabs(power) > 9.0e18) {
    sampleValid = false;
    return;
  }
  const uint32_t now = millis();
  const uint32_t elapsedMs = sampleValid && now - lastSample <= 1500
                                 ? now - lastSample : 0;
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
  lastSample = now;
  sampleValid = true;
}

}  // namespace Sensor
}  // namespace Supla
#endif
