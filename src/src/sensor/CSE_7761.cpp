// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_CSE7761
#include "CSE_7761.h"
#include "../html/HLWCalibrationParameters.h"
#include <float.h>
#include <math.h>
#include <string.h>
#include <supla/log_wrapper.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

namespace Supla {
namespace Sensor {
namespace {
constexpr char calibrationKey[] = "cseCal1";
constexpr char legacyPowCtCalibrationKey[] = "pctCal1";
constexpr uint8_t powCtCalibrationFlag = 0x80;
const uint8_t configurationRegisters[] = {0x80, 0x81, 0x93, 0x9D};
const uint16_t configurationValues[] = {0xFF04, 0x1183, 0x0FC1, 0x3290};
const uint16_t configurationMasks[] = {0x07FF, 0x1DFF, 0x1FFF, 0xFFFF};
}

void CSE7761Meter::onInit() {
  extChannel.setFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);
  setFwdActEnergy(0, forwardEnergy);
  setRvrActEnergy(0, reverseEnergy);
}

void CSE7761Meter::onSaveState() {
  eeprom.writeEnergy(savedEnergy, forwardEnergy + reverseEnergy, forwardEnergy, reverseEnergy);
}

void CSE7761Meter::onLoadState() {
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardEnergy),
                          sizeof(forwardEnergy));
  Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&reverseEnergy),
                          sizeof(reverseEnergy));
  eeprom.restoreEnergy(savedEnergy, forwardEnergy + reverseEnergy);
}

void CSE7761Meter::resetStorage() {
  forwardEnergy = reverseEnergy = 0;
  forwardFraction = reverseFraction = 0;
  setFwdActEnergy(0, 0);
  setRvrActEnergy(0, 0);
  Supla::Storage::ScheduleSave(1000);
  updateChannelValues();
}

void CSE7761Meter::acceptSample(double voltage, double current, double power,
                              uint32_t elapsedMs) {
  if (!isfinite(voltage) || !isfinite(current) || !isfinite(power) ||
      voltage < 0 || voltage > 655.35 || current < 0 ||
      current > 2147483.647 || fabs(power) > 9.0e13) return;
  setVoltage(0, static_cast<uint16_t>(voltage * 100));
  setCurrent(0, static_cast<uint32_t>(current * 1000));
  setPowerActive(0, static_cast<int64_t>(power * 100000));
  double &fraction = power >= 0 ? forwardFraction : reverseFraction;
  uint64_t &energy = power >= 0 ? forwardEnergy : reverseEnergy;
  fraction += fabs(power) * elapsedMs / 36000.0;
  const uint64_t whole = static_cast<uint64_t>(fraction);
  energy += whole;
  fraction -= whole;
  setFwdActEnergy(0, forwardEnergy);
  eeprom.checkEnergyThreshold(savedEnergy, forwardEnergy + reverseEnergy);
  setRvrActEnergy(0, reverseEnergy);
  updateChannelValues();
}

CSE_7761::CSE_7761(Stream &serial, CSE7761Meter *inputA, CSE7761Meter *inputB,
                   bool powCt)
    : serial(serial), meters{inputA, inputB}, powCt(powCt) {
  Html::HLWCalibrationParameters::instance().cse7761 = this;
}

bool CSE_7761::setInputScaling(uint8_t input, double current, double power) {
  if (input >= 2 || !isfinite(current) || current <= 0 ||
      !isfinite(power) || power == 0) return false;
  currentScale[input] = current;
  powerScale[input] = power;
  lastSample = 0;
  return true;
}

bool CSE_7761::setVoltageScaling(double scale) {
  if (!isfinite(scale) || scale <= 0) return false;
  voltageScale = scale;
  lastSample = 0;
  return true;
}

int CSE_7761::calibrationChannel(uint8_t input) const {
  return input < (powCt ? 1 : 2) && meters[input] ?
      meters[input]->getChannel()->getChannelNumber() : -1;
}

bool CSE_7761::calibrateInput(uint8_t input, double referenceCurrent, double referencePower) {
  if (calibrationChannel(input) < 0 || !lastSample || millis() - lastSample > 2000 ||
      !isfinite(referenceCurrent) || !isfinite(referencePower) ||
      referenceCurrent < 0 || referencePower < 0 ||
      (referenceCurrent == 0 && referencePower == 0) ||
      (referenceCurrent > 0 && lastCurrent[input] <= 0) ||
      (referencePower > 0 && lastPower[input] == 0)) return false;

  const double current = referenceCurrent > 0 ? referenceCurrent / lastCurrent[input] : currentScale[input];
  const double power = referencePower > 0 ? referencePower / fabs(lastPower[input]) : fabs(powerScale[input]);
  if (!(current >= FLT_MIN && current <= FLT_MAX && power >= FLT_MIN && power <= FLT_MAX))
    return false;
  const float currentFactor = current;
  const float powerFactor = powerScale[input] < 0 ? -power : power;
  if (currentFactor == currentScale[input] && powerFactor == powerScale[input]) return true;

  uint8_t data[1 + 4 * sizeof(float)] = {uint8_t(powCt ? powCtCalibrationFlag : 0)};
  size_t size = 1;
  for (uint8_t i = 0; i < 2; ++i) {
    const float scales[] = {i == input ? currentFactor : float(currentScale[i]),
                            i == input ? powerFactor : float(powerScale[i])};
    if (calibrationChannel(i) < 0 || (scales[0] == 1 && scales[1] == 1)) continue;
    data[0] |= 1U << i;
    memcpy(data + size, scales, sizeof(scales));
    size += sizeof(scales);
  }
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  if (size > 1) {
    if (!cfg->setBlob(calibrationKey, reinterpret_cast<const char *>(data), size)) return false;
  } else if (cfg->getBlobSize(calibrationKey) >= 0 && !cfg->eraseKey(calibrationKey)) {
    return false;
  }
  if (cfg->getBlobSize(legacyPowCtCalibrationKey) >= 0) cfg->eraseKey(legacyPowCtCalibrationKey);
  setInputScaling(input, currentFactor, powerFactor);
  cfg->saveWithDelay(1000);
  return true;
}

