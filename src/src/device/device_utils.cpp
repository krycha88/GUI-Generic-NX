// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "device_utils.h"
#include <supla/channel.h>
#include "device_config.h"
#include <supla/log_wrapper.h>

#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

namespace DeviceUtils {

// --- WiFi Stability ---
void setupWiFiStability() {
#ifdef ARDUINO_ARCH_ESP8266
#ifndef SUPLA_DISABLE_LOGS
  static WiFiEventHandler disconnectedHandler = WiFi.onStationModeDisconnected(
      [](const WiFiEventStationModeDisconnected &info) {
        SUPLA_LOG_WARNING("WiFi disconnected, reason: %u",
                          static_cast<unsigned>(info.reason));
      });
#endif
  if (!WiFi.setSleepMode(WIFI_NONE_SLEEP)) {
    SUPLA_LOG_WARNING("WiFi: failed to disable power saving");
  }
  if (!WiFi.setPhyMode(WIFI_PHY_MODE_11G)) {
    SUPLA_LOG_WARNING("WiFi: failed to set PHY mode");
  }
  WiFi.setOutputPower(20.5);
  WiFi.setAutoConnect(true);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
#endif

#ifdef ARDUINO_ARCH_ESP32
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
    SUPLA_LOG_WARNING("WiFi disconnected, reason: %u",
                      static_cast<unsigned>(info.wifi_sta_disconnected.reason));
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
#ifndef SUPLA_ZIGBEE
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t) {
    if (!WiFi.setSleep(false)) {
      SUPLA_LOG_WARNING("WiFi: failed to disable power saving");
    }
    if (!WiFi.setTxPower(WIFI_POWER_19_5dBm)) {
      SUPLA_LOG_WARNING("WiFi: failed to set TX power");
    }
  }, ARDUINO_EVENT_WIFI_STA_START);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
#endif
#endif
}

// --- Supla / Sensors ---
uint8_t getCountSensorChannels() {
  uint8_t maxFrame = 0;

  for (auto element = Supla::Element::begin(); element != nullptr; element = element->next()) {
    if (element->getChannel()) {
      auto channel = element->getChannel();

      switch (channel->getChannelType()) {
        case SUPLA_CHANNELTYPE_THERMOMETER:
          maxFrame += 1;
          break;
        case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR:
          maxFrame += 2;
          break;
        case SUPLA_CHANNELTYPE_HUMIDITYSENSOR:
          maxFrame += 1;
          break;
        case SUPLA_CHANNELTYPE_DISTANCESENSOR:
          maxFrame += 1;
          break;
        case SUPLA_CHANNELTYPE_ELECTRICITY_METER:
          maxFrame += 3;
          break;
        case SUPLA_CHANNELTYPE_PRESSURESENSOR:
          maxFrame += 1;
          break;
        case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT:
          maxFrame += 1;
          break;
        default:
          break;
      }
    }

    if (element->getSecondaryChannel()) {
      auto channel = element->getSecondaryChannel();
      if (channel->getChannelType() == SUPLA_CHANNELTYPE_PRESSURESENSOR) {
        maxFrame += 1;
      }
    }
  }

  return maxFrame;
}

uint8_t getCountActiveThermostat() {
  uint8_t activeThermostatOled = 0;
  for (auto element = Supla::Element::begin(); element != nullptr; element = element->next()) {
    if (element->getChannel() && element->getChannel()->getChannelType() == SUPLA_CHANNELTYPE_HVAC) {
      activeThermostatOled++;
    }
  }
  return activeThermostatOled;
}

uint8_t getCountChannels() {
  uint8_t count = 0;
  for (auto element = Supla::Element::begin(); element != nullptr; element = element->next()) {
    if (element->getChannel())
      count++;
  }
  return count;
}

