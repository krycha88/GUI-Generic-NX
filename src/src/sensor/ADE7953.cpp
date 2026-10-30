// SPDX-FileCopyrightText: 2021 Theo Arends
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

// Register initialization and default scaling are based on the GPL-3.0-or-later
// ADE7953 driver from Tasmota (xnrg_07_ade7953.ino).

#ifdef SUPLA_ADE7953

#include "ADE7953.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <supla/log_wrapper.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

#include "../html/web_message.h"
#include "../network/flash_web.h"

#ifndef SUPLA_ADE7953_VOLTAGE_REFERENCE
#define SUPLA_ADE7953_VOLTAGE_REFERENCE 26000UL
#endif
#ifndef SUPLA_ADE7953_CURRENT_REFERENCE_A
#define SUPLA_ADE7953_CURRENT_REFERENCE_A 100000UL
#endif
#ifndef SUPLA_ADE7953_CURRENT_REFERENCE_B
#define SUPLA_ADE7953_CURRENT_REFERENCE_B 100000UL
#endif
#ifndef SUPLA_ADE7953_POWER_REFERENCE_A
#define SUPLA_ADE7953_POWER_REFERENCE_A 154UL
#endif
#ifndef SUPLA_ADE7953_POWER_REFERENCE_B
#define SUPLA_ADE7953_POWER_REFERENCE_B 154UL
#endif

namespace Supla {
namespace Sensor {
namespace {
constexpr uint8_t kAddress = 0x38;
constexpr uint8_t kCalibrationVersion = 1;
constexpr char kCalibrationKey[] = "adeCal";
constexpr uint32_t kRetryMs = 10000;
constexpr uint32_t kSampleMs = 1000;
constexpr uint32_t kNoLoadThreshold = 29196;

constexpr uint16_t kConfig = 0x102;
constexpr uint16_t kUnlock = 0x0FE;
constexpr uint16_t kOptimum = 0x120;
constexpr uint16_t kDisableNoLoad = 0x001;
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

ADE7953::Calibration ADE7953::calibration = {
    kCalibrationVersion,
    SUPLA_ADE7953_VOLTAGE_REFERENCE,
    SUPLA_ADE7953_CURRENT_REFERENCE_A,
    SUPLA_ADE7953_CURRENT_REFERENCE_B,
    SUPLA_ADE7953_POWER_REFERENCE_A,
    SUPLA_ADE7953_POWER_REFERENCE_B};
ADE7953::Calibration ADE7953::pendingCalibration = ADE7953::calibration;
bool ADE7953::calibrationLoaded = false;
bool ADE7953::calibrationPending = false;
bool ADE7953::calibrationInvalid = false;

void ADE7953Meter::onInit() {
  extChannel.setFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);
  setFwdActEnergy(0, forwardEnergy);
  getChannel()->setStateOffline();
  updateChannelValues();
}

void ADE7953Meter::onSaveState() {
  Supla::Storage::WriteState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                             sizeof(forwardEnergy));
  Supla::Storage::WriteState(reinterpret_cast<unsigned char *>(&forwardFraction),
                             sizeof(forwardFraction));
}

void ADE7953Meter::onLoadState() {
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                            sizeof(forwardEnergy));
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardFraction),
                            sizeof(forwardFraction));
  if (!isfinite(forwardFraction) || forwardFraction < 0 ||
      forwardFraction >= 1)
    forwardFraction = 0;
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
  loadCalibration();
  pinMode(irqPin, INPUT);
  if (!validCalibration(calibration)) {
    SUPLA_LOG_ERROR("ADE7953: invalid calibration, measurements disabled");
    setMetersOffline();
    state = State::Disabled;
    return;
  }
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
  if (!readRegister(kVoltage, &rawVoltage, 4) ||
      !readRegister(kCurrentA, &rawCurrentA, 4) ||
      !readRegister(kCurrentB, &rawCurrentB, 4) ||
      !readRegister(kPowerA, &rawPowerA, 4) ||
      !readRegister(kPowerB, &rawPowerB, 4))
    return false;

  const double voltage = rawVoltage / static_cast<double>(calibration.voltage);
  const double currents[] = {
      rawCurrentA / static_cast<double>(calibration.currentA),
      rawCurrentB / static_cast<double>(calibration.currentB)};
  const double powers[] = {
      fabs(static_cast<double>(static_cast<int32_t>(rawPowerA))) /
          calibration.powerA,
      fabs(static_cast<double>(static_cast<int32_t>(rawPowerB))) /
          calibration.powerB};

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

bool ADE7953::validCalibration(const Calibration &value) {
  return value.version == kCalibrationVersion && value.voltage > 0 &&
         value.currentA > 0 && value.currentB > 0 && value.powerA > 0 &&
         value.powerB > 0;
}

