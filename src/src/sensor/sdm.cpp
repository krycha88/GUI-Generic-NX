// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_SDM
#include "sdm.h"
#include "../device/device_config.h"
#include "../device/device_utils.h"
#include "../language/language.h"
#include <supla/sensor/one_phase_electricity_meter.h>
#include <supla/sensor/general_purpose_meter.h>
#include <supla/sensor/general_purpose_measurement.h>
#include <math.h>
#include <new>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif

namespace Sdm {

bool validAssignment(ChannelType type, int gpio) {
  if (type != CHANNEL_SDM_RX && type != CHANNEL_SDM_TX) return true;
#ifdef ARDUINO_ARCH_ESP8266
  if (gpio < 0 || gpio > (type == CHANNEL_SDM_TX ? 16 : 15) ||
      (gpio >= 6 && gpio <= 11)) return false;
#else
  if (gpio < 0 || gpio >= GPIO_NUM_MAX || !GPIO_IS_VALID_GPIO(gpio)) return false;
  if (type == CHANNEL_SDM_TX && !GPIO_IS_VALID_OUTPUT_GPIO(gpio)) return false;
#endif
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &pin = config.channels[i];
    if (pin.gpio < 0 || pin.gpio == gpio) continue;
    if (pin.type == type) return false;
#ifdef ARDUINO_ARCH_ESP32
    const auto function = getFunctionByType(pin.type);
    if (function.hardwareUart && function.uartOwner != CHANNEL_SDM_RX) return false;
#endif
  }
  return true;
}

const ChannelConfig *pins(int8_t &tx) {
  const ChannelConfig *rx = nullptr;
  tx = -1;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &pin = config.channels[i];
    if (pin.gpio < 0) continue;
    if (pin.type == CHANNEL_SDM_RX) {
      if (rx) return nullptr;
      rx = &pin;
    }
    if (pin.type == CHANNEL_SDM_TX) {
      if (tx >= 0) return nullptr;
      tx = pin.gpio;
    }
  }
  if (!rx || tx < 0 || rx->gpio == tx ||
      !validAssignment(CHANNEL_SDM_RX, rx->gpio) || !validAssignment(CHANNEL_SDM_TX, tx))
    return nullptr;
  return rx;
}

