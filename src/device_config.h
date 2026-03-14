#pragma once
#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>

#include <supla/sensor/DHT.h>
#include "i2c_sensor_parameter.h"

enum ChannelType
{
  CHANNEL_NONE = 0,
  CHANNEL_RELAY,
  CHANNEL_RELAY_INVERTED,
  CHANNEL_BUTTON,
  CHANNEL_BUTTON_INVERTED,
  CHANNEL_LED,
  CHANNEL_LED_INVERTED,
  CHANNEL_SENSOR,
  CHANNEL_DS18x20,
  CHANNEL_I2C_SCL,
  CHANNEL_I2C_SDA,
  CHANNEL_BME280,
  CHANNEL_BMP180,
  CHANNEL_BMP280,
  CHANNEL_DHT22,
  CHANNEL_ADC
};

struct ChannelConfig {
  ChannelType type = CHANNEL_NONE;  // typ kanału
  int index = 0;                    // np. Relay1 → 101
  int gpio = -1;                    // -1 = brak przypisania
  uint8_t buttonType = 0;
};

#define MAX_CHANNELS 16
ChannelConfig channels[MAX_CHANNELS];
uint8_t channelCount = 0;

enum I2CSensorType
{
  I2C_SENSOR_NONE = 0,
  I2C_SENSOR_BMP180,
  I2C_SENSOR_BMP280,
  I2C_SENSOR_BME280,
};

struct I2CSensorDesc {
  I2CSensorType type;  // typ sensora
  uint8_t address;     // stały adres I2C
  const char *label;   // opis, np. "BMP280 Temp/Press"
};

// stała lista wszystkich możliwych czujników
static const I2CSensorDesc i2cSensorList[] = {
    {I2C_SENSOR_BMP280, 0x76, "BMP280"}, {I2C_SENSOR_BMP180, 0x77, "BMP180"}, {I2C_SENSOR_BME280, 0x60, "BME280"}};

struct I2CSensorConfig {
  I2CSensorType type;  // typ sensora (może być I2C_SENSOR_NONE)
  bool enabled;        // czy włączony
};

#define MAX_I2C_SENSORS 8
I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
uint8_t i2cSensorCount = sizeof(i2cSensors) / sizeof(i2cSensors[0]);

static const struct {
  uint8_t gpio;         // wartość liczbowa GPIO
  const char *gpioStr;  // GPIO jako string (np. do configu)
  const char *label;    // opis
} gpioList[] = {{16, "16", "D0 GPIO16"}, {5, "5", "D1 GPIO5"},    {4, "4", "D2 GPIO4"},    {0, "0", "D3 GPIO0"},
                {2, "2", "D4 GPIO2"},    {14, "14", "D5 GPIO14"}, {12, "12", "D6 GPIO12"}, {13, "13", "D7 GPIO13"},
                {15, "15", "D8 GPIO15"}, {3, "3", "RX GPIO3"},    {1, "1", "TX GPIO1"}};

struct GpioFunction {
  const char *name;
  int index;         // Twój własny ID
  ChannelType type;  // Typ funkcji
};

GpioFunction gpioFunctions[] = {{"None", -1, CHANNEL_NONE},

                                // ===== Przekaźniki =====
                                {"Relay1", 101, CHANNEL_RELAY},
                                {"Relay2", 102, CHANNEL_RELAY},
                                {"Relay3", 103, CHANNEL_RELAY},
                                {"Relay4", 104, CHANNEL_RELAY},
                                {"Relay5", 105, CHANNEL_RELAY},

                                // Przekaźniki odwrócone
                                {"Relay1_i", 111, CHANNEL_RELAY_INVERTED},
                                {"Relay2_i", 112, CHANNEL_RELAY_INVERTED},
                                {"Relay3_i", 113, CHANNEL_RELAY_INVERTED},
                                {"Relay4_i", 114, CHANNEL_RELAY_INVERTED},
                                {"Relay5_i", 115, CHANNEL_RELAY_INVERTED},

                                // ===== Przyciski =====
                                {"Button1", 201, CHANNEL_BUTTON},
                                {"Button2", 202, CHANNEL_BUTTON},
                                {"Button3", 203, CHANNEL_BUTTON},
                                {"Button4", 204, CHANNEL_BUTTON},
                                {"Button5", 205, CHANNEL_BUTTON},

                                // Przyciski odwrócone
                                {"Button1_i", 211, CHANNEL_BUTTON_INVERTED},
                                {"Button2_i", 212, CHANNEL_BUTTON_INVERTED},
                                {"Button3_i", 213, CHANNEL_BUTTON_INVERTED},
                                {"Button4_i", 214, CHANNEL_BUTTON_INVERTED},
                                {"Button5_i", 215, CHANNEL_BUTTON_INVERTED},

                                {"Led1", 288, CHANNEL_LED},
                                {"Led1i", 320, CHANNEL_LED_INVERTED},

                                // ===== Sensory =====
                                {"I2C SCL", 608, CHANNEL_I2C_SCL},
                                {"I2C SDA", 640, CHANNEL_I2C_SDA}};

struct ChannelRuntime {
  std::vector<Supla::Control::Relay *> relays;
  std::vector<Supla::Control::Button *> buttons;
};

std::vector<ChannelRuntime> runtimeChannels;