void CSE_7761::loadCalibration() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;

  uint8_t data[1 + 4 * sizeof(float)] = {};
  const int size = cfg->getBlobSize(calibrationKey);
  if (size < 0 && powCt) {
    float scales[2];
    if (cfg->getBlobSize(legacyPowCtCalibrationKey) == static_cast<int>(sizeof(scales)) &&
        cfg->getBlob(legacyPowCtCalibrationKey, reinterpret_cast<char *>(scales), sizeof(scales)) &&
        scales[1] > 0)
      setInputScaling(0, scales[0], scales[1]);
    return;
  }
  if (size < 1 || size > static_cast<int>(sizeof(data)) ||
      !cfg->getBlob(calibrationKey, reinterpret_cast<char *>(data), size) ||
      bool(data[0] & powCtCalibrationFlag) != powCt) return;

  const uint8_t inputs = data[0] & ~powCtCalibrationFlag;
  const size_t count = bool(inputs & 1) + bool(inputs & 2);
  if (inputs > (powCt ? 1 : 3) || static_cast<size_t>(size) != 1 + count * 2 * sizeof(float)) return;
  size_t offset = 1;
  for (uint8_t i = 0; i < 2; ++i) {
    if (!(inputs & (1U << i))) continue;
    float scales[2];
    memcpy(scales, data + offset, sizeof(scales));
    if (calibrationChannel(i) >= 0) setInputScaling(i, scales[0], scales[1]);
    offset += sizeof(scales);
  }
}

void CSE_7761::onInit() {
  loadCalibration();
  step = 0;
  pending = false;
  verifyWrite = false;
  retries = 0;
  lastSample = 0;
  nextAction = millis();
  SUPLA_LOG_INFO("CSE7761: initializing");
}

bool CSE_7761::writeRegister(uint8_t reg, uint16_t value, uint8_t size) {
  uint8_t frame[5] = {0xA5, reg, 0, 0, 0};
  if (size == 2) frame[2] = value >> 8;
  frame[1 + size] = value & 0xFF;
  uint8_t sum = 0;
  for (uint8_t i = 0; i < 2 + size; ++i) sum += frame[i];
  frame[2 + size] = static_cast<uint8_t>(~sum);
  if (serial.write(frame, 3 + size) != static_cast<size_t>(3 + size)) {
    readRegister = reg;
    communicationFailure();
    return false;
  }
  nextAction = millis() + 5;
  return true;
}

void CSE_7761::requestRead(uint8_t reg, uint8_t size) {
  const int available = serial.available();
  for (int i = 0; i < available && i < 32; ++i) serial.read();
  if (available > 32) {
    nextAction = millis() + 1;
    return;
  }
  const uint8_t frame[2] = {0xA5, reg};
  readRegister = reg;
  if (serial.write(frame, sizeof(frame)) != sizeof(frame)) {
    communicationFailure();
    return;
  }
  readSize = size;
  received = 0;
  requestedAt = millis();
  pending = true;
}

void CSE_7761::communicationFailure() {
  pending = false;
  if (++retries < 3) {
    nextAction = millis() + 5;
    return;
  }
  if (!errorLogged) {
    SUPLA_LOG_WARNING("CSE7761: communication/response error at register 0x%02x",
                      static_cast<unsigned>(readRegister));
    errorLogged = true;
  }
  step = 0;
  verifyWrite = false;
  retries = 0;
  lastSample = 0;
  nextAction = millis() + 5000;
}

uint16_t CSE_7761::configurationValue(uint8_t index) const {
  return powCt && index == 0 ? 0xFE00 : configurationValues[index];
}

