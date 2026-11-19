// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#ifndef SUPLA_DEVICE_TYPES_H
#define SUPLA_DEVICE_TYPES_H
#include <Arduino.h>

#ifdef ARDUINO_ARCH_ESP32
#define SUPLA_WS2812_STATUS_LED
#endif

#if defined(SUPLA_OLED) || defined(SUPLA_TFT_ILI9341)
#define SUPLA_DISPLAY
#endif

#if defined(SUPLA_ULTRASONIC) || defined(SUPLA_VL53L0X)
#define SUPLA_DISTANCE_SENSOR
#endif

#if defined(SUPLA_PCF8574) || defined(SUPLA_PCF8575) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9535)
#define SUPLA_DIGITAL_IO_EXPANDER
#endif

#if defined(SUPLA_DIGITAL_IO_EXPANDER) || defined(SUPLA_PCA9685)
#define SUPLA_IO_EXPANDER
#endif

#if defined(SUPLA_TFT_ILI9341) || defined(SUPLA_THERMOCOUPLE)
#define SUPLA_SPI_GPIO
#endif

#if defined(SUPLA_RELAY) || defined(SUPLA_LIMIT_SWITCH) || defined(SUPLA_ROLLERSHUTTER) || defined(SUPLA_THERMOCOUPLE) || defined(SUPLA_ADE7953)
#define SUPLA_GPIO_PARAMETERS
#endif

#if defined(SUPLA_GPIO_PARAMETERS) || defined(SUPLA_BUTTON) || defined(SUPLA_OUTPUT_PROTECTION) || defined(SUPLA_RGBW) || defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9535) || defined(SUPLA_PCA9685)
#define SUPLA_IO_PARAMETERS
#endif

#if defined(SUPLA_BME280) || defined(SUPLA_AHT10) || defined(SUPLA_SHT3X) || defined(SUPLA_SHT4X)
#define SUPLA_I2C_THERM_HYGRO
#endif

#if defined(SUPLA_DS18B20) || defined(SUPLA_DHT22) || defined(SUPLA_BMP180) || \
    defined(SUPLA_BMP280) || defined(SUPLA_BME280) || defined(SUPLA_LM75) || defined(SUPLA_ZIGBEE) || defined(SUPLA_CALCULATED_SENSORS)
#define SUPLA_THERMOMETER
#endif

#if defined(SUPLA_DHT22) || defined(SUPLA_I2C_THERM_HYGRO) || defined(SUPLA_ZIGBEE)
#define SUPLA_THERM_HYGRO
#endif

#if defined(SUPLA_BMP180) || defined(SUPLA_BMP280) || defined(SUPLA_BME280)
#define SUPLA_PRESSURE_SENSOR
#endif

#if defined(SUPLA_LM75) || defined(SUPLA_BMP180) || defined(SUPLA_BMP280) || defined(SUPLA_I2C_THERM_HYGRO) || defined(SUPLA_BH1750) || defined(SUPLA_OLED) || defined(SUPLA_INA219) || defined(SUPLA_VL53L0X)
#define SUPLA_I2C_SENSOR_UI
#endif

#if defined(SUPLA_IO_PARAMETERS) || defined(SUPLA_HVAC) || defined(SUPLA_I2C_SENSOR_UI) || defined(SUPLA_ULTRASONIC) || defined(SUPLA_ADC) || defined(SUPLA_DS1307)
#define SUPLA_GPIO_CONFIG_LINKS
#endif

#if defined(SUPLA_I2C_SENSOR_UI) || defined(SUPLA_IO_EXPANDER) || defined(SUPLA_ADE7953) || defined(SUPLA_DS1307)
#define SUPLA_I2C
#endif

#if defined(SUPLA_MQTT_SETTINGS) && (defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_ESP8266))
#define SUPLA_MQTT
#endif

// ESP8266 runs SUPLA or MQTT, never both at once
#if defined(SUPLA_MQTT) && defined(ARDUINO_ARCH_ESP8266)
#define SUPLA_MQTT_SINGLE_PROTOCOL
#endif

