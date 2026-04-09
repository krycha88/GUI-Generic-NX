#include "device_utils.h"
#include <supla/channel.h>

#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

namespace DeviceUtils {

// --- WiFi Stability ---
void setupWiFiStability() {
#ifdef ARDUINO_ARCH_ESP8266
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setPhyMode(WIFI_PHY_MODE_11G);
  WiFi.setOutputPower(20.5);
  WiFi.setAutoConnect(true);
  WiFi.persistent(false);
#endif

#ifdef ARDUINO_ARCH_ESP32
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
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

}  // namespace DeviceUtils