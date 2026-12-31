// SPDX-FileCopyrightText: 2021 Theo Arends
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

// Register initialization and base references are based on the GPL-3.0-or-later
// ADE7953 driver from Tasmota (xnrg_07_ade7953.ino).

#ifdef SUPLA_ADE7953

#include "ADE7953.h"

#include <math.h>
#include <supla/log_wrapper.h>
#include <supla/storage/storage.h>

#ifndef SUPLA_ADE7953_VOLTAGE_REFERENCE
#define SUPLA_ADE7953_VOLTAGE_REFERENCE (26000.0 / 0.9811)
#endif
#ifndef SUPLA_ADE7953_CURRENT_REFERENCE_A
#define SUPLA_ADE7953_CURRENT_REFERENCE_A (100000.0 / 3.747)
#endif
#ifndef SUPLA_ADE7953_CURRENT_REFERENCE_B
#define SUPLA_ADE7953_CURRENT_REFERENCE_B (100000.0 / 3.808)
#endif
#ifndef SUPLA_ADE7953_POWER_REFERENCE_A
#define SUPLA_ADE7953_POWER_REFERENCE_A (154.0 / 3.679)
#endif
#ifndef SUPLA_ADE7953_POWER_REFERENCE_B
#define SUPLA_ADE7953_POWER_REFERENCE_B (154.0 / 3.718)
#endif

namespace Supla {
namespace Sensor {
namespace {
static_assert(SUPLA_ADE7953_VOLTAGE_REFERENCE > 0 &&
                  SUPLA_ADE7953_CURRENT_REFERENCE_A > 0 &&
                  SUPLA_ADE7953_CURRENT_REFERENCE_B > 0 &&
                  SUPLA_ADE7953_POWER_REFERENCE_A > 0 &&
                  SUPLA_ADE7953_POWER_REFERENCE_B > 0,
              "ADE7953 references must be positive");

constexpr uint8_t kAddress = 0x38;
constexpr uint32_t kRetryMs = 10000;
constexpr uint32_t kSampleMs = 1000;
constexpr uint32_t kNoLoadThreshold = 29196;

constexpr uint16_t kConfig = 0x102;
constexpr uint16_t kUnlock = 0x0FE;
constexpr uint16_t kOptimum = 0x120;
constexpr uint16_t kDisableNoLoad = 0x001;
constexpr uint16_t kAccMode = 0x301;
constexpr uint32_t kActNoLoadA = 1UL << 16;
constexpr uint32_t kActNoLoadB = 1UL << 19;
constexpr uint16_t kActiveNoLoad = 0x303;
constexpr uint16_t kReactiveNoLoad = 0x304;
constexpr uint16_t kPhaseA = 0x108;
constexpr uint16_t kPhaseB = 0x109;
constexpr uint16_t kCurrentA = 0x31A;
constexpr uint16_t kCurrentB = 0x31B;
constexpr uint16_t kVoltage = 0x31C;
constexpr uint16_t kPowerA = 0x312;
constexpr uint16_t kPowerB = 0x313;
constexpr uint16_t kCurrentGainA = 0x380;
constexpr uint16_t kVoltageGainA = 0x381;
constexpr uint16_t kPowerGainA = 0x382;
constexpr uint16_t kCurrentGainB = 0x38C;
constexpr uint16_t kPowerGainB = 0x38E;
constexpr uint32_t kDefaultGain = 0x400000;

bool due(uint32_t now, uint32_t target) {
  return static_cast<int32_t>(now - target) >= 0;
}
}  // namespace

void ADE7953Meter::onInit() {
  extChannel.setFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);
  setFwdActEnergy(0, forwardEnergy);
  getChannel()->setStateOffline();
  updateChannelValues();
}

void ADE7953Meter::onSaveState() {
  eeprom.writeEnergy(savedEnergy, forwardEnergy, forwardEnergy, forwardFraction);
}

void ADE7953Meter::onLoadState() {
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                            sizeof(forwardEnergy));
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardFraction),
                            sizeof(forwardFraction));
  if (!isfinite(forwardFraction) || forwardFraction < 0 ||
      forwardFraction >= 1)
    forwardFraction = 0;
  eeprom.restoreEnergy(savedEnergy, forwardEnergy);
}

