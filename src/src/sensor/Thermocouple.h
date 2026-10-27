// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_THERMOCOUPLE
#include <Arduino.h>
#include <supla/sensor/thermometer.h>
#include "../device/device_types.h"
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif

namespace Supla {
namespace Sensor {
class Thermocouple : public Thermometer {
 public:
  Thermocouple(::ChannelType model, int8_t cs, int8_t clock, int8_t miso, int8_t mosi)
      : model(model), cs(cs), clock(clock), miso(miso), mosi(mosi) {
    setRefreshIntervalMs(1000);
  }

  static bool validGpio(::ChannelType type, int pin) {
    type = channelBase(type);
    if (type != CHANNEL_SPI_SCK && type != CHANNEL_SPI_MOSI &&
        type != CHANNEL_SPI_MISO && type != CHANNEL_MAX6675_CS &&
        type != CHANNEL_MAX31855_CS && type != CHANNEL_MAX31856_CS)
      return true;
#ifdef ARDUINO_ARCH_ESP32
#ifdef CONFIG_IDF_TARGET_ESP32
    if (pin >= 6 && pin <= 11) return false;
#endif
    return pin >= 0 && pin < GPIO_NUM_MAX &&
           (type == CHANNEL_SPI_MISO ? GPIO_IS_VALID_GPIO(pin) : GPIO_IS_VALID_OUTPUT_GPIO(pin));
#else
    return pin >= 0 && pin <= 16 && (pin < 6 || pin > 11);
#endif
  }

  void onInit() override {
    digitalWrite(cs, HIGH);
    pinMode(cs, OUTPUT);
    digitalWrite(clock, LOW);
    pinMode(clock, OUTPUT);
    pinMode(miso, INPUT);
    if (model == CHANNEL_MAX31856_CS) {
      pinMode(mosi, OUTPUT);
      writeRegister(0x81, 0x03);
      writeRegister(0x80, 0x91);
    }
    lastRead = millis();
    channel.setNewValue(TEMPERATURE_NOT_AVAILABLE);
  }

  double getValue() override {
    if (millis() - lastRead < 1000)
      return value;
    lastRead = millis();
    digitalWrite(clock, LOW);
    digitalWrite(cs, LOW);
    delayMicroseconds(1);
    if (model == CHANNEL_MAX31856_CS) {
      transfer(0x0c);
      uint32_t raw = static_cast<uint32_t>(transfer(0)) << 16;
      raw |= static_cast<uint32_t>(transfer(0)) << 8;
      raw |= transfer(0);
      const uint8_t fault = transfer(0);
      int32_t signedRaw = static_cast<int32_t>(raw);
      if (raw & 0x800000) signedRaw -= 0x1000000;
      value = fault || raw == 0xffffff ? TEMPERATURE_NOT_AVAILABLE : signedRaw / 4096.0;
    } else if (model == CHANNEL_MAX31855_CS) {
      uint32_t raw = 0;
      for (uint8_t i = 0; i < 4; ++i)
        raw = (raw << 8) | transfer(0);
      int32_t temperature = raw >> 18;
      if (temperature & 0x2000) temperature -= 0x4000;
      value = (raw & 0x1000f) ? TEMPERATURE_NOT_AVAILABLE : temperature * 0.25;
    } else {
      uint16_t raw = static_cast<uint16_t>(transfer(0)) << 8;
      raw |= transfer(0);
      value = (raw & 0x8006) ? TEMPERATURE_NOT_AVAILABLE : (raw >> 3) * 0.25;
    }
    digitalWrite(cs, HIGH);
    return value;
  }

 private:
  uint8_t transfer(uint8_t data) {
    uint8_t result = 0;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      if (model == CHANNEL_MAX31856_CS) {
        digitalWrite(clock, HIGH);
        digitalWrite(mosi, (data & 0x80) ? HIGH : LOW);
        delayMicroseconds(1);
        digitalWrite(clock, LOW);
        delayMicroseconds(1);
        result = (result << 1) | digitalRead(miso);
      } else {
        digitalWrite(clock, HIGH);
        delayMicroseconds(1);
        result = (result << 1) | digitalRead(miso);
        digitalWrite(clock, LOW);
        delayMicroseconds(1);
      }
      data <<= 1;
    }
    return result;
  }

  void writeRegister(uint8_t address, uint8_t data) {
    digitalWrite(cs, LOW);
    delayMicroseconds(1);
    transfer(address);
    transfer(data);
    digitalWrite(cs, HIGH);
    delayMicroseconds(1);
  }

  ::ChannelType model;
  int8_t cs, clock, miso, mosi;
  uint32_t lastRead = 0;
  double value = TEMPERATURE_NOT_AVAILABLE;
};
}  // namespace Sensor
}  // namespace Supla
#endif