#ifdef ARDUINO_ARCH_ESP32
#include <soc/soc_caps.h>
#include <esp_idf_version.h>
#if defined(SUPLA_IO_EXPANDER)
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 4, 0)
#if SOC_I2C_NUM > 1
#define SUPLA_SECOND_I2C
#endif
#elif (defined(SOC_HP_I2C_NUM) && SOC_HP_I2C_NUM > 1) || (!defined(SOC_HP_I2C_NUM) && SOC_I2C_NUM > 1)
#define SUPLA_SECOND_I2C
#endif
#endif
#endif

#if defined(ARDUINO_ARCH_ESP8266) && (defined(SUPLA_CSE7761) || defined(SUPLA_BL0939) || defined(SUPLA_BL0942))
#define SUPLA_SOFTWARE_METER_UART
#endif

// ===================== ENUMY =====================
enum ChannelType : uint8_t
{
  CHANNEL_NONE = 0,

  CHANNEL_RELAY,
  CHANNEL_BUTTON,
  CHANNEL_LED,

  CHANNEL_ROLLER_SHUTTER_MOTOR_UP,
  CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN,

  CHANNEL_ROLLER_SHUTTER_BUTTON_UP,
  CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN,

  CHANNEL_DS18X20,
  CHANNEL_DHT22,
  CHANNEL_HVAC,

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

  CHANNEL_BINARY_SENSOR,
  CHANNEL_BUTTON_RESISTOR_LADDER,

  CHANNEL_CCT_WARM,
  CHANNEL_CCT_COLD,
  CHANNEL_STATUS_LED,
  CHANNEL_PZEM_TX_3PHASE,
  CHANNEL_PZEM_RX_3PHASE,
  CHANNEL_CSE7761_TX,
  CHANNEL_CSE7761_RX,
  CHANNEL_ACS758_DC,
  CHANNEL_ACS758_AC,
  CHANNEL_BL0939_TX,
  CHANNEL_BL0939_RX,
#ifdef SUPLA_ULTRASONIC
  CHANNEL_ULTRASONIC_TRIG,
  CHANNEL_ULTRASONIC_ECHO,
#endif
#ifdef SUPLA_SPI_GPIO
  CHANNEL_SPI_MOSI = 43,
  CHANNEL_SPI_SCK,
#endif
#ifdef SUPLA_TFT_ILI9341
  CHANNEL_TFT_CS = 45,
  CHANNEL_TFT_DC,
  CHANNEL_TFT_RST,
  CHANNEL_TFT_BL,
#endif
#ifdef SUPLA_ADC
  CHANNEL_ADC = 49,
#endif
  CHANNEL_BL0942_TX = 50,
  CHANNEL_BL0942_RX,
#ifdef SUPLA_SPI_GPIO
  CHANNEL_SPI_MISO = 52,
#endif
#ifdef SUPLA_TFT_ILI9341
  CHANNEL_TOUCH_CS = 53,
  CHANNEL_TOUCH_IRQ,
#endif
  CHANNEL_CSE7761_RX_DUAL_R3 = 55,
#ifdef SUPLA_THERMOCOUPLE
  CHANNEL_MAX6675_CS = 56,
  CHANNEL_MAX31855_CS,
  CHANNEL_MAX31856_CS,
#endif
  CHANNEL_ADE7953_IRQ = 59,
  CHANNEL_ADE7953_RST,
#ifdef SUPLA_WS2812_STATUS_LED
  CHANNEL_STATUS_LED_WS2812 = 61,
#endif
#ifdef SUPLA_TFT_ILI9341
  CHANNEL_TOUCH_MOSI = 62,
  CHANNEL_TOUCH_SCK,
#endif
#ifdef SUPLA_WTS01
  CHANNEL_WTS01_RX = 0xFE,
  CHANNEL_WTS01_POWER,
#endif
};

