// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_TM1621
#include "tm1621.h"
#include "../device/device_config.h"
#include <supla/element.h>
#include <supla/channel.h>
#include <supla/sensor/electricity_meter.h>
#include <supla/sensor/thermometer.h>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif
#include <math.h>

namespace Tm1621 {
namespace {
constexpr uint32_t pageIntervalMs = 10000;

enum class PageKind : uint8_t {
  None, Temperature, TempHumidity, General, NonNegativeValue,
  EnergyPower, VoltageCurrent, ReactiveApparent, PowerFactor
};

struct Page {
  int channelNumber;
  PageKind kind;
  uint8_t phase;
};

constexpr Page noPage = {-1, PageKind::None, 0};

PageKind measurementKind(uint32_t channelType) {
  switch (channelType) {
    case SUPLA_CHANNELTYPE_THERMOMETER: return PageKind::Temperature;
    case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR: return PageKind::TempHumidity;
    case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT: return PageKind::General;
    case SUPLA_CHANNELTYPE_PRESSURESENSOR:
    case SUPLA_CHANNELTYPE_DISTANCESENSOR: return PageKind::NonNegativeValue;
    case SUPLA_CHANNELTYPE_ELECTRICITY_METER: return PageKind::EnergyPower;
    default: return PageKind::None;
  }
}

bool isLcdRole(ChannelType type) {
  return type >= CHANNEL_TM1621_CS && type <= CHANNEL_TM1621_DAT;
}

class Display : public Supla::Element {
 public:
  Display(int cs, int wr, int rd, int data, int localChannel, bool meter)
      : cs(cs), wr(wr), rd(rd), data(data),
        localPage{localChannel, meter ? PageKind::EnergyPower : PageKind::Temperature, 0} {}

  void onInit() override {
    for (int pin : {cs, wr, rd, data}) {
      pinMode(pin, OUTPUT);
      digitalWrite(pin, HIGH);
    }
    // System enable, internal RC oscillator, four commons / 1:3 bias, LCD on.
    for (uint8_t command : {0x01, 0x18, 0x29, 0x03}) {
      digitalWrite(cs, LOW);
      writeBits(0x800 | (command << 1), 12);
      digitalWrite(cs, HIGH);
      delayMicroseconds(5);
    }
    digitalWrite(cs, LOW);
    writeBits(0x140, 9);  // Clear all 32 four-bit RAM addresses.
    for (int i = 0; i < 16; ++i) writeBits(0, 8);
    digitalWrite(cs, HIGH);
    page = firstPage();
    lastPage = millis();
    refresh();
  }

  void iterateAlways() override {
    const uint32_t now = millis();
    if (now - lastPage >= pageIntervalMs) nextPage();
    else if (now - lastUpdate >= 1000) refresh();
  }

 private:
  Page findPage(Supla::Channel *channel, PageKind after = PageKind::None,
                uint8_t phase = 0) const {
    if (!channel || !channel->isStateOnline() || channel->isStateOnlineAndNotAvailable())
      return noPage;

    const int number = channel->getChannelNumber();
    if (number < 0) return noPage;
    const bool local = number == localPage.channelNumber;
    const auto kind = measurementKind(channel->getChannelType());
    if (kind == PageKind::None || (local && kind != localPage.kind)) return noPage;
    if (kind != PageKind::EnergyPower) {
      const Page candidate = {number, kind, 0};
      return after == PageKind::None && hasReading(*channel, candidate) ? candidate : noPage;
    }

    constexpr PageKind meterPages[] = {PageKind::EnergyPower, PageKind::VoltageCurrent,
                                      PageKind::ReactiveApparent, PageKind::PowerFactor};
    constexpr uint64_t unsupported[] = {SUPLA_CHANNEL_FLAG_PHASE1_UNSUPPORTED,
                                       SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED,
                                       SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED};
    for (; phase < (local ? 1 : MAX_PHASES); ++phase) {
      if (!(channel->getFlags() & unsupported[phase])) {
        for (const auto kind : meterPages) {
          if (local && kind > PageKind::VoltageCurrent) break;
          const Page candidate = {number, kind, phase};
          if (kind > after && hasReading(*channel, candidate)) return candidate;
        }
      }
      after = PageKind::None;
    }
    return noPage;
  }

  Page findMeasurementAfter(int after) const {
    Page next = noPage;
    for (auto *channel = Supla::Channel::Begin(); channel; channel = channel->next()) {
      const int number = channel->getChannelNumber();
      if (number <= after || number == localPage.channelNumber ||
          (next.channelNumber >= 0 && number >= next.channelNumber)) continue;
      const auto candidate = findPage(channel);
      if (candidate.channelNumber >= 0) next = candidate;
    }
    return next;
  }