void ADE7953Meter::resetStorage() {
  forwardEnergy = 0;
  forwardFraction = 0;
  setFwdActEnergy(0, 0);
  Supla::Storage::ScheduleSave(1000);
  updateChannelValues();
}

void ADE7953Meter::acceptSample(double voltage, double current, double power,
                                uint32_t elapsedMs) {
  setVoltage(0, static_cast<uint16_t>(voltage * 100));
  setCurrent(0, static_cast<uint32_t>(current * 1000));
  setPowerActive(0, static_cast<int64_t>(power * 100000));
  if (power > 0 && elapsedMs) {
    forwardFraction += power * elapsedMs / 36000.0;
    const uint64_t whole = static_cast<uint64_t>(forwardFraction);
    if (whole > UINT64_MAX - forwardEnergy) {
      forwardEnergy = UINT64_MAX;
      forwardFraction = 0;
    }
    else {
      forwardEnergy += whole;
      forwardFraction -= whole;
    }
  }
  setFwdActEnergy(0, forwardEnergy);
  eeprom.checkEnergyThreshold(savedEnergy, forwardEnergy);
  getChannel()->setStateOnline();
  updateChannelValues();
}

void ADE7953Meter::setOffline() {
  getChannel()->setStateOffline();
}

ADE7953::ADE7953(TwoWire &wire, int8_t irqPin, int8_t resetPin,
                 ADE7953Meter *inputA, ADE7953Meter *inputB)
    : wire(wire), irqPin(irqPin), resetPin(resetPin), meters{inputA, inputB} {}

void ADE7953::onInit() {
  pinMode(irqPin, INPUT);
  startReset(millis());
}

void ADE7953::iterateAlways() {
  const uint32_t now = millis();
  if (!due(now, nextAction)) return;

  switch (state) {
    case State::ResetLow:
      digitalWrite(resetPin, HIGH);
#if defined(ARDUINO_ARCH_ESP8266) || defined(CONFIG_IDF_TARGET_ESP32C3)
      pinMode(resetPin, INPUT);
#endif
      state = State::WaitReady;
      nextAction = now + 100;
      break;

    case State::WaitReady:
      if (initialize()) {
        state = State::Running;
        failures = 0;
        sampleValid = false;
        nextAction = now;
        SUPLA_LOG_INFO("ADE7953: I2C device found at 0x38");
        unavailableLogged = false;
      }
      else {
        communicationError(now);
      }
      break;

    case State::Running:
      if (readSample(now)) {
        failures = 0;
        nextAction = now + kSampleMs;
      }
      else {
        communicationError(now);
      }
      break;

    case State::Retry:
      startReset(now);
      break;

    case State::Disabled:
      break;
  }
}

void ADE7953::startReset(uint32_t now) {
  failures = 0;
  sampleValid = false;
  setMetersOffline();
  if (resetPin >= 0) {
    digitalWrite(resetPin, LOW);
    pinMode(resetPin, OUTPUT);
    state = State::ResetLow;
    nextAction = now + 1;
  }
  else {
    state = State::WaitReady;
    nextAction = now + 100;
  }
}

bool ADE7953::initialize() {
  wire.beginTransmission(kAddress);
  if (wire.endTransmission() != 0) return false;

  if (!writeRegister(kConfig, 0x0004, 2) ||
      !writeRegister(kUnlock, 0xAD, 1) ||
      !writeRegister(kOptimum, 0x0030, 2) ||
      !writeRegister(kDisableNoLoad, 0x07, 1) ||
      !writeRegister(kActiveNoLoad, kNoLoadThreshold, 4) ||
      !writeRegister(kReactiveNoLoad, kNoLoadThreshold, 4) ||
      !writeRegister(kDisableNoLoad, 0x00, 1) ||
      !writeRegister(kPhaseA, 0, 2) ||
      !writeRegister(kPhaseB, 0, 2) ||
      !writeRegister(kCurrentGainA, kDefaultGain, 4) ||
      !writeRegister(kVoltageGainA, kDefaultGain, 4) ||
      !writeRegister(kPowerGainA, kDefaultGain, 4) ||
      !writeRegister(kCurrentGainB, kDefaultGain, 4) ||
      !writeRegister(kPowerGainB, kDefaultGain, 4))
    return false;

  uint32_t configValue = 0;
  uint32_t optimumValue = 0;
  return readRegister(kConfig, &configValue, 2) && configValue == 0x0004 &&
         readRegister(kOptimum, &optimumValue, 2) && optimumValue == 0x0030;
}

