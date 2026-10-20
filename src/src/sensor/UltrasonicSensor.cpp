// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "UltrasonicSensor.h"

#ifdef SUPLA_ULTRASONIC
#include "../device/device_config.h"
#include "../device/gpio_board_profiles.h"
#include "../network/lan_config.h"

void IRAM_ATTR Supla::Sensor::UltrasonicSensor::onEcho(void *arg) {
  auto *sensor = static_cast<UltrasonicSensor *>(arg);
#ifdef ARDUINO_ARCH_ESP32
  portENTER_CRITICAL_ISR(&sensor->mux);
  const bool high = gpio_get_level(static_cast<gpio_num_t>(sensor->echoPin));
#else
  const bool high = digitalRead(sensor->echoPin);
#endif
  const uint32_t now = micros();
  if (sensor->capture == Capture::Rise && high) {
    sensor->echoStart = now;
    sensor->capture = Capture::Fall;
  } else if (sensor->capture == Capture::Fall && !high) {
    sensor->echoWidth = now - sensor->echoStart;
    sensor->echoEnd = now;
    sensor->capture = Capture::Done;
  }
#ifdef ARDUINO_ARCH_ESP32
  portEXIT_CRITICAL_ISR(&sensor->mux);
#endif
}

namespace Ultrasonic {
namespace {
Supla::Sensor::UltrasonicSensor *sensor = nullptr;
}

const ChannelConfig *getGpioConfig(int8_t &echoPin) {
  const ChannelConfig *trigger = nullptr;
  uint8_t triggers = 0;
  uint8_t echoes = 0;
  echoPin = -1;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channelBase(channel.type) == CHANNEL_ULTRASONIC_TRIG) {
      trigger = &channel;
      ++triggers;
    } else if (channelBase(channel.type) == CHANNEL_ULTRASONIC_ECHO) {
      echoPin = channel.gpio;
      ++echoes;
    }
  }
  if (echoes != 1) echoPin = -1;
  if (triggers != 1 || echoes != 1) return nullptr;
  if (trigger->suplaChannelNumber < BASE_KPOP || trigger->suplaChannelNumber >= BASE_RGBW)
    return nullptr;
  return trigger;
}

bool validPin(int pin, bool output) {
  if (pin < 0 || Supla::Html::lanPinFunction(pin)) return false;
  bool listed = false;
  for (size_t i = 0; i < gpioListSize; ++i) {
    if (getGpioInfo(i).gpio == pin) listed = true;
  }
  if (!listed) return false;
#ifdef ARDUINO_ARCH_ESP8266
  return pin <= (output ? 16 : 15) && (pin < 6 || pin > 11);
#else
  return output ? GPIO_IS_VALID_OUTPUT_GPIO(pin) : GPIO_IS_VALID_GPIO(pin);
#endif
}

bool pinsAvailable(int8_t trigPin, int8_t echoPin) {
  if (trigPin == echoPin || !validPin(trigPin, true) || !validPin(echoPin, false)) return false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if ((channelBase(channel.type) == CHANNEL_ULTRASONIC_TRIG && channel.gpio == trigPin) ||
        (channelBase(channel.type) == CHANNEL_ULTRASONIC_ECHO && channel.gpio == echoPin)) continue;
    if (channel.type != CHANNEL_NONE &&
        (channel.gpio == trigPin || channel.gpio == echoPin)) return false;
  }
  return true;
}

void begin() {
  load();
  const auto &settings = getSettings();
  if (!isConfigured() || sensor) return;
  int8_t echoPin;
  const auto *trigger = getGpioConfig(echoPin);
  if (!trigger || !pinsAvailable(trigger->gpio, echoPin)) return;
  if (!isSuplaChannelRangeAvailable(trigger->suplaChannelNumber, 1, trigger)) return;
  sensor = new Supla::Sensor::UltrasonicSensor(settings, *trigger, echoPin);
}

}
#endif