#ifdef SUPLA_THERMOCOUPLE
static_assert(CHANNEL_MAX31856_CS <= 0x3F, "Thermocouple GPIO type overlaps channel flags");
#endif

#ifdef SUPLA_ADC
static_assert(CHANNEL_ADC <= 0x3F, "Channel type bits overlap channel flags");
#endif

static_assert(CHANNEL_BL0942_RX <= 0x3F, "Channel type bits overlap channel flags");
#ifdef SUPLA_TFT_ILI9341
static_assert(CHANNEL_TOUCH_SCK <= 0x3F, "Touch GPIO type overlaps channel flags");
#endif
static_assert(CHANNEL_BL0939_RX <= 0x3F, "Channel type bits overlap channel flags");
static_assert(CHANNEL_ADE7953_RST <= 0x3F, "ADE7953 GPIO type overlaps channel flags");
#ifdef SUPLA_TFT_ILI9341
static_assert(CHANNEL_TFT_BL <= 0x3F, "TFT GPIO type overlaps channel flags");
#endif
#ifdef SUPLA_ULTRASONIC
static_assert(CHANNEL_ULTRASONIC_ECHO <= 0x3F, "Channel type bits overlap channel flags");
#endif

constexpr uint8_t CHANNEL_TYPE_MASK = 0x3F;
constexpr uint8_t CHANNEL_FLAG_INVERTED = 0x40;
constexpr uint8_t CHANNEL_FLAG_NO_PULLUP = 0x80;
constexpr uint8_t CHANNEL_STARTUP_MASK = 0xC0;  // In buttonType, not in type.
// 0xE0..0xFF are standalone GPIO roles. Legacy roles with both flags end at 0xDC.
constexpr uint8_t CHANNEL_EXTENDED_TYPE_MIN = 0xE0;

constexpr ChannelType makeChannelType(ChannelType type, uint8_t flags = 0) {
  return static_cast<ChannelType>(static_cast<uint8_t>(type) | flags);
}

constexpr ChannelType channelInverted(ChannelType type) {
  return makeChannelType(type, CHANNEL_FLAG_INVERTED);
}

constexpr ChannelType channelWithoutPullup(ChannelType type) {
  return makeChannelType(type, CHANNEL_FLAG_NO_PULLUP);
}

constexpr ChannelType channelBase(ChannelType type) {
  return type >= CHANNEL_EXTENDED_TYPE_MIN
      ? type : static_cast<ChannelType>(type & CHANNEL_TYPE_MASK);
}

constexpr bool channelIsInverted(ChannelType type) {
  return type < CHANNEL_EXTENDED_TYPE_MIN && (type & CHANNEL_FLAG_INVERTED) != 0;
}

constexpr bool channelUsesPullup(ChannelType type) {
  return type >= CHANNEL_EXTENDED_TYPE_MIN || (type & CHANNEL_FLAG_NO_PULLUP) == 0;
}

constexpr ChannelType CHANNEL_RELAY_INVERTED = channelInverted(CHANNEL_RELAY);
constexpr ChannelType CHANNEL_BUTTON_INVERTED = channelInverted(CHANNEL_BUTTON);
constexpr ChannelType CHANNEL_BUTTON_NOPULLUP = channelWithoutPullup(CHANNEL_BUTTON);
constexpr ChannelType CHANNEL_BUTTON_INVERTED_NOPULLUP = channelWithoutPullup(channelInverted(CHANNEL_BUTTON));
constexpr ChannelType CHANNEL_LED_INVERTED = channelInverted(CHANNEL_LED);
constexpr ChannelType CHANNEL_STATUS_LED_INVERTED = channelInverted(CHANNEL_STATUS_LED);
constexpr ChannelType CHANNEL_HVAC_INVERTED = channelInverted(CHANNEL_HVAC);
constexpr ChannelType CHANNEL_BINARY_SENSOR_INVERTED = channelInverted(CHANNEL_BINARY_SENSOR);
constexpr ChannelType CHANNEL_BINARY_SENSOR_NOPULLUP = channelWithoutPullup(CHANNEL_BINARY_SENSOR);
constexpr ChannelType CHANNEL_BINARY_SENSOR_INVERTED_NOPULLUP = channelWithoutPullup(channelInverted(CHANNEL_BINARY_SENSOR));
static_assert(CHANNEL_BINARY_SENSOR_INVERTED_NOPULLUP < CHANNEL_EXTENDED_TYPE_MIN &&
              channelBase(static_cast<ChannelType>(0xFF)) == 0xFF, "GPIO role ranges overlap");

