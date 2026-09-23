#include "device_config.h"
#include "../sensor/i2c_sensor_parameter.h"
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
#include "../io_expander/io_expander.h"
#endif

#include <supla/storage/config.h>
#include <supla/storage/storage.h>

// ===================== DEFINICJE GLOBALNE =====================

static const char gpioFunctionsText0[] PROGMEM = "None";
static const char gpioFunctionsText1[] PROGMEM = "Relay, active LOW";
static const char gpioFunctionsText2[] PROGMEM = "Relay, active HIGH";
static const char gpioFunctionsText3[] PROGMEM = "Button, active LOW, internal pull-up";
static const char gpioFunctionsText4[] PROGMEM = "Button, active HIGH, internal pull-up";
static const char gpioFunctionsText5[] PROGMEM = "Button, active LOW, no internal pull-up";
static const char gpioFunctionsText6[] PROGMEM = "Button, active HIGH, no internal pull-up";
static const char gpioFunctionsText36[] PROGMEM = "Button, resistor ladder";
static const char gpioFunctionsText7[] PROGMEM = "LED, active LOW";
static const char gpioFunctionsText8[] PROGMEM = "LED, active HIGH";
static const char gpioFunctionsText9[] PROGMEM = "DS18x20";
static const char gpioFunctionsText10[] PROGMEM = "DHT22";
static const char gpioFunctionsText11[] PROGMEM = "HVAC thermostat output";
static const char gpioFunctionsText12[] PROGMEM = "PZEM TX";
static const char gpioFunctionsText13[] PROGMEM = "PZEM RX";
static const char gpioFunctionsText14[] PROGMEM = "I2C SCL";
static const char gpioFunctionsText15[] PROGMEM = "I2C SDA";
static const char gpioFunctionsText16[] PROGMEM = "RGB Red";
static const char gpioFunctionsText17[] PROGMEM = "RGB Green";
static const char gpioFunctionsText18[] PROGMEM = "RGB Blue";
static const char gpioFunctionsText19[] PROGMEM = "RGBW Red";
static const char gpioFunctionsText20[] PROGMEM = "RGBW Green";
static const char gpioFunctionsText21[] PROGMEM = "RGBW Blue";
static const char gpioFunctionsText22[] PROGMEM = "RGBW White";
static const char gpioFunctionsText23[] PROGMEM = "Dimmer";
#ifdef SUPLA_CCT
static const char gpioFunctionsText37[] PROGMEM = "CCT Warm White";
static const char gpioFunctionsText38[] PROGMEM = "CCT Cold White";
#endif
static const char gpioFunctionsText24[] PROGMEM = "Shutter motor up";
static const char gpioFunctionsText25[] PROGMEM = "Shutter motor down";
static const char gpioFunctionsText28[] PROGMEM = "Power CF";
static const char gpioFunctionsText29[] PROGMEM = "Power CF1";
static const char gpioFunctionsText30[] PROGMEM = "Power SEL";
static const char gpioFunctionsText31[] PROGMEM = "CSE7766 RX";
static const char gpioFunctionsText32[] PROGMEM = "Binary sensor, active LOW, internal pull-up";
static const char gpioFunctionsText33[] PROGMEM = "Binary sensor, active HIGH, internal pull-up";
static const char gpioFunctionsText34[] PROGMEM = "Binary sensor, active LOW, no internal pull-up";
static const char gpioFunctionsText35[] PROGMEM = "Binary sensor, active HIGH, no internal pull-up";
const GpioFunction gpioFunctions[] PROGMEM = {
    {gpioFunctionsText0, CHANNEL_NONE, BASE_NONE, false, false},

#ifdef SUPLA_RELAY
    {gpioFunctionsText1, CHANNEL_RELAY, BASE_RELAY, true, false},
    {gpioFunctionsText2, CHANNEL_RELAY_INVERTED, BASE_RELAY, true, false},
#endif

#ifdef SUPLA_BUTTON
    {gpioFunctionsText3, CHANNEL_BUTTON, BASE_BUTTON, true, false},
    {gpioFunctionsText4, CHANNEL_BUTTON_INVERTED, BASE_BUTTON, true, false},
    {gpioFunctionsText5, CHANNEL_BUTTON_NOPULLUP, BASE_BUTTON, true, false},
    {gpioFunctionsText6, CHANNEL_BUTTON_INVERTED_NOPULLUP, BASE_BUTTON, true, false},
    {gpioFunctionsText36, CHANNEL_BUTTON_RESISTOR_LADDER, BASE_BUTTON, true, false},
#endif

    {gpioFunctionsText7, CHANNEL_LED, BASE_LED, true, false},
    {gpioFunctionsText8, CHANNEL_LED_INVERTED, BASE_LED, true, false},

#ifdef SUPLA_DS18B20
    {gpioFunctionsText9, CHANNEL_DS18X20, BASE_DS18X20, false, false},
#endif

#ifdef SUPLA_DHT22
    {gpioFunctionsText10, CHANNEL_DHT22, BASE_TEMP_HUMID, true, false},
#endif

#ifdef SUPLA_HVAC
  {gpioFunctionsText11, CHANNEL_HVAC, BASE_THERMOSTAT, true, false},
#endif

#ifdef SUPLA_PZEM
    {gpioFunctionsText12, CHANNEL_PZEM_TX, BASE_ELECTRICITY_METER, false, true},
    {gpioFunctionsText13, CHANNEL_PZEM_RX, BASE_ELECTRICITY_METER, false, true},
#endif

#ifdef SUPLA_I2C
    {gpioFunctionsText14, CHANNEL_I2C_SCL, BASE_NONE, false, false},
    {gpioFunctionsText15, CHANNEL_I2C_SDA, BASE_NONE, false, false},
#endif

#ifdef SUPLA_RGBW
    {gpioFunctionsText16, CHANNEL_RGB_R, BASE_RGB, true, true},
    {gpioFunctionsText17, CHANNEL_RGB_G, BASE_RGB, true, true},
    {gpioFunctionsText18, CHANNEL_RGB_B, BASE_RGB, true, true},

    {gpioFunctionsText19, CHANNEL_RGBW_R, BASE_RGBW, true, true},
    {gpioFunctionsText20, CHANNEL_RGBW_G, BASE_RGBW, true, true},
    {gpioFunctionsText21, CHANNEL_RGBW_B, BASE_RGBW, true, true},
    {gpioFunctionsText22, CHANNEL_RGBW_W, BASE_RGBW, true, true},

    {gpioFunctionsText23, CHANNEL_DIMMER_W, BASE_DIMMER, true, false},
#endif

#ifdef SUPLA_CCT
    {gpioFunctionsText37, CHANNEL_CCT_WARM, BASE_CCT, true, true},
    {gpioFunctionsText38, CHANNEL_CCT_COLD, BASE_CCT, true, true},
#endif

#ifdef SUPLA_ROLLERSHUTTER
    {gpioFunctionsText24, CHANNEL_ROLLER_SHUTTER_MOTOR_UP, BASE_ROLLER_SHUTTER, true, false},
    {gpioFunctionsText25, CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN, BASE_ROLLER_SHUTTER, true, false},
#endif

#ifdef SUPLA_HLW8012
    {gpioFunctionsText28, CHANNEL_POWER_CF, BASE_ELECTRICITY_METER, false, false},
    {gpioFunctionsText29, CHANNEL_POWER_CF1, BASE_ELECTRICITY_METER, false, false},
    {gpioFunctionsText30, CHANNEL_POWER_SEL, BASE_ELECTRICITY_METER, false, false},
#endif

#ifdef SUPLA_CSE7766
    {gpioFunctionsText31, CHANNEL_CSE7766_RX, BASE_ELECTRICITY_METER, false, false},
#endif

#ifdef SUPLA_LIMIT_SWITCH
    {gpioFunctionsText32, CHANNEL_BINARY_SENSOR, BASE_BINARY_SENSOR, true, false},
    {gpioFunctionsText33, CHANNEL_BINARY_SENSOR_INVERTED, BASE_BINARY_SENSOR, true, false},
    {gpioFunctionsText34, CHANNEL_BINARY_SENSOR_NOPULLUP, BASE_BINARY_SENSOR, true, false},
    {gpioFunctionsText35, CHANNEL_BINARY_SENSOR_INVERTED_NOPULLUP, BASE_BINARY_SENSOR, true, false},
#endif
};