namespace {
using Supla::Sensor::ElectricityMeter;
using Supla::Sensor::GeneralPurposeMeasurement;
using Supla::Sensor::GeneralPurposeMeter;

struct Meter {
  Diagnostics status;
  ElectricityMeter *channel = nullptr;
  GeneralPurposeMeasurement *power = nullptr;
  GeneralPurposeMeter *imported = nullptr;
  GeneralPurposeMeter *exported = nullptr;
  uint32_t nextRead = 0;
};

Meter *meters = nullptr;
Stream *uart = nullptr;
uint8_t count = 0;
uint32_t intervalMs = 0;
uint16_t quietMs = 0;
uint16_t timeoutMs = 0;

enum SampleIndex {
  Voltage = 0, Current = 3, Active = 6, Apparent = 9,
  Reactive = 12, Factor = 15, Frequency = 18, Energy = 19
};

struct Block {
  uint16_t address;
  uint8_t index;
  uint8_t floats;
};

constexpr Block singlePhase[] = {
    {0, Voltage, 1}, {6, Current, 1}, {12, Active, 1},
    {18, Apparent, 1}, {24, Reactive, 1}, {30, Factor, 1},
    {70, Frequency, 5}, {}};
constexpr Block sdm630[] = {
    {0, Voltage, 9}, {18, Apparent, 9}, {70, Frequency, 1},
    {346, Energy, 6}, {364, Energy + 6, 6}, {}};
constexpr Block sdm72[] = {
    {0, Voltage, 9}, {18, Apparent, 9}, {70, Frequency, 3}, {}};
constexpr Block sdm72v1[] = {{52, Active, 1}, {72, Energy, 2}, {}};
constexpr Block sdm220Standard[] = {{72, Energy, 4}, {}};
constexpr Block ddm18[] = {
    {0x0000, Voltage, 1}, {0x0008, Current, 1}, {0x0012, Active, 1},
    {0x001A, Reactive, 1}, {0x002A, Factor, 1}, {0x0036, Frequency, 1},
    {0x0100, Energy, 1}, {0x0400, Energy + 2, 1}, {}};

const Block *registersFor(uint8_t model) {
  switch (model) {
    case SDM630V2:
    case SDM630MCT_V2: return sdm630;
    case SDM72V2: return sdm72;
    case SDM72V1:
    case SDM72V1Meter: return sdm72v1;
    case SDM220Standard: return sdm220Standard;
    case DDM18SD: return ddm18;
    default: return singlePhase;
  }
}

#ifdef ARDUINO_ARCH_ESP8266
// The shared software UART has a 16-byte receive buffer.
constexpr uint8_t maxFloats = 2;
#else
constexpr uint8_t maxFloats = 9;
#endif

float sample[Energy + 12];
uint8_t response[5 + 4 * maxFloats];
uint8_t received = 0;
uint8_t current = 0;
uint8_t blockIndex = 0;
uint8_t offset = 0;
uint32_t sentAt = 0;
uint32_t lastByte = 0;
bool pending = false;

uint16_t crc16(const uint8_t *bytes, uint8_t length) {
  uint16_t crc = 0xffff;
  for (uint8_t i = 0; i < length; ++i) {
    crc ^= bytes[i];
    for (uint8_t bit = 0; bit < 8; ++bit)
      crc = (crc & 1) ? (crc >> 1) ^ 0xa001 : crc >> 1;
  }
  return crc;
}

GeneralPurposeMeter *createTotal(uint8_t number, const char *caption) {
  auto *total = new GeneralPurposeMeter;
  total->getChannel()->setChannelNumber(number);
  total->getChannel()->setInitialCaption(caption);
  total->setDefaultUnitAfterValue("kWh");
  total->setDefaultValuePrecision(3);
  total->setCounterResetSupportFlag(false);
  total->setCounter(NAN);
  total->getChannel()->setStateOffline();
  return total;
}

void publishValue(Supla::Sensor::GeneralPurposeChannelBase *sensor, double value) {
  sensor->setValue(value);
  sensor->getChannel()->setNewValue(value);
  sensor->getChannel()->setStateOnline();
}

void setEnergy(ElectricityMeter &em, const MeterConfig &profile) {
  // SUPLA sums the phase fields. Store a meter-wide total only once.
  const uint8_t energyPhases = profile.separateTotals() ? 1 : profile.phases();
  const bool hasExport = profile.model != DDM18SD;
  for (uint8_t p = 0; p < energyPhases; ++p) {
    const float *energy = sample + Energy + p;
    em.setFwdActEnergy(p, llround(energy[0] * 100000.0));
    if (hasExport) em.setRvrActEnergy(p, llround(energy[energyPhases] * 100000.0));
    if (profile.separateTotals()) continue;
    em.setFwdReactEnergy(p, llround(energy[2 * energyPhases] * 100000.0));
    if (hasExport) em.setRvrReactEnergy(p, llround(energy[3 * energyPhases] * 100000.0));
  }
}

void publish(Meter &meter) {
  const auto &profile = meter.status.meter;
  if (profile.separateTotals()) {
    publishValue(meter.imported, sample[Energy]);
    publishValue(meter.exported, sample[Energy + 1]);
  }
  if (meter.power) {
    publishValue(meter.power, sample[Active]);
    return;
  }

  auto &em = *meter.channel;
  const uint8_t phases = profile.phases();
  const bool ddm = profile.model == DDM18SD;
  if (phases == 0) {
    em.setPowerActive(0, llround(sample[Active] * 100000.0));
  } else if (profile.hasPhaseReadings()) {
    em.setFreq(lround(sample[Frequency] * 100.0));
    for (uint8_t p = 0; p < phases; ++p) {
      em.setVoltage(p, lround(sample[Voltage + p] * 100.0));
      em.setCurrent(p, lround(sample[Current + p] * 1000.0));
      em.setPowerActive(p, llround(sample[Active + p] * 100000.0));
      if (!ddm) em.setPowerApparent(p, llround(sample[Apparent + p] * 100000.0));
      em.setPowerReactive(p, llround(sample[Reactive + p] * 100000.0));
      em.setPowerFactor(p, lround(sample[Factor + p] * 1000.0));
    }
  }
  setEnergy(em, profile);
  if (!em.getChannel()->isStateOnline()) em.sendDataWithDelay();
  em.getChannel()->setStateOnline();
  em.updateChannelValues();
}

bool validReading(uint8_t index, float value) {
  if (!isfinite(value)) return false;
  if (index < Active) return value >= 0 && value <= 655.35;
  if (index < Factor) return fabs(value) <= 1000000;
  if (index < Frequency) return fabs(value) <= 1.001;
  if (index == Frequency) return value >= 0 && value <= 100;
  return value >= 0 && value < 1e12;
}

bool decode(uint8_t first, uint8_t floats, Diagnostics &status) {
  if (received < 5 || response[0] != status.meter.address) return false;
  if (crc16(response, received) != 0) {
    ++status.crcErrors;
    return false;
  }
  if (response[1] == 0x84 && received == 5) {
    status.exception = response[2];
    return false;
  }
  if (response[1] != 4 || response[2] != 4 * floats ||
      received != 5 + 4 * floats) return false;
  for (uint8_t i = 0; i < floats; ++i) {
    const uint8_t *data = response + 3 + 4 * i;
    const uint32_t bits = (uint32_t(data[0]) << 24) | (uint32_t(data[1]) << 16) |
                          (uint32_t(data[2]) << 8) | data[3];
    float value;
    memcpy(&value, &bits, sizeof(value));
    if (!validReading(first + i, value)) return false;
    sample[first + i] = value;
  }
  return true;
}

void finish(uint32_t now, uint16_t failedRegister) {
  auto &meter = meters[current];
  auto &status = meter.status;
  status.requested = false;
  if (failedRegister) {
    ++status.errors;
    status.failedRegister = failedRegister;
    if (meter.power) {
      meter.power->getChannel()->setStateOffline();
    } else if (meter.channel->getChannel()->isStateOnline()) {
      meter.channel->getChannel()->setStateOffline();
      // Report an invalid sample to OnInvalid rules without clearing energy totals.
      meter.channel->resetReadParameters();
      meter.channel->updateChannelValues();
    }
    if (meter.imported) {
      meter.imported->getChannel()->setStateOffline();
      meter.exported->getChannel()->setStateOffline();
    }
    meter.nextRead = now + (intervalMs < 5000 ? 5000 : intervalMs);
  } else {
    publish(meter);
    status.lastSample = now;
    ++status.samples;
    status.failedRegister = 0;
    meter.nextRead = now + intervalMs;
  }
  pending = false;
  blockIndex = 0;
  offset = 0;
  current = (current + 1) % count;
}
}  // namespace