enum SuplaBase : uint8_t
{
  BASE_NONE = 0xFF,

  BASE_RELAY = 0,
  BASE_BUTTON = 16,
  BASE_ROLLER_SHUTTER = 32,
  BASE_THERMOSTAT = 36,
  BASE_ELECTRICITY_METER = 40,
  BASE_TEMP = 43,
  BASE_TEMP_HUMID = 53,
  BASE_PRESSURE = 63,
  BASE_BINARY_SENSOR = 65,
  BASE_KPOP = 81,
  BASE_SENSOR_COMMON = 97,
  BASE_RGBW = 112
};

enum I2CSensorType : uint8_t
{
  I2C_SENSOR_NONE = 0,
  I2C_SENSOR_BMP180,
  I2C_SENSOR_BMP280,
  I2C_SENSOR_BME280,
  I2C_SENSOR_BH1750,
  I2C_OLED,
  I2C_SENSOR_INA219,
  I2C_SENSOR_AHT10,
  I2C_SENSOR_VL53L0X,
  I2C_SENSOR_SHT3X,
  I2C_SENSOR_LM75,
  I2C_SENSOR_SHT4X,
};

// ===================== STRUKTURY =====================

struct __attribute__((packed)) ChannelConfig {
  int8_t gpio;
  ChannelType type;
  uint8_t group;
  uint8_t buttonType;  // Button settings, or startup mode for output channels.
  uint8_t suplaChannelNumber;
};

struct __attribute__((packed)) I2CSensorConfig {
  I2CSensorType type;
  bool enabled;
  uint8_t suplaChannelNumber;
  uint8_t pressureChannelNumber;
};

struct GpioFunction {
  constexpr GpioFunction(const char *name = nullptr, ChannelType type = CHANNEL_NONE,
               SuplaBase base = BASE_NONE, bool hasNumber = false,
               bool grouped = false, ChannelType uartOwner = CHANNEL_NONE,
               bool hardwareUart = false)
      : name(name), type(type), base(base), hasNumber(hasNumber),
        grouped(grouped), uartOwner(uartOwner), hardwareUart(hardwareUart) {}
  const char *name;
  ChannelType type;
  SuplaBase base;
  bool hasNumber;
  bool grouped;
  ChannelType uartOwner;
  bool hardwareUart;
};

#ifdef ESP8266
#define MAX_CHANNELS    16
#define MAX_I2C_SENSORS 8
#define MAX_RELAY_CHANNELS 8
#define MAX_BUTTON_CHANNELS 8
#define MAX_HVAC_CHANNELS 2
#else
#define MAX_CHANNELS    32
#define MAX_I2C_SENSORS 16
#define MAX_RELAY_CHANNELS 16
#define MAX_BUTTON_CHANNELS 64
#define MAX_HVAC_CHANNELS 4
#endif

constexpr uint8_t MAX_CONTROL_GROUPS = 64;
#ifdef SUPLA_IO_EXPANDER
constexpr uint8_t EXPANDER_OUTPUT_END = 32;
constexpr uint8_t EXPANDER_INPUT_END = 64;
constexpr uint8_t EXPANDER_SENSOR_FIRST = 74;
constexpr uint8_t EXPANDER_HVAC_FIRST = 120;
constexpr uint8_t EXPANDER_PWM_FIRST = 124;
#endif

#endif  // SUPLA_DEVICE_TYPES_H