const uint8_t gpioFunctionsCount = sizeof(gpioFunctions) / sizeof(gpioFunctions[0]);

// ===================== IMPLEMENTACJA FUNKCJI =====================
uint8_t findLowestFreeSuplaChannel(SuplaBase base) {
  if (base == BASE_NONE)
    return 0xFF;

  const uint8_t channelCount =
      (base == BASE_TEMP_PRESS || base == BASE_TEMP_HUMID_PRESS) ? 2 : 1;

  for (uint8_t offset = 0; offset < 16; offset++) {
    uint8_t candidate = base + offset;

    bool used = false;
    for (uint8_t channelOffset = 0; channelOffset < channelCount && !used;
         channelOffset++) {
      const uint8_t channelNumber = candidate + channelOffset;
      for (uint8_t i = 0; i < config.channelCount; i++) {
        if (config.channels[i].suplaChannelNumber == channelNumber) {
          used = true;
          break;
        }
      }

      for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
        const auto &sensor = config.i2cSensors[i];
        if (!sensor.enabled)
          continue;

        if (sensor.suplaChannelNumber == channelNumber ||
            ((sensor.type == I2C_SENSOR_BMP180 ||
              sensor.type == I2C_SENSOR_BMP280 ||
              sensor.type == I2C_SENSOR_BME280) &&
             sensor.suplaChannelNumber + 1 == channelNumber)) {
          used = true;
          break;
        }
      }

#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
      if (Supla::IoExpander::isChannelUsed(channelNumber))
        used = true;
#endif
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

#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
  if (Supla::IoExpander::isChannelUsed(candidate))
    return findLowestFreeSuplaChannel(base);
#endif

  for (uint8_t i = 0; i < config.channelCount; i++) {
    auto &c = config.channels[i];

    auto f = getFunctionByType(c.type);
    if (!f.name)
      continue;

    if (f.base == base && c.suplaChannelNumber == candidate && c.group != group) {
      return findLowestFreeSuplaChannel(base);
    }
  }

  return candidate;
}

GpioFunction getGpioFunction(uint8_t index) {
  GpioFunction result{};
  if (index < gpioFunctionsCount) memcpy_P(&result, &gpioFunctions[index], sizeof(result));
  return result;
}

GpioFunction getFunctionByType(ChannelType type) {
  for (uint8_t i = 0; i < gpioFunctionsCount; ++i) {
    const auto f = getGpioFunction(i);
    if (f.type == type)
      return f;
  }
  return {};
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