const Diagnostics *diagnostics(uint8_t index) {
  return index < count ? &meters[index].status : nullptr;
}

const Diagnostics *findByChannel(int number) {
  for (uint8_t i = 0; i < count; ++i) {
    const auto &status = meters[i].status;
    if (number >= status.channel && number < status.channel + status.meter.width())
      return &status;
  }
  return nullptr;
}

void begin() {
  int8_t tx;
  const auto *rx = pins(tx);
  if (!settings.count() || !rx ||
      !isSuplaChannelRangeAvailable(rx->suplaChannelNumber, channelSpan(), rx)) return;

  const uint16_t baud = baudRates[settings.baud];
#ifdef ARDUINO_ARCH_ESP8266
  const EspSoftwareSerial::Config formats[] = {SWSERIAL_8N1, SWSERIAL_8N2, SWSERIAL_8E1, SWSERIAL_8O1};
  uart = DeviceUtils::createSoftwareSerial(rx->gpio, tx, baud, formats[settings.format]);
#else
  const uint32_t formats[] = {SERIAL_8N1, SERIAL_8N2, SERIAL_8E1, SERIAL_8O1};
  uart = DeviceUtils::requestHardwareSerial(CHANNEL_SDM_RX, rx->gpio, tx, baud, formats[settings.format]);
#endif
  if (!uart) return;
  meters = new (std::nothrow) Meter[settings.count()];
  if (!meters) {
    uart = nullptr;
    return;
  }
  quietMs = 2 + 38500 / baud;
  timeoutMs = 300 + (8 + sizeof(response)) * 11000UL / baud;
  intervalMs = settings.interval * 1000UL;
  count = settings.count();
  uint8_t number = rx->suplaChannelNumber;
  for (uint8_t i = 0; i < count; ++i) {
    auto &meter = meters[i];
    const auto &profile = settings.meters[i];
    meter.status.meter = profile;
    meter.status.channel = number;
    if (profile.powerChannel()) {
      meter.power = new GeneralPurposeMeasurement;
      meter.power->setDefaultUnitAfterValue("W");
      meter.power->setDefaultValuePrecision(1);
      meter.power->setValue(NAN);
      meter.power->getChannel()->setChannelNumber(number++);
      meter.power->getChannel()->setInitialCaption(S_ACTIVE_POWER);
      meter.power->getChannel()->setStateOffline();
    } else {
      if (profile.phases() == 1)
        meter.channel = new Supla::Sensor::OnePhaseElectricityMeter;
      else
        meter.channel = new ElectricityMeter;
      meter.channel->setRefreshRate(1);
      auto *channel = meter.channel->getChannel();
      channel->setChannelNumber(number++);
      channel->unsetFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);
      channel->setStateOffline();
    }
    if (profile.separateTotals()) {
      meter.imported = createTotal(number++, S_IMPORTED_ENERGY);
      meter.exported = createTotal(number++, S_EXPORTED_ENERGY);
    }
  }
  requestRead();
}

