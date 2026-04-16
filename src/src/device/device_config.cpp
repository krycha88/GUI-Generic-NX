#include "device_config.h"
#include "../sensor/i2c_sensor_parameter.h"

#include <supla/storage/config.h>
#include <supla/storage/storage.h>

// ===================== DEFINICJE GLOBALNE =====================

GpioFunction gpioFunctions[] = {
    {"None", CHANNEL_NONE, BASE_NONE, false, false},

#ifdef SUPLA_RELAY
    {"Relay", CHANNEL_RELAY, BASE_RELAY, true, false},
    {"Relay (inverted)", CHANNEL_RELAY_INVERTED, BASE_RELAY, true, false},
#endif

#ifdef SUPLA_BUTTON
    {"Button (active high)", CHANNEL_BUTTON, BASE_BUTTON, true, false},
    {"Button (active low)", CHANNEL_BUTTON_INVERTED, BASE_BUTTON, true, false},
    {"Button (active high, no pullup)", CHANNEL_BUTTON_NOPULLUP, BASE_BUTTON, true, false},
    {"Button (active low, no pullup)", CHANNEL_BUTTON_INVERTED_NOPULLUP, BASE_BUTTON, true, false},
#endif

    {"LED (active HIGH)", CHANNEL_LED, BASE_LED, true, false},
    {"LED (active LOW)", CHANNEL_LED_INVERTED, BASE_LED, true, false},

#ifdef SUPLA_DS18B20
    {"DS18x20", CHANNEL_DS18X20, BASE_DS18X20, false, false},
#endif

#ifdef SUPLA_DHT22
    {"DHT22", CHANNEL_DHT22, BASE_TEMP_HUMID, true, false},
#endif

#ifdef SUPLA_PZEM
    {"PZEM TX", CHANNEL_PZEM_TX, BASE_ELECTRICITY_METER, false, true},
    {"PZEM RX", CHANNEL_PZEM_RX, BASE_ELECTRICITY_METER, false, true},
#endif

#ifdef SUPLA_I2C
    {"I2C SCL", CHANNEL_I2C_SCL, BASE_NONE, false, false},
    {"I2C SDA", CHANNEL_I2C_SDA, BASE_NONE, false, false},
#endif

#ifdef SUPLA_RGBW
    {"RGB Red", CHANNEL_RGB_R, BASE_RGB, true, true},
    {"RGB Green", CHANNEL_RGB_G, BASE_RGB, true, true},
    {"RGB Blue", CHANNEL_RGB_B, BASE_RGB, true, true},

    {"RGBW Red", CHANNEL_RGBW_R, BASE_RGBW, true, true},
    {"RGBW Green", CHANNEL_RGBW_G, BASE_RGBW, true, true},
    {"RGBW Blue", CHANNEL_RGBW_B, BASE_RGBW, true, true},
    {"RGBW White", CHANNEL_RGBW_W, BASE_RGBW, true, true},

    {"Brightness (W)", CHANNEL_DIMMER_W, BASE_DIMMER, true, false},
#endif

#ifdef SUPLA_ROLLERSHUTTER
    {"Shutter Motor Up", CHANNEL_ROLLER_SHUTTER_MOTOR_UP, BASE_ROLLER_SHUTTER, true, false},
    {"Shutter Motor Down", CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN, BASE_ROLLER_SHUTTER, true, false},

    {"Shutter Button Up", CHANNEL_ROLLER_SHUTTER_BUTTON_UP, BASE_BUTTON, true, false},
    {"Shutter Button Down", CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN, BASE_BUTTON, true, false},
#endif
#ifdef SUPLA_HLW8012
    {"Power CF", CHANNEL_POWER_CF, BASE_ELECTRICITY_METER, false, false},
    {"Power CF1", CHANNEL_POWER_CF1, BASE_ELECTRICITY_METER, false, false},
    {"Power SEL", CHANNEL_POWER_SEL, BASE_ELECTRICITY_METER, false, false},
#endif
#ifdef SUPLA_CSE7766
    //{"CSE TX", CHANNEL_CSE7766_TX, BASE_ELECTRICITY_METER, false, false},
    {"CSE7766 RX", CHANNEL_CSE7766_RX, BASE_ELECTRICITY_METER, false, false},
#endif

#ifdef SUPLA_LIMIT_SWITCH
    {"Binary Sensor (active LOW)", CHANNEL_BINARY_SENSOR, BASE_BINARY_SENSOR, true, false},
    {"Binary Sensor (active HIGH)", CHANNEL_BINARY_SENSOR_INVERTED, BASE_BINARY_SENSOR, true, false},
    {"Binary Sensor (active LOW, no pull-up)", CHANNEL_BINARY_SENSOR_NOPULLUP, BASE_BINARY_SENSOR, true, false},
    {"Binary Sensor (active HIGH, no pull-up)", CHANNEL_BINARY_SENSOR_INVERTED_NOPULLUP, BASE_BINARY_SENSOR, true, false},
#endif
};

const uint8_t gpioFunctionsCount = sizeof(gpioFunctions) / sizeof(gpioFunctions[0]);

// ===================== IMPLEMENTACJA FUNKCJI =====================
uint8_t findLowestFreeSuplaChannel(SuplaBase base) {
  if (base == BASE_NONE)
    return 0xFF;

  for (uint8_t offset = 0; offset < 16; offset++) {
    uint8_t candidate = base + offset;

    bool used = false;
    for (uint8_t i = 0; i < config.channelCount; i++) {
      if (config.channels[i].suplaChannelNumber == candidate) {
        used = true;
        break;
      }
    }

    if (!used)
      return candidate;
  }

  return 0xFF;
}

uint8_t assignGroupedSuplaChannel(uint8_t group, SuplaBase base) {
  if (base == BASE_NONE || group <= 0)
    return (base == BASE_NONE) ? 0xFF : base;

  uint8_t candidate = base + (group - 1);

  for (uint8_t i = 0; i < config.channelCount; i++) {
    auto &c = config.channels[i];

    auto *f = getFunctionByType(c.type);
    if (!f)
      continue;

    if (f->base == base && c.suplaChannelNumber == candidate && c.group != group) {
      return findLowestFreeSuplaChannel(base);
    }
  }

  return candidate;
}

GpioFunction *getFunctionByType(ChannelType type) {
  for (auto &f : gpioFunctions) {
    if (f.type == type)
      return &f;
  }
  return nullptr;
}

uint8_t getChannelGpio(ChannelType type, uint8_t group) {
  for (size_t i = 0; i < config.channelCount; i++) {
    const auto &c = config.channels[i];

    if (c.gpio < 0)
      continue;

    if (c.type == type && c.group == group) {
      return c.gpio;
    }
  }

  return -1;
}