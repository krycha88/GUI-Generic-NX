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
  uint8_t group;     // <--- NOWE: numer grupy logicznej (0 = brak grupy)
};

GpioFunction gpioFunctions[] = {{"None", -1, CHANNEL_NONE, 0},

                                // ===== Przekaźniki =====
                                {"Relay1", 101, CHANNEL_RELAY, 1},
                                {"Relay2", 102, CHANNEL_RELAY, 2},
                                {"Relay3", 103, CHANNEL_RELAY, 3},
                                {"Relay4", 104, CHANNEL_RELAY, 4},
                                {"Relay5", 105, CHANNEL_RELAY, 5},

                                // Przekaźniki odwrócone
                                {"Relay1_i", 111, CHANNEL_RELAY_INVERTED, 1},
                                {"Relay2_i", 112, CHANNEL_RELAY_INVERTED, 2},
                                {"Relay3_i", 113, CHANNEL_RELAY_INVERTED, 3},
                                {"Relay4_i", 114, CHANNEL_RELAY_INVERTED, 4},
                                {"Relay5_i", 115, CHANNEL_RELAY_INVERTED, 5},

                                // ===== Przyciski =====
                                {"Button1", 201, CHANNEL_BUTTON, 1},
                                {"Button2", 202, CHANNEL_BUTTON, 2},
                                {"Button3", 203, CHANNEL_BUTTON, 3},
                                {"Button4", 204, CHANNEL_BUTTON, 4},
                                {"Button5", 205, CHANNEL_BUTTON, 5},

                                // Przyciski odwrócone
                                {"Button1_i", 211, CHANNEL_BUTTON_INVERTED, 1},
                                {"Button2_i", 212, CHANNEL_BUTTON_INVERTED, 2},
                                {"Button3_i", 213, CHANNEL_BUTTON_INVERTED, 3},
                                {"Button4_i", 214, CHANNEL_BUTTON_INVERTED, 4},
                                {"Button5_i", 215, CHANNEL_BUTTON_INVERTED, 5},

                                {"Led1", 288, CHANNEL_LED, 1},
                                {"Led1i", 320, CHANNEL_LED_INVERTED, 1},

                                // ===== Sensory =====
                                {"I2C SCL", 608, CHANNEL_I2C_SCL, 0},
                                {"I2C SDA", 640, CHANNEL_I2C_SDA, 0}};

struct DeviceRuntime {
  // Przekaźniki + grupy (do łączenia z przyciskami)
  Supla::Control::Relay* relays[MAX_CHANNELS];
  uint8_t relayGroup[MAX_CHANNELS];
  int relayCount = 0;

  // Przyciski (opcjonalnie, jeśli chcesz je potem sprzątać lub referencjonować)
  Supla::Control::Button* buttons[MAX_CHANNELS];
  int buttonCount = 0;

  // LED-y (opcjonalnie)
  // Supla::Device::StatusLed* leds[MAX_CHANNELS];
  // int                       ledCount = 0;

  // I2C (opcjonalnie; tylko piny lub też wskaźniki do sensorów)
  int sdaPin = -1;
  int sclPin = -1;

  // (opcjonalnie) Czujniki I2C – jeśli chcesz trzymać wskaźniki
  // Supla::Sensor::BME280* bmeList[MAX_I2C_SENSORS]; int bmeCount = 0;

  void clear() {
    relayCount = 0;
    buttonCount = 0;
    // ledCount = 0;
    sdaPin = sclPin = -1;
  }

  void cleanup() {
    for (int i = 0; i < buttonCount; ++i) {
      delete buttons[i];
      buttons[i] = nullptr;
    }
    for (int i = 0; i < relayCount; ++i) {
      delete relays[i];
      relays[i] = nullptr;
    }
    // for (int i = 0; i < ledCount;    ++i) { delete leds[i];    leds[i]    = nullptr; }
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