bool ADE7953::defaultCalibration(const Calibration &value) {
  const Calibration defaults = {kCalibrationVersion,
                                SUPLA_ADE7953_VOLTAGE_REFERENCE,
                                SUPLA_ADE7953_CURRENT_REFERENCE_A,
                                SUPLA_ADE7953_CURRENT_REFERENCE_B,
                                SUPLA_ADE7953_POWER_REFERENCE_A,
                                SUPLA_ADE7953_POWER_REFERENCE_B};
  return memcmp(&value, &defaults, sizeof(value)) == 0;
}

void ADE7953::loadCalibration() {
  static_assert(sizeof(Calibration) == 21,
                "Unexpected ADE7953 calibration size");
  if (calibrationLoaded) return;
  calibrationLoaded = true;
  auto cfg = Supla::Storage::ConfigInstance();
  Calibration stored = {};
  if (cfg && cfg->getBlobSize(kCalibrationKey) == sizeof(stored) &&
      cfg->getBlob(kCalibrationKey, reinterpret_cast<char *>(&stored),
                   sizeof(stored)) &&
      validCalibration(stored))
    calibration = stored;
  pendingCalibration = calibration;
}

void ADE7953::sendCalibration(Supla::WebSender *sender) {
  loadCalibration();
  Supla::sendFlash(sender, PSTR("<div class='box'><h3>ADE7953 calibration</h3>"
                               "<p>Raw register counts per displayed unit.</p>"));
  const char *keys[] = {"ade_v", "ade_ia", "ade_ib", "ade_pa", "ade_pb"};
  const char *labels[] = {"Voltage counts/V", "Current A counts/A",
                          "Current B counts/A", "Power A counts/W",
                          "Power B counts/W"};
  const uint32_t values[] = {calibration.voltage, calibration.currentA,
                             calibration.currentB, calibration.powerA,
                             calibration.powerB};
  for (uint8_t i = 0; i < 5; ++i) {
    Supla::sendFlash(sender, PSTR("<div class='form-field'><label for='"));
    sender->send(keys[i]);
    Supla::sendFlash(sender, PSTR("'>"));
    sender->send(labels[i]);
    Supla::sendFlash(sender, PSTR("</label><input type='number' min='1' max='100000000' name='"));
    sender->send(keys[i]);
    Supla::sendFlash(sender, PSTR("' id='"));
    sender->send(keys[i]);
    Supla::sendFlash(sender, PSTR("' value='"));
    char text[12];
    snprintf(text, sizeof(text), "%lu", static_cast<unsigned long>(values[i]));
    sender->send(text);
    Supla::sendFlash(sender, PSTR("' required></div>"));
  }
  Supla::sendFlash(sender, PSTR("</div>"));
}

bool ADE7953::handleCalibration(const char *key, const char *value) {
  uint32_t *target = nullptr;
  if (!strcmp(key, "ade_v")) target = &pendingCalibration.voltage;
  else if (!strcmp(key, "ade_ia")) target = &pendingCalibration.currentA;
  else if (!strcmp(key, "ade_ib")) target = &pendingCalibration.currentB;
  else if (!strcmp(key, "ade_pa")) target = &pendingCalibration.powerA;
  else if (!strcmp(key, "ade_pb")) target = &pendingCalibration.powerB;
  else return false;

  if (!calibrationPending) {
    loadCalibration();
    pendingCalibration = calibration;
    calibrationPending = true;
    calibrationInvalid = false;
  }
  char *end = nullptr;
  const unsigned long parsed = strtoul(value, &end, 10);
  if (!value[0] || !end || *end || parsed == 0 || parsed > 100000000UL)
    calibrationInvalid = true;
  else
    *target = static_cast<uint32_t>(parsed);
  return true;
}

void ADE7953::finishCalibration() {
  if (!calibrationPending) return;
  calibrationPending = false;
  if (calibrationInvalid || !validCalibration(pendingCalibration)) {
    WebMessage::error("Invalid ADE7953 calibration");
    return;
  }
  if (memcmp(&pendingCalibration, &calibration, sizeof(calibration)) == 0)
    return;

  auto cfg = Supla::Storage::ConfigInstance();
  bool saved = false;
  if (cfg) {
    if (defaultCalibration(pendingCalibration))
      saved = cfg->getBlobSize(kCalibrationKey) < 0 ||
              cfg->eraseKey(kCalibrationKey);
    else
      saved = cfg->setBlob(kCalibrationKey,
                           reinterpret_cast<const char *>(&pendingCalibration),
                           sizeof(pendingCalibration));
  }
  if (!saved) {
    WebMessage::error("ADE7953 calibration save failed");
    return;
  }
  calibration = pendingCalibration;
  WebMessage::success("ADE7953 calibration saved");
}

}  // namespace Sensor
}  // namespace Supla

#endif
