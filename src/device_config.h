#pragma once
#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>

#include <supla/sensor/DHT.h>
#include "storage.h"

enum ChannelType
{
  CHANNEL_NONE = 0,
  CHANNEL_RELAY,
  CHANNEL_RELAY_INVERTED,
  CHANNEL_BUTTON,
  CHANNEL_BUTTON_INVERTED,
  CHANNEL_LED,
  CHANNEL_LED_INVERTED,
  CHANNEL_I2C_SCL,
  CHANNEL_I2C_SDA,

  CHANNEL_DHT22,

};

enum SuplaBase : uint8_t
{
  BASE_NONE = 0xFF,  // Brak kanału
  BASE_RELAY = 0,    // 0–15
  BASE_BUTTON = 16,  // 16–31 (ActionTrigger)
  BASE_LED = 32,     // 32–47

  // Sensory
  BASE_THERMOMETER = 48,  // 48–63 (np. DS18B20, BMP280_T)
  BASE_TEMP = 48,         // tylko temperatura
  BASE_TEMP_HUMID = 64,   // wilgotność + temperatura
  BASE_TEMP_PRESS = 80,   // temperatura + ciśnienie
  BASE_TEMP_HUMID_PRESS = 96

  // (opcjonalnie)
  // BASE_I2C       = XX   // ← nie jest SUPLA channel, więc NIE dodajemy
};

struct ChannelConfig {
  ChannelType type = CHANNEL_NONE;  // typ kanału
  int index = 0;                    // np. Relay1 → 101
  int gpio = -1;                    // -1 = brak przypisania
  uint8_t suplaChannelNumber = 0;
  uint8_t buttonType = 0;
};

#define MAX_CHANNELS 16
ChannelConfig channels[MAX_CHANNELS];
uint8_t channelCount = 0;

static const struct {
  uint8_t gpio;         // wartość liczbowa GPIO
  const char* gpioStr;  // GPIO jako string (np. do configu)
  const char* label;    // opis
} gpioList[] = {{16, "16", "D0 GPIO16"}, {5, "5", "D1 GPIO5"},    {4, "4", "D2 GPIO4"},    {0, "0", "D3 GPIO0"},
                {2, "2", "D4 GPIO2"},    {14, "14", "D5 GPIO14"}, {12, "12", "D6 GPIO12"}, {13, "13", "D7 GPIO13"},
                {15, "15", "D8 GPIO15"}, {3, "3", "RX GPIO3"},    {1, "1", "TX GPIO1"}};

struct GpioFunction {
  const char* name;
  int index;         // Twój własny ID (bez zmian)
  ChannelType type;  // Typ funkcji (bez zmian)
  uint8_t group;     // Numer grupy logicznej (0 = brak grupy)
  SuplaBase base;
};

