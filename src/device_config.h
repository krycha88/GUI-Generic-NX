#pragma once
#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>

#include <supla/sensor/DHT.h>
#include "storage.h"

enum ChannelType
{
  // --- PODSTAWOWE ---
  CHANNEL_NONE = 0,

  CHANNEL_RELAY,
  CHANNEL_RELAY_INVERTED,

  CHANNEL_BUTTON,
  CHANNEL_BUTTON_INVERTED,

  CHANNEL_LED,
  CHANNEL_LED_INVERTED,

  // --- SENSORY ---
  CHANNEL_DHT22,

  // --- I2C PINS ---
  CHANNEL_I2C_SCL,
  CHANNEL_I2C_SDA,

  CHANNEL_RGB_R,  // RED PIN
  CHANNEL_RGB_G,  // GREEN PIN
  CHANNEL_RGB_B,  // BLUE PIN

  CHANNEL_RGBW_R,  // RED PIN
  CHANNEL_RGBW_G,  // GREEN PIN
  CHANNEL_RGBW_B,  // BLUE PIN
  CHANNEL_RGBW_W,  // WHITE PIN

  // DIMMER / W-only (jasność)
  CHANNEL_DIMMER_W,

  // -------------------------------
  // NIEOBSŁUGIWANE / PRZYSZŁE
  // -------------------------------
  CHANNEL_UNSUPPORTED
};

enum SuplaBase : uint8_t
{
  BASE_NONE = 0xFF,  // brak kanału w SUPLI

  // GŁÓWNE TYPY, OFICJALNE
  BASE_RELAY = 0,    // 0–15
  BASE_BUTTON = 16,  // 16–31
  BASE_LED = 32,     // 32–47

  // CZUJNIKI
  BASE_THERMOMETER = 48,  // 48–63
  BASE_TEMP = 48,
  BASE_TEMP_HUMID = 64,        // 64–79
  BASE_TEMP_PRESS = 80,        // 80–95
  BASE_TEMP_HUMID_PRESS = 96,  // 96–111

  // TWOJE NOWE TYPY LED
  BASE_RGB = 112,  // 112–115 (RGB)
  BASE_RGBW = 116,
  BASE_DIMMER = 120,  // 120–123 (W / Brightness / Dimmer)

  // --- UWAGA: ZAKRES 124–127 WOLNY ---
  BASE_UNSUPPORTED = 124  // 124–127
};

struct ChannelConfig {
  int gpio;
  ChannelType type;
  int index;
  uint8_t group;
  uint8_t buttonType;
  uint8_t suplaChannelNumber;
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
  ChannelType type;
  SuplaBase base;
  int index;
  bool hasNumber;
  bool grouped;  // 🔥 tylko to
};

GpioFunction gpioFunctions[] = {{"None", CHANNEL_NONE, BASE_NONE, -1, false, false},

                                {"Relay", CHANNEL_RELAY, BASE_RELAY, 100, true, false},
                                {"Relay (inverted)", CHANNEL_RELAY_INVERTED, BASE_RELAY, 110, true, false},

                                {"Button", CHANNEL_BUTTON, BASE_BUTTON, 200, true, false},
                                {"Button (inverted)", CHANNEL_BUTTON_INVERTED, BASE_BUTTON, 210, true, false},

                                {"LED", CHANNEL_LED, BASE_LED, 300, true},
                                {"LED (inverted)", CHANNEL_LED_INVERTED, BASE_LED, 310, true, false},

                                {"DHT22", CHANNEL_DHT22, BASE_TEMP_HUMID, 400, true, false},

                                {"I2C SCL", CHANNEL_I2C_SCL, BASE_NONE, 608, false, false},
                                {"I2C SDA", CHANNEL_I2C_SDA, BASE_NONE, 640, false, false},

                                {"RGB Red", CHANNEL_RGB_R, BASE_RGB, 700, true, true},
                                {"RGB Green", CHANNEL_RGB_G, BASE_RGB, 701, true, true},
                                {"RGB Blue", CHANNEL_RGB_B, BASE_RGB, 702, true, true},

                                {"RGBW Red", CHANNEL_RGBW_R, BASE_RGBW, 710, true, true},
                                {"RGBW Green", CHANNEL_RGBW_G, BASE_RGBW, 711, true, true},
                                {"RGBW Blue", CHANNEL_RGBW_B, BASE_RGBW, 712, true, true},
                                {"RGBW White", CHANNEL_RGBW_W, BASE_RGBW, 713, true, true},

                                {"Brightness (W)", CHANNEL_DIMMER_W, BASE_DIMMER, 704, true, false}

};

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
  // Supla::Control::Relay* relays[MAX_CHANNELS];
  // uint8_t relayGroup[MAX_CHANNELS];
  // int relayCount = 0;

  // Przyciski (opcjonalnie, jeśli chcesz je potem sprzątać lub referencjonować)
  // Supla::Control::Button* buttons[MAX_CHANNELS];
  // int buttonCount = 0;

  int sdaPin = -1;
  int sclPin = -1;

  void clear() {
    //  relayCount = 0;
    sdaPin = sclPin = -1;
  }

  // void cleanup() {
  //   for (int i = 0; i < relayCount; ++i) {
  //     delete relays[i];
  //     relays[i] = nullptr;
  //   }
  //   clear();
  // }
};

DeviceRuntime rt;

// ================= HELPER =================
// Szuka funkcji po jej "index" (np. 100, 700 itd.)
GpioFunction* getFunctionByIndex(int index) {
  for (auto& f : gpioFunctions) {
    if (f.index == index)
      return &f;
  }
  return nullptr;
}

// ================= SZUKANIE WOLNEGO SUPLA =================
// Znajduje pierwszy wolny kanał w zakresie base..base+15
uint8_t findLowestFreeSuplaChannel(uint8_t base) {
  for (uint8_t offset = 0; offset < 16; offset++) {
    uint8_t candidate = base + offset;

    bool used = false;
    for (uint8_t i = 0; i < channelCount; i++) {
      if (channels[i].suplaChannelNumber == candidate) {
        used = true;
        break;
      }
    }

    if (!used) {
      return candidate; // 🔥 pierwszy wolny (czyli 16 wróci!)
    }
  }

  return 0xFF;
}

// ================= GRUPOWANIE =================
// Każda grupa dostaje offset: base + (group-1)
// np. RGB: 112,113,114...
uint8_t assignGroupedSuplaChannel(int group, SuplaBase base) {
  if (group <= 0)
    return base;

  uint8_t candidate = base + (group - 1);

  // sprawdź konflikt (inny kanał używa tego samego numeru)
  for (uint8_t i = 0; i < channelCount; i++) {
    auto& c = channels[i];

    auto* f = getFunctionByIndex(c.index);
    if (!f)
      continue;

    if (f->base == base && c.suplaChannelNumber == candidate && c.group != group) {
      Serial.printf("[CONFLICT] base=%d group=%d already used\n", base, group);

      // fallback → pierwszy wolny
      return findLowestFreeSuplaChannel(base);
    }
  }

  return candidate;
}