  Page firstPage() const {
    const auto local = findPage(Supla::Channel::GetByChannelNumber(localPage.channelNumber));
    if (local.channelNumber >= 0) return local;
    const auto next = findMeasurementAfter(-1);
    return next.channelNumber >= 0 ? next : localPage;
  }

  void nextPage() {
    Page next = noPage;
    if (page.kind >= PageKind::EnergyPower)
      next = findPage(Supla::Channel::GetByChannelNumber(page.channelNumber), page.kind, page.phase);
    if (next.channelNumber < 0) {
      const int after = page.channelNumber == localPage.channelNumber ? -1 : page.channelNumber;
      next = findMeasurementAfter(after);
    }
    page = next.channelNumber >= 0 ? next : firstPage();
    lastPage = millis();
    refresh();
  }

  void writeBit(bool value) {
    digitalWrite(wr, LOW);
    digitalWrite(data, value);
    delayMicroseconds(5);
    digitalWrite(wr, HIGH);
    delayMicroseconds(5);
  }

  void writeBits(uint16_t value, uint8_t count) {
    for (uint16_t mask = 1U << (count - 1); mask; mask >>= 1) writeBit(value & mask);
  }

  static void number(uint8_t *frame, unsigned row, double value) {
    // Physical segment wiring on each of the two Sonoff LCD rows.
    static constexpr uint8_t glyph[2][11] = {
        {0x5F,0x50,0x3D,0x79,0x72,0x6B,0x6F,0x51,0x7F,0x7B,0x20},
        {0xF5,0x05,0xB6,0x97,0x47,0xD3,0xF3,0x85,0xF7,0xD7,0x02}};
    const bool valid = isfinite(value) && value > -999.5 && value < 9999.5;
    const bool decimal = valid && value > -99.95 && value < 999.95;
    int scaled = valid ? lround(value * (decimal ? 10 : 1)) : 0;
    bool negative = scaled < 0;
    int magnitude = abs(scaled);
    for (int digit = 3; digit >= 0; --digit) {
      uint8_t segments = 0;
      if (!valid) segments = glyph[row][10];
      else if (magnitude || digit == 3 || (decimal && digit == 2)) {
        segments = glyph[row][magnitude % 10];
        magnitude /= 10;
      } else if (negative) {
        segments = glyph[row][10];
        negative = false;
      }
      frame[row ? 7 - digit : digit] = segments;
    }
    if (decimal) frame[row ? 5 : 2] |= row ? 0x08 : 0x80;
  }

  static void readPage(Supla::Channel &source, Page reading, double &top, double &bottom) {
    const auto kind = measurementKind(source.getChannelType());
    if (kind == PageKind::EnergyPower && reading.kind >= PageKind::EnergyPower) {
      readMeter(source, reading, top, bottom);
      return;
    }
    if (reading.kind != kind) return;
    switch (kind) {
      case PageKind::Temperature:
      case PageKind::TempHumidity: {
        const double temp = source.getLastTemperature();
        if (temp != TEMPERATURE_NOT_AVAILABLE) top = temp;
        if (kind == PageKind::TempHumidity) {
          const double humidity = source.getValueDoubleSecond();
          if (humidity >= 0 && humidity <= 100) bottom = humidity;
        }
        break;
      }
      case PageKind::General:
      case PageKind::NonNegativeValue:
        top = source.getValueDouble();
        if (kind == PageKind::NonNegativeValue && top < 0) top = NAN;
        break;
      default:
        break;
    }
  }