#ifdef SUPLA_SOFTWARE_METER_UART
Stream *createSoftwareSerial(int8_t rxPin, int8_t txPin, unsigned long baud,
                             EspSoftwareSerial::Config cfg) {
  if (rxPin < 0 || txPin < 0 || rxPin == txPin) {
    SUPLA_LOG_ERROR("Software UART: require distinct RX/TX pins");
    return nullptr;
  }
#ifndef SUPLA_DISABLE_LOGS
  if ((rxPin == 1 || txPin == 1) && supla_log_get_level() >= LOG_EMERG) {
    SUPLA_LOG_ERROR("Software UART: pin reserved by active serial logging");
    return nullptr;
  }
#endif
  auto *serial = new SoftwareSerial;
  serial->begin(baud, cfg, rxPin, txPin, false, 16, 96);
  if (!*serial) {
    SUPLA_LOG_ERROR("Software UART: unsupported RX/TX pins");
    delete serial;
    return nullptr;
  }
  return serial;
}
#endif

HardwareSerial *requestHardwareSerial(ChannelType owner, int8_t rxPin,
                                     int8_t txPin, unsigned long baud,
                                     uint32_t cfg) {
  static ChannelType claimedOwner = CHANNEL_NONE;
  static int8_t claimedRx = -1;
  static int8_t claimedTx = -1;
  static unsigned long claimedBaud = 0;
  static uint32_t claimedFormat = 0;
  static HardwareSerial *claimedSerial = nullptr;
  if (owner == CHANNEL_NONE || rxPin < 0 || rxPin == txPin) return nullptr;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channel.gpio < 0) continue;
    const auto function = getFunctionByType(channel.type);
    if (!function.hardwareUart) continue;
    if (function.uartOwner != owner ||
        (channel.gpio != rxPin && channel.gpio != txPin)) {
      SUPLA_LOG_ERROR("UART: conflicting configured hardware serial functions");
      return nullptr;
    }
  }
#if defined(ARDUINO_ARCH_ESP8266)
  if (!((rxPin == 3 && (txPin == -1 || txPin == 1)) ||
        (rxPin == 13 && (txPin == -1 || txPin == 15)))) {
    SUPLA_LOG_ERROR("UART0: unsupported RX/TX pair");
    return nullptr;
  }
#ifndef SUPLA_DISABLE_LOGS
  if (txPin >= 0 && supla_log_get_level() >= LOG_EMERG) {
    SUPLA_LOG_ERROR("UART0: reserved by active serial logging");
    return nullptr;
  }
#endif
#endif
  if (claimedSerial) {
    if (claimedOwner == owner && claimedRx == rxPin && claimedTx == txPin &&
        claimedBaud == baud && claimedFormat == cfg) return claimedSerial;
    SUPLA_LOG_ERROR("UART: hardware serial already owned by another consumer");
    return nullptr;
  }
  claimedSerial = &getHardwareSerial(rxPin, txPin, baud, cfg);
  claimedOwner = owner;
  claimedRx = rxPin;
  claimedTx = txPin;
  claimedBaud = baud;
  claimedFormat = cfg;
  return claimedSerial;
}

HardwareSerial &getHardwareSerial(int8_t rxPin, int8_t txPin, unsigned long baud, uint32_t cfg) {
#if defined(ARDUINO_ARCH_ESP32)

  // ESP32 → zawsze używamy UART1 (Serial1)
  Serial1.end();
  Serial1.begin(baud, cfg, rxPin, txPin);  // TX = -1 → RX‑only
  return Serial1;

#elif defined(ARDUINO_ARCH_ESP8266)
  (void)txPin;
  // ESP8266:
  // UART0 (Serial) → jedyny odbierający
  Serial.end();

  // Jeśli RX = 13 → używamy swap() (RX=GPIO13, TX=GPIO15)
  if (rxPin == 13) {
    Serial.swap();
  }
  else {
    // normalny RX0 (GPIO3), brak swap
    // jeśli user poda inny pin to i tak UART0 tylko tam działa
  }

  // tryb RX‑only, jeśli nie ma TX
#if defined(SERIAL_FULL) && defined(SERIAL_RX_ONLY)
  Serial.begin(baud, static_cast<SerialConfig>(cfg), (txPin < 0) ? SERIAL_RX_ONLY : SERIAL_FULL);
#else
  Serial.begin(baud, static_cast<SerialConfig>(cfg));
#endif

  return Serial;

#else
  // fallback dla innych MCU – po prostu Serial
  Serial.end();
  Serial.begin(baud, static_cast<SerialConfig>(cfg));
  return Serial;
#endif
}

}  // namespace DeviceUtils
