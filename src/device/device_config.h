#pragma once
#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

// ===================== ENUMY =====================

enum ChannelType
{
  CHANNEL_NONE = 0,

  CHANNEL_RELAY,
  CHANNEL_RELAY_INVERTED,

  CHANNEL_BUTTON,
  CHANNEL_BUTTON_INVERTED,

  CHANNEL_LED,
  CHANNEL_LED_INVERTED,

  CHANNEL_ROLLER_SHUTTER_MOTOR_UP,
  CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN,

  CHANNEL_ROLLER_SHUTTER_BUTTON_UP,
  CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN,

  CHANNEL_DS18X20,
  CHANNEL_DHT22,

  CHANNEL_I2C_SCL,
  CHANNEL_I2C_SDA,

  CHANNEL_RGB_R,
  CHANNEL_RGB_G,
  CHANNEL_RGB_B,

  CHANNEL_RGBW_R,
  CHANNEL_RGBW_G,
  CHANNEL_RGBW_B,
  CHANNEL_RGBW_W,
  CHANNEL_DIMMER_W,

  CHANNEL_PZEM_TX,
  CHANNEL_PZEM_RX,

  CHANNEL_UNSUPPORTED
};

enum SuplaBase : uint8_t
{
  BASE_NONE = 0xFF,

  BASE_RELAY = 0,
  BASE_BUTTON = 16,
  BASE_LED = 32,
  BASE_ROLLER_SHUTTER = 36,
  BASE_THERMOSTAT = 40,

  BASE_ELECTRICITY_METER = 45,

  BASE_THERMOMETER = 48,
  BASE_TEMP = 50,
  BASE_TEMP_HUMID = 55,
  BASE_TEMP_PRESS = 60,
  BASE_TEMP_HUMID_PRESS = 65,
  BASE_DS18X20 = 70,

  BASE_RGB = 91,
  BASE_RGBW = 96,
  BASE_DIMMER = 101,

  BASE_UNSUPPORTED = 124
};

// ===================== STRUKTURY =====================

struct ChannelConfig {
  int gpio;
  ChannelType type;
  int functionId;
  uint8_t group;
  uint8_t buttonType;
  uint8_t suplaChannelNumber;
};

struct GpioFunction {
  const char *name;
  ChannelType type;
  SuplaBase base;
  int functionId;
  bool hasNumber;
  bool grouped;
};

// ===================== GLOBALNE ZMIENNE =====================

#ifdef ESP8266
#define MAX_CHANNELS 16
#else
#define MAX_CHANNELS 32
#endif

extern ChannelConfig channels[MAX_CHANNELS];
extern uint8_t channelCount;

extern GpioFunction gpioFunctions[];
extern const uint8_t gpioFunctionsCount;

// ===================== DEKLARACJE FUNKCJI =====================

GpioFunction *getFunctionByIndex(int index);
uint8_t findLowestFreeSuplaChannel(SuplaBase base);
uint8_t assignGroupedSuplaChannel(int group, SuplaBase base);
GpioFunction *getFunctionByType(ChannelType type);
int getChannelGpio(ChannelType type, int group);