  static void readMeter(Supla::Channel &source, Page reading, double &top, double &bottom) {
    auto *ext = source.getExtValue();
    if (!ext || ext->type != EV_TYPE_ELECTRICITY_METER_MEASUREMENT_V3) return;

    const auto &em = *reinterpret_cast<const TElectricityMeter_ExtendedValue_V3 *>(ext->value);
    using Supla::Sensor::ElectricityMeter;
    // The energy counter is valid even when the instantaneous sample is missing.
    auto flags = em.measured_values;
    if (!em.m_count) flags &= EM_VAR_FORWARD_ACTIVE_ENERGY;
    const auto phase = reading.phase;

    switch (reading.kind) {
      case PageKind::EnergyPower:
        if (flags & EM_VAR_FORWARD_ACTIVE_ENERGY)
          top = ElectricityMeter::getFwdActEnergy(em, phase) / 100000.0;
        if (flags & (EM_VAR_POWER_ACTIVE | EM_VAR_POWER_ACTIVE_KW))
          bottom = ElectricityMeter::getPowerActive(em, phase) / 100000.0;
        break;
      case PageKind::VoltageCurrent:
        if (flags & EM_VAR_VOLTAGE)
          top = ElectricityMeter::getVoltage(em, phase) / 100.0;
        if (flags & EM_VAR_CURRENT)
          bottom = ElectricityMeter::getCurrent(em, phase) / 1000.0;
        break;
      case PageKind::ReactiveApparent:
        if (flags & (EM_VAR_POWER_REACTIVE | EM_VAR_POWER_REACTIVE_KVAR))
          top = ElectricityMeter::getPowerReactive(em, phase) / 100000.0;
        if (flags & (EM_VAR_POWER_APPARENT | EM_VAR_POWER_APPARENT_KVA))
          bottom = ElectricityMeter::getPowerApparent(em, phase) / 100000.0;
        break;
      case PageKind::PowerFactor:
        if (flags & EM_VAR_POWER_FACTOR)
          top = ElectricityMeter::getPowerFactor(em, phase) / 10.0;  // Percent.
        break;
      default:
        break;
    }
  }

  static bool hasReading(Supla::Channel &channel, Page candidate) {
    double top = NAN, bottom = NAN;
    readPage(channel, candidate, top, bottom);
    return isfinite(top) || isfinite(bottom);
  }

  void refresh() {
    lastUpdate = millis();
    double top = NAN, bottom = NAN;
    auto *source = page.channelNumber >= 0
        ? Supla::Channel::GetByChannelNumber(page.channelNumber) : nullptr;
    if (source && source->isStateOnline() && !source->isStateOnlineAndNotAvailable())
      readPage(*source, page, top, bottom);
    uint8_t frame[8] = {};
    number(frame, 0, top);
    switch (page.kind) {
      case PageKind::EnergyPower:
        number(frame, 1, bottom);
        frame[4] |= 0x08;  // kWh + W
        break;
      case PageKind::VoltageCurrent:
        number(frame, 1, bottom);
        frame[7] |= 0x08;  // V + A
        break;
      case PageKind::ReactiveApparent:
        number(frame, 1, bottom);
        break;
      case PageKind::TempHumidity:
        number(frame, 1, bottom);
        frame[6] |= 0x08;  // %RH
        frame[3] |= 0x80;  // °C
        break;
      case PageKind::Temperature:
      case PageKind::None:
        frame[3] |= 0x80;  // °C
        break;
      default:
        break;
    }
    digitalWrite(cs, LOW);
    writeBits(0x150, 9);  // Write from address 16; RAM payload is LSB first.
    for (uint8_t byte : frame) {
      for (uint8_t bit = 0; bit < 8; ++bit) writeBit((byte >> bit) & 1);
    }
    digitalWrite(cs, HIGH);
  }

  const uint8_t cs, wr, rd, data;
  const Page localPage;
  Page page = noPage;
  uint32_t lastPage = 0;
  uint32_t lastUpdate = 0;
};
}

bool validAssignment(ChannelType type, int pin) {
  if (!isLcdRole(type)) return true;
#ifdef ARDUINO_ARCH_ESP32
  if (pin < 0 || pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_OUTPUT_GPIO(pin)) return false;
#ifdef CONFIG_IDF_TARGET_ESP32
  if (pin >= 6 && pin <= 11) return false;
#endif
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &c = config.channels[i];
    if (c.type == type && c.gpio >= 0 && c.gpio != pin) return false;
  }
  return true;
#else
  return false;
#endif
}

void begin() {
  int pins[4] = {-1, -1, -1, -1};
  int sourceNumber = -1;
  bool meter = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &c = config.channels[i];
    if (isLcdRole(c.type)) {
      if (!validAssignment(c.type, c.gpio)) return;
      for (int pin : pins) if (pin == c.gpio) return;
      pins[c.type - CHANNEL_TM1621_CS] = c.gpio;
    } else if (c.type == CHANNEL_CSE7766_RX) {
      sourceNumber = c.suplaChannelNumber;
      meter = true;
    }
#ifdef SUPLA_WTS01
    else if (!meter && c.type == CHANNEL_WTS01_RX) sourceNumber = c.suplaChannelNumber;
#endif
  }
  for (int pin : pins) if (pin < 0) return;
  new Display(pins[0], pins[1], pins[2], pins[3], sourceNumber, meter);
}
}
#endif
