// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_TM1621
#include "tm1621.h"
#include "../device/device_config.h"
#include <supla/element.h>
#include <supla/channel.h>
#include <supla/sensor/thermometer.h>
#ifdef SUPLA_CSE7766
#include <supla/sensor/electricity_meter.h>
#endif
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif
#include <math.h>

namespace Tm1621 {
namespace {
bool isLcdRole(ChannelType type) {
  return type >= CHANNEL_TM1621_CS && type <= CHANNEL_TM1621_DAT;
}

class Display : public Supla::Element {
 public:
  Display(int cs, int wr, int rd, int data, Supla::Channel *source, bool meter)
      : cs(cs), wr(wr), rd(rd), data(data), source(source), meter(meter) {}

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
    refresh();
  }

  void iterateAlways() override {
    if (millis() - lastUpdate >= 1000) refresh();
  }

 private:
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

  void refresh() {
    lastUpdate = millis();
    double top = NAN, bottom = NAN;
    if (source && source->isStateOnline() && !source->isStateOnlineAndNotAvailable()) {
      if (!meter && source->getChannelType() == SUPLA_CHANNELTYPE_THERMOMETER) {
        const double temp = source->getLastTemperature();
        if (temp != TEMPERATURE_NOT_AVAILABLE) top = temp;
      }
#ifdef SUPLA_CSE7766
      if (meter && source->getChannelType() == SUPLA_CHANNELTYPE_ELECTRICITY_METER) {
        auto *ext = source->getExtValue();
        if (ext && ext->type == EV_TYPE_ELECTRICITY_METER_MEASUREMENT_V3) {
          const auto &em = *reinterpret_cast<const TElectricityMeter_ExtendedValue_V3 *>(ext->value);
          using Supla::Sensor::ElectricityMeter;
          if (em.measured_values & EM_VAR_FORWARD_ACTIVE_ENERGY)
            top = ElectricityMeter::getFwdActEnergy(em, 0) / 100000.0;
          if (em.m_count && (em.measured_values & (EM_VAR_POWER_ACTIVE | EM_VAR_POWER_ACTIVE_KW)))
            bottom = ElectricityMeter::getPowerActive(em, 0) / 100000.0;
        }
      }
#endif
    }
    uint8_t frame[8] = {};
    number(frame, 0, top);
    if (meter) {
      number(frame, 1, bottom);
      frame[4] |= 0x08;  // Paired kWh and W symbols on POW Elite.
    } else {
      frame[3] |= 0x80;  // Celsius on TH Elite.
    }
    digitalWrite(cs, LOW);
    writeBits(0x150, 9);  // Write from address 16; RAM payload is LSB first.
    for (uint8_t byte : frame) {
      for (uint8_t bit = 0; bit < 8; ++bit) writeBit((byte >> bit) & 1);
    }
    digitalWrite(cs, HIGH);
  }

  const uint8_t cs, wr, rd, data;
  Supla::Channel *source;
  bool meter;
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
  auto *source = sourceNumber < 0 ? nullptr : Supla::Channel::GetByChannelNumber(sourceNumber);
  new Display(pins[0], pins[1], pins[2], pins[3], source, meter);
}
}
#endif