GpioFunction gpioFunctions[] = {{"None", -1, CHANNEL_NONE, 0, BASE_NONE},

                                // ===== RELAY =====
                                {"Relay1", 101, CHANNEL_RELAY, 1, BASE_RELAY},
                                {"Relay2", 102, CHANNEL_RELAY, 2, BASE_RELAY},
                                {"Relay3", 103, CHANNEL_RELAY, 3, BASE_RELAY},
                                {"Relay4", 104, CHANNEL_RELAY, 4, BASE_RELAY},
                                {"Relay5", 105, CHANNEL_RELAY, 5, BASE_RELAY},

                                {"Relay1_i", 111, CHANNEL_RELAY_INVERTED, 1, BASE_RELAY},
                                {"Relay2_i", 112, CHANNEL_RELAY_INVERTED, 2, BASE_RELAY},
                                {"Relay3_i", 113, CHANNEL_RELAY_INVERTED, 3, BASE_RELAY},
                                {"Relay4_i", 114, CHANNEL_RELAY_INVERTED, 4, BASE_RELAY},
                                {"Relay5_i", 115, CHANNEL_RELAY_INVERTED, 5, BASE_RELAY},

                                {"Button1", 201, CHANNEL_BUTTON, 1, BASE_BUTTON},
                                {"Button2", 202, CHANNEL_BUTTON, 2, BASE_BUTTON},
                                {"Button3", 203, CHANNEL_BUTTON, 3, BASE_BUTTON},
                                {"Button4", 204, CHANNEL_BUTTON, 4, BASE_BUTTON},
                                {"Button5", 205, CHANNEL_BUTTON, 5, BASE_BUTTON},

                                {"Button1_i", 211, CHANNEL_BUTTON_INVERTED, 1, BASE_BUTTON},
                                {"Button2_i", 212, CHANNEL_BUTTON_INVERTED, 2, BASE_BUTTON},
                                {"Button3_i", 213, CHANNEL_BUTTON_INVERTED, 3, BASE_BUTTON},
                                {"Button4_i", 214, CHANNEL_BUTTON_INVERTED, 4, BASE_BUTTON},
                                {"Button5_i", 215, CHANNEL_BUTTON_INVERTED, 5, BASE_BUTTON},

                                // ===== LED =====
                                {"Led1", 288, CHANNEL_LED, 1, BASE_LED},
                                {"Led1i", 320, CHANNEL_LED_INVERTED, 1, BASE_LED},

                                // ===== SENSOR =====
                                {"DHT22", 400, CHANNEL_DHT22, 1, BASE_TEMP_HUMID},

                                // ===== I2C =====
                                {"I2C SCL", 608, CHANNEL_I2C_SCL, 0, BASE_NONE},
                                {"I2C SDA", 640, CHANNEL_I2C_SDA, 0, BASE_NONE}};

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
  const char* label;   // opis, np. "BMP280 Temp/Press"
  SuplaBase base;
};

// stała lista wszystkich możliwych czujników
static const I2CSensorDesc i2cSensorList[] = {{I2C_SENSOR_BMP280, 0x76, "BMP280", BASE_TEMP_PRESS},
                                              {I2C_SENSOR_BMP180, 0x77, "BMP180", BASE_TEMP_PRESS},
                                              {I2C_SENSOR_BME280, 0x60, "BME280", BASE_TEMP_HUMID_PRESS}};

struct I2CSensorConfig {
  I2CSensorType type;  // typ sensora (może być I2C_SENSOR_NONE)
  bool enabled;        // czy włączony
  uint8_t suplaChannelNumber;
};

#define MAX_I2C_SENSORS 8
I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
uint8_t i2cSensorCount = sizeof(i2cSensors) / sizeof(i2cSensors[0]);

struct DeviceRuntime {
  // Przekaźniki + grupy (do łączenia z przyciskami)
  Supla::Control::Relay* relays[MAX_CHANNELS];
  uint8_t relayGroup[MAX_CHANNELS];
  int relayCount = 0;

  // Przyciski (opcjonalnie, jeśli chcesz je potem sprzątać lub referencjonować)
  // Supla::Control::Button* buttons[MAX_CHANNELS];
  // int buttonCount = 0;

  int sdaPin = -1;
  int sclPin = -1;

  void clear() {
    relayCount = 0;
    sdaPin = sclPin = -1;
  }

  void cleanup() {
    for (int i = 0; i < relayCount; ++i) {
      delete relays[i];
      relays[i] = nullptr;
    }
    clear();
  }
};

DeviceRuntime rt;

static inline const GpioFunction* findGpioFuncById(int id) {
  const size_t count = sizeof(gpioFunctions) / sizeof(gpioFunctions[0]);

  for (size_t i = 0; i < count; ++i) {
    if (gpioFunctions[i].index == id)
      return &gpioFunctions[i];
  }
  return nullptr;
}

uint8_t calcSuplaChannel(GpioFunction* func) {
  uint8_t offset = 0;

  // oblicz kolejność w swojej rodzinie (base)
  for (auto& f : gpioFunctions) {
    if (f.base == func->base) {
      if (&f == func)
        break;
      offset++;
    }
  }

  return func->base + offset;
}

uint8_t findFreeSuplaChannel(uint8_t base) {
  // zakres 16 kanałów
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

  return 0xFF;  // brak miejsca
}
