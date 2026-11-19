// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_WTS01
#include <Arduino.h>
#include <HardwareSerial.h>
#include <supla/sensor/thermometer.h>
#include "../device/device_config.h"
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif

namespace Supla {
namespace Sensor {

class Wts01 : public Thermometer {
 public:
  explicit Wts01(HardwareSerial &uart) : uart(uart) {
    setRefreshIntervalMs(1000);
  }

  static bool validGpio(::ChannelType role, int pin) {
#ifdef ARDUINO_ARCH_ESP32
#ifdef CONFIG_IDF_TARGET_ESP32
    if (pin >= 6 && pin <= 11) return false;
#endif
    return pin >= 0 && pin < GPIO_NUM_MAX &&
           (role == CHANNEL_WTS01_RX ? GPIO_IS_VALID_GPIO(pin) : GPIO_IS_VALID_OUTPUT_GPIO(pin));
#else
    return false;
#endif
  }

  static bool validAssignment(::ChannelType role, int pin) {
    if (role != CHANNEL_WTS01_RX && role != CHANNEL_WTS01_POWER) return true;
    if (!validGpio(role, pin)) return false;
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto &channel = config.channels[i];
      if (channel.type == role && channel.gpio >= 0 && channel.gpio != pin) return false;
    }
    return true;
  }

  double getValue() override { return temperature; }

  void iterateAlways() override {
    static constexpr uint8_t header[] = {0x55, 0x01, 0x01, 0x04};
    for (uint8_t i = 0; i < 32; ++i) {
      const int byte = uart.read();
      if (byte < 0) break;
      if (length < sizeof(header) && byte != header[length]) {
        length = 0;
        if (byte != header[0]) continue;
      }
      frame[length++] = byte;
      if (length != sizeof(frame)) continue;
      length = 0;
      if (frame[7] >= 100) continue;
      uint8_t checksum = 0;
      for (uint8_t j = 0; j < sizeof(frame) - 1; ++j) checksum += frame[j];
      if (checksum != frame[8]) continue;

      const double magnitude = (frame[6] & 0x7F) + frame[7] / 100.0;
      temperature = frame[6] & 0x80 ? -magnitude : magnitude;
      lastFrame = millis();
    }
    if (millis() - lastFrame >= 5000) temperature = TEMPERATURE_NOT_AVAILABLE;
    Thermometer::iterateAlways();
  }

 private:
  HardwareSerial &uart;
  uint8_t frame[9] = {};
  uint8_t length = 0;
  uint32_t lastFrame = 0;
  double temperature = TEMPERATURE_NOT_AVAILABLE;
};

}  // namespace Sensor
}  // namespace Supla
#endif