inline void loadChannels() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  // ===== GPIO channels =====
  cfg->getUInt8("ch_count", &channelCount);
  if (channelCount > MAX_CHANNELS)
    channelCount = MAX_CHANNELS;

  cfg->getBlob("channels", reinterpret_cast<char *>(channels), sizeof(ChannelConfig) * channelCount);

  // przygotuj runtime
  runtimeChannels.clear();
  runtimeChannels.resize(channelCount);

  // ===== I2C sensors =====
  // cfg->getUInt8("i2c_count", &i2cSensorCount);
  // if (i2cSensorCount > MAX_I2C_SENSORS)
  //   i2cSensorCount = MAX_I2C_SENSORS;

  cfg->getBlob("i2c_sensors", reinterpret_cast<char *>(i2cSensors), sizeof(I2CSensorConfig) * i2cSensorCount);
}

inline void saveChannels() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  // ===== GPIO channels =====
  cfg->setUInt8("ch_count", channelCount);

  cfg->setBlob("channels", reinterpret_cast<const char *>(channels), sizeof(ChannelConfig) * channelCount);

  // ===== I2C sensors =====
  // cfg->setUInt8("i2c_count", i2cSensorCount);

  cfg->setBlob("i2c_sensors", reinterpret_cast<const char *>(i2cSensors), sizeof(I2CSensorConfig) * i2cSensorCount);

  cfg->saveWithDelay(5000);
}

void attachButtons() {
  for (int i = 0; i < channelCount; i++) {
    auto &btnChannel = channels[i];
    auto &rtBtn = runtimeChannels[i];

    // Pomijamy kanały bez przycisków
    if (rtBtn.buttons.empty())
      continue;

    for (auto button : rtBtn.buttons) {
      auto at = new Supla::Control::ActionTrigger();

      // Przypisujemy wszystkie przekaźniki w runtimeChannels, które mają ten sam index grupy
      int buttonGroup = btnChannel.index % 100;

      for (int j = 0; j < channelCount; j++) {
        auto &relayChannel = channels[j];
        auto &rtRelay = runtimeChannels[j];

        if (rtRelay.relays.empty())
          continue;

        int relayGroup = relayChannel.index % 100;

        // jeśli numer grupy pasuje, przypisujemy przekaźnik do przycisku
        if (relayGroup == buttonGroup) {
          for (auto relay : rtRelay.relays) {
            relay->attach(button);
            at->setRelatedChannel(relay);
          }
        }
      }

      at->attach(button);
    }
  }
}

inline int32_t cfgGetInt32(const char *key, int32_t def = 0, int32_t minVal = 0, int32_t maxVal = 0) {
  auto cfg = Supla::Storage::ConfigInstance();
  int32_t value;

  if (!cfg || !cfg->getInt32(key, &value)) {
    value = def;
    if (cfg) {
      cfg->setInt32(key, value);
    }
  }

  if ((minVal != 0 && value < minVal) || (maxVal != 0 && value > maxVal)) {
    value = def;
    if (cfg) {
      cfg->setInt32(key, value);
    }
  }

  // SUPLA_LOG_DEBUG("# Param[%s]: %d", key, value);
  return value;
}

inline uint32_t cfgGetUInt32(const char *key, uint32_t def = 0, uint32_t minVal = 0, uint32_t maxVal = 0) {
  auto cfg = Supla::Storage::ConfigInstance();
  uint32_t value;

  if (!cfg->getUInt32(key, &value)) {
    value = def;
    cfg->setUInt32(key, value);
  }

  if ((minVal != 0 && value < minVal) || (maxVal != 0 && value > maxVal)) {
    value = def;
    cfg->setUInt32(key, value);
  }

  // SUPLA_LOG_DEBUG("# Param[%s]: %u", key, value);
  return value;
}

inline void cfgGetString(const char *key, char *value, size_t maxSize, const char *def = "") {
  auto cfg = Supla::Storage::ConfigInstance();

  if (cfg && cfg->getString(key, value, maxSize)) {
    SUPLA_LOG_DEBUG("# Param[%s]: %s", key, value);
  }
  else {
    strncpy(value, def, maxSize);
    value[maxSize - 1] = '\0';  // zabezpieczenie końca stringa
    if (cfg) {
      cfg->setString(key, value);
    }
    // SUPLA_LOG_DEBUG("# Param[%s] is not set, default=%s", key, value);
  }
}

inline uint32_t cfgGetStringAsUInt32(const char *key, uint32_t def = 0) {
  char valueStr[32];
  cfgGetString(key, valueStr, sizeof(valueStr), "-1");

  if (strcmp(valueStr, "-1") == 0) {
    return def;
  }

  return static_cast<uint32_t>(atoi(valueStr));
}
// if (Supla::Storage::ConfigInstance()->getString(DEV_NAME, devName, 30)) {
//   SUPLA_LOG_DEBUG("# Param[%s]: %s", DEV_NAME, devName);
// }
// else {
//   SUPLA_LOG_DEBUG("# Param[%s] is not set", DEV_NAME);
// }

inline bool cfgSetUInt32(const char *key, uint32_t value, uint32_t minVal, uint32_t maxVal, uint32_t &varRef) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return false;

  if (value < minVal)
    value = minVal;
  if (value > maxVal)
    value = maxVal;

  cfg->setUInt32(key, value);
  varRef = value;

  // SUPLA_LOG_DEBUG("# Set Param[%s]: %u", key, value);
  return true;
}

inline bool cfgSetInt32(const char *key, int32_t value, int32_t minVal, int32_t maxVal, int32_t &varRef) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return false;

  if (value < minVal)
    value = minVal;
  if (value > maxVal)
    value = maxVal;

  cfg->setInt32(key, value);
  varRef = value;

  // SUPLA_LOG_DEBUG("# Set Param[%s]: %d", key, value);
  return true;
}