void CSE_7761::acceptRead(uint32_t value) {
  if (step == 1) {
    if (value != 0x0A04) {
      communicationFailure();
      return;
    }
    SUPLA_LOG_INFO("CSE7761: detected");
  } else if (step >= 2 && step <= 9) {
    coefficients.values[step - 2] = value;
    SUPLA_LOG_DEBUG("CSE7761: coefficient %u = %u", static_cast<unsigned>(step - 2),
                    static_cast<unsigned>(value));
  } else if (step == 10) {
    const uint16_t calculated = coefficients.checksum();
    (void)calculated;
    const bool factory = coefficients.useFactoryOrDefaults(value, !powCt);
    SUPLA_LOG_DEBUG("CSE7761: calibration checksum stored=%04x calculated=%04x valid=%u",
                    static_cast<unsigned>(value), static_cast<unsigned>(calculated),
                    static_cast<unsigned>(factory));
    if (!factory) {
      SUPLA_LOG_WARNING("CSE7761: invalid factory calibration; using default U/I/P coefficients");
    } else {
      SUPLA_LOG_INFO("CSE7761: using factory calibration");
    }
  } else if (step == 12 && !(value & 0x10)) {
    communicationFailure();
    return;
  } else if (step >= 13 && step <= 16) {
    const uint16_t mask = configurationMasks[step - 13];
    if ((value & mask) != (configurationValue(step - 13) & mask)) {
      communicationFailure();
      return;
    }
    verifyWrite = false;
  } else if (step >= 19 && step <= 23) {
    if ((step <= 20 || (step == 21 && !powCt)) && value >= 0x800000) {
      communicationFailure();
      return;
    }
    sample[step - 19] = value;
  }
  retries = 0;
  ++step;
  if (step == (powCt ? 23 : 24)) {
    publishSample();
    step = 18;
    nextAction = millis() + 1000;
  }
}

void CSE_7761::publishSample() {
  const uint32_t now = millis();
  const uint32_t elapsed = lastSample ? now - lastSample : 0;
  lastSample = now;
  const double voltage = coefficients.voltage(sample[0]) * voltageScale;
  if (powCt) {
    constexpr uint32_t noLoadThreshold = 1600;
    constexpr double currentAndPowerScale = 5;
    const double current = sample[1] < noLoadThreshold ? 0 :
        coefficients.current(0, sample[1]) * currentAndPowerScale;
    double power = current == 0 ? 0 : fabs(coefficients.power(0, sample[3])) * currentAndPowerScale;
    if (sample[2] & 0x800000) power = -power;
    lastCurrent[0] = current;
    lastPower[0] = power;
    if (meters[0])
      meters[0]->acceptSample(voltage, current * currentScale[0], power * powerScale[0],
                              elapsed <= 2000 ? elapsed : 0);
    return;
  }
  for (uint8_t i = 0; i < 2; ++i) {
    if (!meters[i]) continue;
    const double current = coefficients.current(i, sample[1 + i]);
    const double power = coefficients.power(i, sample[3 + i]);
    lastCurrent[i] = current;
    lastPower[i] = power;
    meters[i]->acceptSample(voltage, current * currentScale[i],
        (consumptionOnly ? fabs(power) : power) * powerScale[i],
        elapsed <= 2000 ? elapsed : 0);
  }
}

void CSE_7761::iterateAlways() {
  const uint32_t now = millis();
  if (pending) {
    for (uint8_t i = 0; i < sizeof(response) && serial.available() &&
         received < readSize + 1; ++i) {
      const int byte = serial.read();
      if (byte < 0) break;
      response[received++] = byte;
    }
    if (received == readSize + 1) {
      uint8_t sum = 0xA5 + readRegister;
      uint32_t value = 0;
      for (uint8_t i = 0; i < readSize; ++i) {
        sum += response[i];
        value = (value << 8) | response[i];
      }
      if (response[readSize] != static_cast<uint8_t>(~sum)) {
        communicationFailure();
        return;
      }
      pending = false;
      acceptRead(value);
    } else if (now - requestedAt >= 20) {
      communicationFailure();
    }
    return;
  }
  if (static_cast<int32_t>(now - nextAction) < 0) return;
  if (step == 0) {
    if (!writeRegister(0xEA, 0x96, 1)) return;
    nextAction = now + 20;
    step = 1;
  } else if (step == 1) {
    requestRead(0x00, 2);
  } else if (step <= 9) {
    requestRead(0x70 + step - 2, 2);
  } else if (step == 10) {
    requestRead(0x6F, 2);
  } else if (step == 11) {
    if (!writeRegister(0xEA, 0xE5, 1)) return;
    ++step;
  } else if (step == 12) {
    requestRead(0x43, 1);
  } else if (step <= 16) {
    if (verifyWrite) {
      requestRead(configurationRegisters[step - 13] & 0x7F, 2);
    } else if (writeRegister(configurationRegisters[step - 13],
                             configurationValue(step - 13), 2)) {
      verifyWrite = true;
    }
  } else if (step == 17) {
    if (!writeRegister(0xEA, 0xDC, 1)) return;
    ++step;
    errorLogged = false;
    SUPLA_LOG_INFO("CSE7761: initialization complete");
  } else {
    if (step == 18) step = 19;
    static const uint8_t registers[] = {0x26, 0x24, 0x25, 0x2C, 0x2D};
    requestRead(powCt && step == 21 ? 0x27 : registers[step - 19], step >= 22 ? 4 : 3);
  }
}

}  // namespace Sensor
}  // namespace Supla
#endif