bool ADE7953::readSample(uint32_t now) {
  uint32_t rawVoltage = 0;
  uint32_t rawCurrentA = 0;
  uint32_t rawCurrentB = 0;
  uint32_t rawPowerA = 0;
  uint32_t rawPowerB = 0;
  uint32_t accMode = 0;
  if (!readRegister(kVoltage, &rawVoltage, 4) ||
      !readRegister(kCurrentA, &rawCurrentA, 4) ||
      !readRegister(kCurrentB, &rawCurrentB, 4) ||
      !readRegister(kPowerA, &rawPowerA, 4) ||
      !readRegister(kPowerB, &rawPowerB, 4) ||
      !readRegister(kAccMode, &accMode, 4))
    return false;

  if (accMode & kActNoLoadA) rawPowerA = 0;
  if (accMode & kActNoLoadB) rawPowerB = 0;

  const double voltage =
      rawVoltage / static_cast<double>(SUPLA_ADE7953_VOLTAGE_REFERENCE);
  const double currents[] = {
      rawCurrentA / static_cast<double>(SUPLA_ADE7953_CURRENT_REFERENCE_A),
      rawCurrentB / static_cast<double>(SUPLA_ADE7953_CURRENT_REFERENCE_B)};
  const double powers[] = {
      fabs(static_cast<double>(static_cast<int32_t>(rawPowerA))) /
          SUPLA_ADE7953_POWER_REFERENCE_A,
      fabs(static_cast<double>(static_cast<int32_t>(rawPowerB))) /
          SUPLA_ADE7953_POWER_REFERENCE_B};

  if (!isfinite(voltage) || voltage < 0 || voltage > 655.35) return false;
  for (uint8_t input = 0; input < 2; ++input)
    if (!isfinite(currents[input]) || !isfinite(powers[input]) ||
        currents[input] < 0 || currents[input] > 4294967.0 ||
        powers[input] < 0 || powers[input] > 9.0e13)
      return false;

  const uint32_t elapsedMs = sampleValid && now - lastSample <= 1500
                                 ? now - lastSample
                                 : 0;
  for (uint8_t input = 0; input < 2; ++input)
    meters[input]->acceptSample(voltage, currents[input], powers[input],
                                elapsedMs);
  lastSample = now;
  sampleValid = true;
  return true;
}

bool ADE7953::writeRegister(uint16_t reg, uint32_t value, uint8_t size) {
  wire.beginTransmission(kAddress);
  wire.write(static_cast<uint8_t>(reg >> 8));
  wire.write(static_cast<uint8_t>(reg));
  for (uint8_t i = size; i > 0; --i)
    wire.write(static_cast<uint8_t>(value >> (8 * (i - 1))));
  return wire.endTransmission() == 0;
}

bool ADE7953::readRegister(uint16_t reg, uint32_t *value, uint8_t size) {
  wire.beginTransmission(kAddress);
  wire.write(static_cast<uint8_t>(reg >> 8));
  wire.write(static_cast<uint8_t>(reg));
  if (wire.endTransmission(false) != 0) return false;
  const uint8_t received = wire.requestFrom(kAddress, size);
  if (received != size) {
    for (uint8_t i = 0; i < received; ++i) wire.read();
    return false;
  }
  uint32_t result = 0;
  for (uint8_t i = 0; i < size; ++i) {
    const int byte = wire.read();
    if (byte < 0) return false;
    result = (result << 8) | static_cast<uint8_t>(byte);
  }
  *value = result;
  return true;
}

void ADE7953::communicationError(uint32_t now) {
  sampleValid = false;
  setMetersOffline();
  if (state == State::Running && ++failures < 3) {
    nextAction = now + kSampleMs;
    return;
  }
  if (!unavailableLogged) {
    SUPLA_LOG_WARNING("ADE7953: communication failed, retrying");
    unavailableLogged = true;
  }
  state = State::Retry;
  nextAction = now + kRetryMs;
}

void ADE7953::setMetersOffline() {
  meters[0]->setOffline();
  meters[1]->setOffline();
}

}  // namespace Sensor
}  // namespace Supla

#endif
