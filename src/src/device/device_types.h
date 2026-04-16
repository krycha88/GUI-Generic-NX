#pragma once
#include <Arduino.h>

// ===================== ENUMY =====================
enum ChannelType : uint8_t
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

  CHANNEL_POWER_CF,
  CHANNEL_POWER_CF1,
  CHANNEL_POWER_SEL,

  CHANNEL_CSE7766_TX,
  CHANNEL_CSE7766_RX,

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

enum I2CSensorType : uint8_t
{
  I2C_SENSOR_NONE = 0,
  I2C_SENSOR_BMP180,
  I2C_SENSOR_BMP280,
  I2C_SENSOR_BME280,
  I2C_OLED,
};

// ===================== STRUKTURY =====================

struct ChannelConfig {
  int8_t gpio;
  ChannelType type;
  uint8_t group;
  uint8_t buttonType;
  uint8_t suplaChannelNumber;
};

struct I2CSensorConfig {
  I2CSensorType type;
  bool enabled;
  uint8_t suplaChannelNumber;
};

struct GpioFunction {
  const char *name;
  ChannelType type;
  SuplaBase base;
  bool hasNumber;
  bool grouped;
};

#ifdef ESP8266
#define MAX_CHANNELS    16
#define MAX_I2C_SENSORS 8
#else
#define MAX_CHANNELS    32
#define MAX_I2C_SENSORS 16
#endif