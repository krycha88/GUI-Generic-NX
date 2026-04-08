#include "device_config.h"
#include "../sensor/i2c_sensor_parameter.h"

#include <supla/storage/config.h>
#include <supla/storage/storage.h>

// ===================== DEFINICJE GLOBALNE =====================

ChannelConfig channels[MAX_CHANNELS];
uint8_t channelCount = 0;

GpioFunction gpioFunctions[] = {

    {"None", CHANNEL_NONE, BASE_NONE, -1, false, false},

#ifdef SUPLA_RELAY
    {"Relay", CHANNEL_RELAY, BASE_RELAY, 100, true, false},
    {"Relay (inverted)", CHANNEL_RELAY_INVERTED, BASE_RELAY, 110, true, false},
#endif

#ifdef SUPLA_BUTTON
    {"Button", CHANNEL_BUTTON, BASE_BUTTON, 200, true, false},
    {"Button (inverted)", CHANNEL_BUTTON_INVERTED, BASE_BUTTON, 210, true, false},
#endif

#ifdef SUPLA_RELAY
    {"LED", CHANNEL_LED, BASE_LED, 300, true, false},
    {"LED (inverted)", CHANNEL_LED_INVERTED, BASE_LED, 310, true, false},
#endif

#ifdef SUPLA_DS18B20
    {"DS18x20", CHANNEL_DS18X20, BASE_DS18X20, 400, false, false},
#endif

#ifdef SUPLA_DHT22
    {"DHT22", CHANNEL_DHT22, BASE_TEMP_HUMID, 401, true, false},
#endif

#ifdef SUPLA_PZEM
    {"PZEM TX", CHANNEL_PZEM_TX, BASE_ELECTRICITY_METER, 900, false, true},
    {"PZEM RX", CHANNEL_PZEM_RX, BASE_ELECTRICITY_METER, 901, false, true},
#endif

#ifdef SUPLA_I2C
    {"I2C SCL", CHANNEL_I2C_SCL, BASE_NONE, 608, false, false},
    {"I2C SDA", CHANNEL_I2C_SDA, BASE_NONE, 640, false, false},
#endif

#ifdef SUPLA_RGBW
    {"RGB Red", CHANNEL_RGB_R, BASE_RGB, 700, true, true},
    {"RGB Green", CHANNEL_RGB_G, BASE_RGB, 701, true, true},
    {"RGB Blue", CHANNEL_RGB_B, BASE_RGB, 702, true, true},

    {"RGBW Red", CHANNEL_RGBW_R, BASE_RGBW, 710, true, true},
    {"RGBW Green", CHANNEL_RGBW_G, BASE_RGBW, 711, true, true},
    {"RGBW Blue", CHANNEL_RGBW_B, BASE_RGBW, 712, true, true},
    {"RGBW White", CHANNEL_RGBW_W, BASE_RGBW, 713, true, true},

    {"Brightness (W)", CHANNEL_DIMMER_W, BASE_DIMMER, 704, true, false},
#endif

#ifdef SUPLA_ROLLERSHUTTER
    {"Shutter Motor Up", CHANNEL_ROLLER_SHUTTER_MOTOR_UP, BASE_ROLLER_SHUTTER, 800, true, false},
    {"Shutter Motor Down", CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN, BASE_ROLLER_SHUTTER, 801, true, false},

    {"Shutter Button Up", CHANNEL_ROLLER_SHUTTER_BUTTON_UP, BASE_BUTTON, 810, true, false},
    {"Shutter Button Down", CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN, BASE_BUTTON, 811, true, false},
#endif
};

const uint8_t gpioFunctionsCount = sizeof(gpioFunctions) / sizeof(gpioFunctions[0]);

// ===================== IMPLEMENTACJA FUNKCJI =====================

GpioFunction *getFunctionByIndex(int functionId) {
  for (auto &f : gpioFunctions) {
    if (f.functionId == functionId)
      return &f;
  }
  return nullptr;
}

uint8_t findLowestFreeSuplaChannel(SuplaBase base) {
  if (base == BASE_NONE)
    return 0xFF;

  for (uint8_t offset = 0; offset < 16; offset++) {
    uint8_t candidate = base + offset;

    bool used = false;
    for (uint8_t i = 0; i < channelCount; i++) {
      if (channels[i].suplaChannelNumber == candidate) {
        used = true;
        break;
      }
    }

    if (!used)
      return candidate;
  }

  return 0xFF;
}

uint8_t assignGroupedSuplaChannel(int group, SuplaBase base) {
  if (base == BASE_NONE || group <= 0)
    return (base == BASE_NONE) ? 0xFF : base;

  uint8_t candidate = base + (group - 1);

  for (uint8_t i = 0; i < channelCount; i++) {
    auto &c = channels[i];

    auto *f = getFunctionByIndex(c.functionId);
    if (!f)
      continue;

    if (f->base == base && c.suplaChannelNumber == candidate && c.group != group) {
      return findLowestFreeSuplaChannel(base);
    }
  }

  return candidate;
}

GpioFunction *getFunctionByType(ChannelType type) {
  const uint8_t functionCount = sizeof(gpioFunctions) / sizeof(gpioFunctions[0]);

  for (uint8_t i = 0; i < functionCount; i++) {
    if (gpioFunctions[i].type == type) {
      return &gpioFunctions[i];
    }
  }

  return nullptr;
}

int getChannelGpio(ChannelType type, int group) {
    for (size_t i = 0; i < channelCount; i++) {
        const auto &c = channels[i];

        if (c.gpio < 0)
            continue;

        if (c.type == type && c.group == group) {
            return c.gpio;
        }
    }

    return -1;
}