void requestRead() {
  const uint32_t now = millis();
  for (uint8_t i = 0; i < count; ++i) {
    meters[i].nextRead = now;
    meters[i].status.requested = true;
  }
}

void poll() {
  if (!uart) return;
  const uint32_t now = millis();
  if (!pending && static_cast<int32_t>(now - meters[current].nextRead) < 0) {
    current = (current + 1) % count;
    return;
  }

  auto &status = meters[current].status;
  const Block *blocks = registersFor(status.meter.model);
  const auto &block = blocks[blockIndex];
  const uint16_t address = block.address + 2 * offset;
  const uint8_t remaining = block.floats - offset;
  const uint8_t floats = remaining > maxFloats ? maxFloats : remaining;

  if (!pending) {
    if (now - lastByte < quietMs) return;
    if (uart->available()) {
      for (uint8_t i = 0; i < sizeof(response) && uart->available(); ++i) uart->read();
      lastByte = now;
      if (now - meters[current].nextRead >= timeoutMs) {
        ++status.timeouts;
        status.exception = 0;
        finish(now, 30001 + address);
      }
      return;
    }
    uint8_t query[] = {status.meter.address, 4, uint8_t(address >> 8), uint8_t(address),
                       0, uint8_t(floats * 2), 0, 0};
    const uint16_t crc = crc16(query, 6);
    query[6] = crc;
    query[7] = crc >> 8;
    sentAt = now;
    received = 0;
    if (uart->write(query, sizeof(query)) != sizeof(query)) {
      status.exception = 0;
      lastByte = now;
      finish(now, 30001 + address);
      return;
    }
    pending = true;
    return;
  }

  for (uint8_t i = 0; i < sizeof(response) && uart->available(); ++i) {
    const int byte = uart->read();
    if (byte < 0) break;
    lastByte = now;
    if (received < sizeof(response)) response[received++] = byte;
  }
  const uint8_t expected = received >= 2 && response[1] == 0x84 ? 5 : 5 + floats * 4;
  if (received < expected) {
    if (now - sentAt < timeoutMs) return;
    ++status.timeouts;
    status.exception = 0;
    lastByte = now;
    finish(now, 30001 + address);
    return;
  }
  status.exception = 0;
  if (uart->available() || !decode(block.index + offset, floats, status)) {
    finish(now, 30001 + address);
    return;
  }
  pending = false;
  offset += floats;
  if (offset == block.floats) {
    offset = 0;
    ++blockIndex;
  }
  if (!blocks[blockIndex].floats) finish(now, 0);
}

}  // namespace Sdm
#endif
