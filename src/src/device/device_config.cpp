// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "device_config.h"
#ifdef SUPLA_SDM
#include "../sensor/sdm.h"
#endif
#include "../language/language.h"
#ifdef SUPLA_RF433
#include "../rf/rf433.h"
#endif
#ifdef SUPLA_VIRTUAL_RELAY
#include "virtual_relays.h"
#endif
#ifdef SUPLA_WAKE_ON_LAN
#include "wake_on_lan.h"
#endif
#include "../sensor/i2c_sensor_parameter.h"
#ifdef SUPLA_CALCULATED_SENSORS
#include "../sensor/calculated_sensors.h"
#endif
#ifdef SUPLA_IO_EXPANDER
#include "../io_expander/io_expander.h"
#endif

#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla-common/proto.h>
#include <supla/channels/channel.h>
#ifdef SUPLA_IMPULSE_COUNTER
#include "gpio_board_profiles.h"
#endif
#ifdef SUPLA_DS18B20
#include <supla/sensor/multi_ds_handler_base.h>
#endif
#ifdef SUPLA_ZIGBEE
#include "../zigbee/zigbee_bridge.h"
#endif

// ===================== DEFINICJE GLOBALNE =====================

static const char gpioFunctionsText0[] PROGMEM = S_FN_NONE;
#ifdef SUPLA_IMPULSE_COUNTER
static const char gpioImpulseCounter[] PROGMEM = S_FN_IMPULSE_COUNTER;

bool isImpulseCounterGpio(int gpio) {
#ifdef ARDUINO_ARCH_ESP8266
  if (gpio > 16) return false;
#endif
  for (size_t i = 0; i < gpioListSize; ++i)
    if (getGpioInfo(i).gpio == gpio) return true;
  return false;
}
#endif
#ifdef SUPLA_RF433
static const char gpioRf433Data[] PROGMEM = "RF DATA";
#ifdef ARDUINO_ARCH_ESP8266
static const char gpioRf433Rx[] PROGMEM = "RF Sonoff RX";
static const char gpioRf433Tx[] PROGMEM = "RF Sonoff TX";
#endif
#endif
#ifdef SUPLA_SPI_GPIO
static const char gpioSpiMosi[] PROGMEM = "SPI MOSI";
static const char gpioSpiSck[] PROGMEM = "SPI SCK";
static const char gpioSpiMiso[] PROGMEM = "SPI MISO";
#endif
#ifdef SUPLA_TFT_ILI9341
static const char gpioTftCs[] PROGMEM = "TFT CS";
static const char gpioTftDc[] PROGMEM = "TFT DC";
static const char gpioTftRst[] PROGMEM = "TFT RST";
static const char gpioTftBl[] PROGMEM = "TFT BL";
static const char gpioTouchCs[] PROGMEM = S_TFT_TOUCH_CS;
static const char gpioTouchIrq[] PROGMEM = S_TFT_TOUCH_IRQ;
static const char gpioTouchMosi[] PROGMEM = S_TOUCH " MOSI";
static const char gpioTouchSck[] PROGMEM = S_TOUCH " SCK";
#endif
static const char gpioFunctionsText1[] PROGMEM = S_FN_RELAY;
static const char gpioFunctionsText3[] PROGMEM = S_FN_BUTTON;
static const char gpioFunctionsText36[] PROGMEM = S_FN_BUTTON_LADDER;
static const char gpioFunctionsText7[] PROGMEM = "LED";
static const char gpioFunctionsText39[] PROGMEM = S_FN_STATUS_LED;
#ifdef SUPLA_WS2812_STATUS_LED
static const char gpioStatusLedWs2812[] PROGMEM = S_FN_STATUS_LED " WS2812";
#endif
static const char gpioFunctionsText9[] PROGMEM = "DS18x20";
static const char gpioFunctionsText10[] PROGMEM = "DHT22";
#ifdef SUPLA_SI7021_SONOFF
static const char gpioSi7021Sonoff[] PROGMEM = "Si7021 Sonoff TH";
#endif
static const char gpioFunctionsText11[] PROGMEM = S_FN_HVAC_OUTPUT;
static const char gpioFunctionsText12[] PROGMEM = "PZEM TX 1F";
static const char gpioFunctionsText13[] PROGMEM = "PZEM RX 1F";
static const char gpioFunctionsText40[] PROGMEM = "PZEM TX 3F";
static const char gpioFunctionsText41[] PROGMEM = "PZEM RX 3F";
static const char gpioFunctionsText14[] PROGMEM = "I2C SCL";
static const char gpioFunctionsText15[] PROGMEM = "I2C SDA";
static const char gpioFunctionsText16[] PROGMEM = S_FN_RED;
static const char gpioFunctionsText17[] PROGMEM = S_FN_GREEN;
static const char gpioFunctionsText18[] PROGMEM = S_FN_BLUE;
static const char gpioFunctionsText37[] PROGMEM = S_FN_WARM_WHITE;
static const char gpioFunctionsText38[] PROGMEM = S_FN_COLD_WHITE;
static const char gpioFunctionsText24[] PROGMEM = S_FN_SHUTTER_UP;
static const char gpioFunctionsText25[] PROGMEM = S_FN_SHUTTER_DOWN;
static const char gpioFunctionsText28[] PROGMEM = "Power CF";
#ifdef SUPLA_ADC
static const char gpioFunctionsAdc[] PROGMEM = S_FN_ADC_PIN;
#endif
#ifdef SUPLA_NTC10K
static const char gpioFunctionsNtc10k[] PROGMEM = "NTC 10K";
#endif
static const char gpioFunctionsText29[] PROGMEM = "Power CF1";
static const char gpioFunctionsText30[] PROGMEM = "Power SEL";
static const char gpioFunctionsText31[] PROGMEM = "CSE7766 RX";
#ifdef SUPLA_ULTRASONIC
static const char gpioFunctionsUltrasonicTrig[] PROGMEM = S_FN_ULTRASONIC_TRIG;
static const char gpioFunctionsUltrasonicEcho[] PROGMEM = S_FN_ULTRASONIC_ECHO;
#endif
#ifdef SUPLA_ACS758
static const char gpioFunctionsAcs758Dc[] PROGMEM = "ACS758 DC";
static const char gpioFunctionsAcs758Ac[] PROGMEM = "ACS758 AC RMS";
#endif
#ifdef SUPLA_CSE7761
static const char gpioFunctionsCse7761Tx[] PROGMEM = "CSE7761 TX";
static const char gpioFunctionsCse7761Rx[] PROGMEM = S_FN_CSE7761_RX;
static const char gpioFunctionsCse7761RxDualR3[] PROGMEM = "CSE7761 RX - Sonoff Dual R3";
static const char gpioFunctionsCse7761RxPowCt[] PROGMEM = "CSE7761 RX - Sonoff POWCT";
#endif
#ifdef SUPLA_BL0939
static const char gpioFunctionsBl0939Tx[] PROGMEM = "BL0939 TX";
static const char gpioFunctionsBl0939Rx[] PROGMEM = S_FN_BL0939_RX;
#if defined(ARDUINO_ARCH_ESP8266)
constexpr bool bl0939HardwareUart = false;
#else
constexpr bool bl0939HardwareUart = true;
#endif
#endif
#ifdef SUPLA_BL0942
static const char gpioFunctionsBl0942Tx[] PROGMEM = "BL0942 TX";
static const char gpioFunctionsBl0942Rx[] PROGMEM = "BL0942 RX";
#if defined(ARDUINO_ARCH_ESP8266)
constexpr bool bl0942HardwareUart = false;
#else
constexpr bool bl0942HardwareUart = true;
#endif
#endif
#ifdef SUPLA_ADE7953
static const char gpioFunctionsAde7953Irq[] PROGMEM = "ADE7953 IRQ model";
static const char gpioFunctionsAde7953Rst[] PROGMEM = "ADE7953 RST";
#endif
static const char gpioFunctionsText32[] PROGMEM = S_FN_BINARY_SENSOR;
#ifdef SUPLA_SDM
static const char sdmRx[] PROGMEM = "SDM RX";
static const char sdmTx[] PROGMEM = "SDM TX";
#ifdef ARDUINO_ARCH_ESP8266
constexpr bool sdmHardwareUart = false;
#else
constexpr bool sdmHardwareUart = true;
#endif
#endif
#ifdef SUPLA_PZEM
#if defined(ESP32)
constexpr bool pzemHardwareUart = true;
#else
constexpr bool pzemHardwareUart = false;
#endif
#endif
#ifdef SUPLA_CSE7761
#if defined(ARDUINO_ARCH_ESP8266)
constexpr bool cse7761HardwareUart = false;
#else
constexpr bool cse7761HardwareUart = true;
#endif
#endif
#ifdef SUPLA_THERMOCOUPLE
static const char gpioMax6675[] PROGMEM = "SPI MAX6675 CS (K)";
static const char gpioMax31855[] PROGMEM = "SPI MAX31855 CS";
static const char gpioMax31856[] PROGMEM = "SPI MAX31856 CS (K)";
#endif
#ifdef SUPLA_TM1621
static const char gpioTm1621Cs[] PROGMEM = "TM1621 CS";
static const char gpioTm1621Wr[] PROGMEM = "TM1621 WR";
static const char gpioTm1621Rd[] PROGMEM = "TM1621 RD";
static const char gpioTm1621Dat[] PROGMEM = "TM1621 DAT";
#endif
#ifdef SUPLA_WTS01
static const char gpioWts01Rx[] PROGMEM = "WTS01 RX";
static const char gpioWts01Power[] PROGMEM = "WTS01 Power";
#endif

const GpioFunction gpioFunctions[] PROGMEM = {
    {gpioFunctionsText0, CHANNEL_NONE, BASE_NONE, false, false},
#ifdef SUPLA_IMPULSE_COUNTER
    {gpioImpulseCounter, CHANNEL_IMPULSE_COUNTER, BASE_SENSOR_COMMON, false, false},
#endif
#ifdef SUPLA_TM1621
    {gpioTm1621Cs, CHANNEL_TM1621_CS, BASE_NONE, false, false},
    {gpioTm1621Wr, CHANNEL_TM1621_WR, BASE_NONE, false, false},
    {gpioTm1621Rd, CHANNEL_TM1621_RD, BASE_NONE, false, false},
    {gpioTm1621Dat, CHANNEL_TM1621_DAT, BASE_NONE, false, false},
#endif
#ifdef SUPLA_WTS01
    {gpioWts01Rx, CHANNEL_WTS01_RX, BASE_TEMP, false, false, CHANNEL_WTS01_RX, true},
    {gpioWts01Power, CHANNEL_WTS01_POWER, BASE_NONE, false, false},
#endif
#ifdef SUPLA_SPI_GPIO
    {gpioSpiMosi, CHANNEL_SPI_MOSI, BASE_NONE, false, false},
    {gpioSpiSck, CHANNEL_SPI_SCK, BASE_NONE, false, false},
    {gpioSpiMiso, CHANNEL_SPI_MISO, BASE_NONE, false, false},
#endif
#ifdef SUPLA_RF433
    {gpioRf433Data, CHANNEL_RF433_DATA},
#ifdef ARDUINO_ARCH_ESP8266
    {gpioRf433Rx, CHANNEL_RF433_RX, BASE_NONE, false, false, CHANNEL_RF433_RX, true},
    {gpioRf433Tx, CHANNEL_RF433_TX, BASE_NONE, false, false, CHANNEL_RF433_RX, true},
#endif
#endif
#ifdef SUPLA_THERMOCOUPLE
    {gpioMax6675, CHANNEL_MAX6675_CS, BASE_TEMP, true, false},
    {gpioMax31855, CHANNEL_MAX31855_CS, BASE_TEMP, true, false},
    {gpioMax31856, CHANNEL_MAX31856_CS, BASE_TEMP, true, false},
#endif
#ifdef SUPLA_TFT_ILI9341
    {gpioTftCs, CHANNEL_TFT_CS, BASE_NONE, false, false},
    {gpioTftDc, CHANNEL_TFT_DC, BASE_NONE, false, false},
    {gpioTftRst, CHANNEL_TFT_RST, BASE_NONE, false, false},
    {gpioTftBl, CHANNEL_TFT_BL, BASE_NONE, false, false},
    {gpioTouchCs, CHANNEL_TOUCH_CS, BASE_NONE, false, false},
    {gpioTouchIrq, CHANNEL_TOUCH_IRQ, BASE_NONE, false, false},
    {gpioTouchMosi, CHANNEL_TOUCH_MOSI, BASE_NONE, false, false},
    {gpioTouchSck, CHANNEL_TOUCH_SCK, BASE_NONE, false, false},
#endif

#ifdef SUPLA_RELAY
    {gpioFunctionsText1, CHANNEL_RELAY, BASE_RELAY, true, false},
#endif

#ifdef SUPLA_BUTTON
    {gpioFunctionsText3, CHANNEL_BUTTON, BASE_BUTTON, true, false},
    {gpioFunctionsText36, CHANNEL_BUTTON_RESISTOR_LADDER, BASE_BUTTON, true, false},
#endif

    {gpioFunctionsText7, CHANNEL_LED, BASE_NONE, true, false},
    {gpioFunctionsText39, CHANNEL_STATUS_LED, BASE_NONE, false, false},
#ifdef SUPLA_WS2812_STATUS_LED
    {gpioStatusLedWs2812, CHANNEL_STATUS_LED_WS2812, BASE_NONE, false, false},
#endif

#ifdef SUPLA_DS18B20
    {gpioFunctionsText9, CHANNEL_DS18X20, BASE_TEMP, false, false},
#endif

#ifdef SUPLA_DHT22
    {gpioFunctionsText10, CHANNEL_DHT22, BASE_TEMP_HUMID, true, false},
#endif
#ifdef SUPLA_SI7021_SONOFF
    {gpioSi7021Sonoff, CHANNEL_SI7021_SONOFF, BASE_TEMP_HUMID, true, false},
#endif

#ifdef SUPLA_HVAC
  {gpioFunctionsText11, CHANNEL_HVAC, BASE_THERMOSTAT, true, false},
#endif

#ifdef SUPLA_SDM
    {sdmRx, CHANNEL_SDM_RX, BASE_ELECTRICITY_METER, false, false, CHANNEL_SDM_RX, sdmHardwareUart},
    {sdmTx, CHANNEL_SDM_TX, BASE_NONE, false, false, CHANNEL_SDM_RX, sdmHardwareUart},
#endif
#ifdef SUPLA_PZEM
    {gpioFunctionsText12, CHANNEL_PZEM_TX, BASE_ELECTRICITY_METER, false, true, CHANNEL_PZEM_RX, pzemHardwareUart},
    {gpioFunctionsText13, CHANNEL_PZEM_RX, BASE_ELECTRICITY_METER, false, true, CHANNEL_PZEM_RX, pzemHardwareUart},
    {gpioFunctionsText40, CHANNEL_PZEM_TX_3PHASE, BASE_ELECTRICITY_METER, false, true, CHANNEL_PZEM_RX, pzemHardwareUart},
    {gpioFunctionsText41, CHANNEL_PZEM_RX_3PHASE, BASE_ELECTRICITY_METER, false, true, CHANNEL_PZEM_RX, pzemHardwareUart},
#endif

#ifdef SUPLA_I2C
#ifdef SUPLA_SECOND_I2C
    {gpioFunctionsText14, CHANNEL_I2C_SCL, BASE_NONE, true, false},
    {gpioFunctionsText15, CHANNEL_I2C_SDA, BASE_NONE, true, false},
#else
    {gpioFunctionsText14, CHANNEL_I2C_SCL, BASE_NONE, false, false},
    {gpioFunctionsText15, CHANNEL_I2C_SDA, BASE_NONE, false, false},
#endif
#endif

#ifdef SUPLA_RGBW
    {gpioFunctionsText16, CHANNEL_RGB_R, BASE_RGBW, true, true},
    {gpioFunctionsText17, CHANNEL_RGB_G, BASE_RGBW, true, true},
    {gpioFunctionsText18, CHANNEL_RGB_B, BASE_RGBW, true, true},
    {gpioFunctionsText37, CHANNEL_CCT_WARM, BASE_RGBW, true, true},
    {gpioFunctionsText38, CHANNEL_CCT_COLD, BASE_RGBW, true, true},
#endif

#ifdef SUPLA_ROLLERSHUTTER
    {gpioFunctionsText24, CHANNEL_ROLLER_SHUTTER_MOTOR_UP, BASE_ROLLER_SHUTTER, true, true},
    {gpioFunctionsText25, CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN, BASE_ROLLER_SHUTTER, true, true},
#endif

#ifdef SUPLA_HLW8012
    {gpioFunctionsText28, CHANNEL_POWER_CF, BASE_ELECTRICITY_METER,
     false, true, CHANNEL_NONE, false, CHANNEL_POWER_CF},
    {gpioFunctionsText29, CHANNEL_POWER_CF1, BASE_ELECTRICITY_METER,
     false, true, CHANNEL_NONE, false, CHANNEL_POWER_CF},
    {gpioFunctionsText30, CHANNEL_POWER_SEL, BASE_ELECTRICITY_METER,
     false, true, CHANNEL_NONE, false, CHANNEL_POWER_CF},
#endif

#ifdef SUPLA_CSE7766
    {gpioFunctionsText31, CHANNEL_CSE7766_RX, BASE_ELECTRICITY_METER, false, false, CHANNEL_CSE7766_RX, true},
#endif

#ifdef SUPLA_ACS758
    {gpioFunctionsAcs758Dc, CHANNEL_ACS758_DC, BASE_KPOP, false, false},
    {gpioFunctionsAcs758Ac, CHANNEL_ACS758_AC, BASE_KPOP, false, false},
#endif
#ifdef SUPLA_ADC
    {gpioFunctionsAdc, CHANNEL_ADC, BASE_KPOP, false, false},
#endif
#ifdef SUPLA_NTC10K
    {gpioFunctionsNtc10k, CHANNEL_NTC10K, BASE_TEMP, true, false},
#endif
#ifdef SUPLA_ULTRASONIC
    {gpioFunctionsUltrasonicTrig, CHANNEL_ULTRASONIC_TRIG, BASE_KPOP, false, false},
    {gpioFunctionsUltrasonicEcho, CHANNEL_ULTRASONIC_ECHO, BASE_NONE, false, false},
#endif

#ifdef SUPLA_CSE7761
    {gpioFunctionsCse7761Tx, CHANNEL_CSE7761_TX, BASE_NONE, false, false, CHANNEL_CSE7761_RX, cse7761HardwareUart},
    {gpioFunctionsCse7761Rx, CHANNEL_CSE7761_RX, BASE_ELECTRICITY_METER, false, false, CHANNEL_CSE7761_RX, cse7761HardwareUart},
    {gpioFunctionsCse7761RxDualR3, CHANNEL_CSE7761_RX_DUAL_R3, BASE_ELECTRICITY_METER, false, false, CHANNEL_CSE7761_RX, cse7761HardwareUart},
    {gpioFunctionsCse7761RxPowCt, CHANNEL_CSE7761_RX_POWCT, BASE_ELECTRICITY_METER, false, false, CHANNEL_CSE7761_RX, cse7761HardwareUart},
#endif
#ifdef SUPLA_BL0939
    {gpioFunctionsBl0939Tx, CHANNEL_BL0939_TX, BASE_NONE, false, false, CHANNEL_BL0939_RX, bl0939HardwareUart},
    {gpioFunctionsBl0939Rx, CHANNEL_BL0939_RX, BASE_ELECTRICITY_METER, false, false, CHANNEL_BL0939_RX, bl0939HardwareUart},
#endif
#ifdef SUPLA_BL0942
    {gpioFunctionsBl0942Tx, CHANNEL_BL0942_TX, BASE_NONE, false, false, CHANNEL_BL0942_RX, bl0942HardwareUart},
    {gpioFunctionsBl0942Rx, CHANNEL_BL0942_RX, BASE_ELECTRICITY_METER, true, false, CHANNEL_BL0942_RX, bl0942HardwareUart},
#endif
#ifdef SUPLA_ADE7953
    {gpioFunctionsAde7953Irq, CHANNEL_ADE7953_IRQ, BASE_ELECTRICITY_METER, true, false},
    {gpioFunctionsAde7953Rst, CHANNEL_ADE7953_RST, BASE_NONE, false, false},
#endif

#ifdef SUPLA_LIMIT_SWITCH
    {gpioFunctionsText32, CHANNEL_BINARY_SENSOR, BASE_BINARY_SENSOR, true, false},
#endif
};

const uint8_t gpioFunctionsCount = sizeof(gpioFunctions) / sizeof(gpioFunctions[0]);

// ===================== IMPLEMENTACJA FUNKCJI =====================
bool isSuplaChannelConfigured(uint8_t channelNumber) {
#ifdef SUPLA_ZIGBEE
  if (ZigbeeBridge::isChannelAssigned(channelNumber)) return true;
#endif
  return isLocalSuplaChannelConfigured(channelNumber);
}

uint8_t getReservedChannelSpan(ChannelType type) {
#ifdef SUPLA_SDM
  if (type == CHANNEL_SDM_RX) return Sdm::channelSpan();
#endif
#ifdef SUPLA_BL0939
  if (type == CHANNEL_BL0939_RX) return 2;
#endif
#ifdef SUPLA_ADE7953
  if (type == CHANNEL_ADE7953_IRQ) return 2;
#endif
#ifdef SUPLA_CSE7761
  if (type == CHANNEL_CSE7761_RX ||
      type == CHANNEL_CSE7761_RX_DUAL_R3) return 2;
#endif
#ifdef SUPLA_DS18B20
  return type == CHANNEL_DS18X20 ? MULTI_DS_MAX_DEVICES_COUNT : 1;
#else
  (void)type;
  return 1;
#endif
}

static bool isLocalSuplaChannelConfiguredImpl(uint8_t channelNumber,
                                              const ChannelConfig *excluded,
                                              bool includeExpanders) {
#ifdef SUPLA_RF433
  if (Rf433::isChannelUsed(channelNumber)) return true;
#endif
#ifdef SUPLA_CALCULATED_SENSORS
  if (CalculatedSensors::isChannelUsed(channelNumber)) return true;
#endif
#ifdef SUPLA_VIRTUAL_RELAY
  if (VirtualRelays::isChannelUsed(channelNumber)) return true;
#endif
#ifdef SUPLA_WAKE_ON_LAN
  if (WakeOnLan::isChannelUsed(channelNumber)) return true;
#endif
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (&channel == excluded) continue;
#ifdef SUPLA_ROLLERSHUTTER
    if (excluded && getFunctionByType(excluded->type).base == BASE_ROLLER_SHUTTER &&
        getFunctionByType(channel.type).base == BASE_ROLLER_SHUTTER &&
        channel.group == excluded->group && channel.suplaChannelNumber == excluded->suplaChannelNumber)
      continue;
#endif
    const uint8_t start = channel.suplaChannelNumber;
    const uint16_t end = static_cast<uint16_t>(start) +
                         getReservedChannelSpan(channel.type);
    if (start < SUPLA_CHANNELMAXCOUNT &&
        channelNumber >= start && channelNumber < end)
      return true;
  }
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; ++i) {
    const auto &sensor = config.i2cSensors[i];
    if (!sensor.enabled) continue;
    if (sensor.suplaChannelNumber == channelNumber ||
        (sensor.pressureChannelNumber != 0xFF &&
         sensor.pressureChannelNumber == channelNumber))
      return true;
  }
#ifdef SUPLA_IO_EXPANDER
  if (includeExpanders && Supla::IoExpander::isChannelUsed(channelNumber)) return true;
#else
  (void)includeExpanders;
#endif
  return false;
}

bool isLocalSuplaChannelConfigured(uint8_t channelNumber, const ChannelConfig *excluded) {
  return isLocalSuplaChannelConfiguredImpl(channelNumber, excluded, true);
}

#ifdef SUPLA_IO_EXPANDER
bool isSuplaChannelConfiguredOutsideExpanders(uint8_t channelNumber) {
#ifdef SUPLA_ZIGBEE
  if (ZigbeeBridge::isChannelAssigned(channelNumber)) return true;
#endif
  return isLocalSuplaChannelConfiguredImpl(channelNumber, nullptr, false);
}
#endif

bool isSuplaChannelRangeAvailable(uint8_t first, uint8_t width,
                                  const ChannelConfig *excluded) {
  if (!width || static_cast<uint16_t>(first) + width > SUPLA_CHANNELMAXCOUNT)
    return false;
  for (uint8_t offset = 0; offset < width; ++offset) {
    const uint8_t number = first + offset;
    if (isLocalSuplaChannelConfigured(number, excluded) ||
        Supla::Channel::GetByChannelNumber(number)) return false;
#ifdef SUPLA_ZIGBEE
    if (ZigbeeBridge::isChannelAssigned(number)) return false;
#endif
  }
  return true;
}

namespace {
uint16_t rangeEnd(SuplaBase base) {
  switch (base) {
    case BASE_RELAY: return BASE_BUTTON;
    case BASE_BUTTON: return BASE_ROLLER_SHUTTER;
    case BASE_ROLLER_SHUTTER: return BASE_THERMOSTAT;
    case BASE_THERMOSTAT: return BASE_ELECTRICITY_METER;
    case BASE_ELECTRICITY_METER: return BASE_TEMP;
    case BASE_TEMP: return BASE_TEMP_HUMID;
    case BASE_TEMP_HUMID: return BASE_PRESSURE;
    case BASE_PRESSURE: return BASE_BINARY_SENSOR;
    case BASE_BINARY_SENSOR: return BASE_KPOP;
    case BASE_KPOP: return BASE_SENSOR_COMMON;
    case BASE_SENSOR_COMMON: return BASE_RGBW;
    case BASE_RGBW: return SUPLA_CHANNELMAXCOUNT;
    default: return 0;
  }
}

bool channelsFree(uint16_t first, uint8_t width, uint8_t excluded,
                  uint8_t secondExcluded = 0xFF) {
  for (uint8_t offset = 0; offset < width; ++offset)
    if (first + offset == excluded ||
        first + offset == secondExcluded) return false;
  return isSuplaChannelRangeAvailable(first, width);
}

uint8_t freeInRange(uint16_t begin, uint16_t end, uint8_t width,
                    uint8_t excluded = 0xFF,
                    uint8_t secondExcluded = 0xFF) {
  for (uint16_t candidate = begin; candidate + width <= end; ++candidate)
    if (channelsFree(candidate, width, excluded, secondExcluded)) return candidate;
  return 0xFF;
}
}

uint8_t findFreeSensorChannel(SuplaBase base, uint8_t width,
                              uint8_t excluded, uint8_t secondExcluded) {
  if (!width || !rangeEnd(base) || base < BASE_ELECTRICITY_METER || base >= BASE_RGBW)
    return 0xFF;
#ifdef SUPLA_IO_EXPANDER
  if (base == BASE_BINARY_SENSOR && width == 1 && Supla::IoExpander::hasDevices())
    return findFreeExpanderTemplateChannel(base, nullptr);
  if (base != BASE_BINARY_SENSOR && Supla::IoExpander::hasDevices()) {
    const bool ds = base == BASE_TEMP && width > 1;
    const uint8_t primary = freeInRange(ds ? EXPANDER_INPUT_END : EXPANDER_SENSOR_FIRST,
                                       ds ? EXPANDER_SENSOR_FIRST : SUPLA_CHANNELMAXCOUNT,
                                       width, excluded, secondExcluded);
    if (primary != 0xFF) return primary;
    const uint8_t fallback = freeInRange(0, EXPANDER_INPUT_END, width,
                                        excluded, secondExcluded);
    if (fallback != 0xFF || !ds) return fallback;
    return freeInRange(EXPANDER_SENSOR_FIRST, SUPLA_CHANNELMAXCOUNT, width,
                       excluded, secondExcluded);
  }
#endif
  const uint8_t primary = freeInRange(base, rangeEnd(base), width,
                                      excluded, secondExcluded);
  if (primary != 0xFF) return primary;
#ifdef SUPLA_SDM
  if (base == BASE_ELECTRICITY_METER && width > BASE_TEMP - BASE_ELECTRICITY_METER)
    return freeInRange(base, SUPLA_CHANNELMAXCOUNT, width, excluded, secondExcluded);
#endif
  const uint8_t common = freeInRange(BASE_SENSOR_COMMON, BASE_RGBW, width,
                                      excluded, secondExcluded);
  if (common != 0xFF) return common;
  return base == BASE_TEMP && width > 1 ?
      freeInRange(0, SUPLA_CHANNELMAXCOUNT, width, excluded, secondExcluded) :
      0xFF;
}

uint8_t findLowestFreeSuplaChannel(SuplaBase base) {
  if (base == BASE_NONE) return 0xFF;
#ifdef SUPLA_IO_EXPANDER
  if (base == BASE_ELECTRICITY_METER && Supla::IoExpander::hasDevices())
    return findFreeSensorChannel(base);
#endif
  const uint8_t primary = base >= BASE_TEMP && base < BASE_RGBW ?
      findFreeSensorChannel(base) : freeInRange(base, rangeEnd(base), 1);
  if (primary != 0xFF) return primary;

  bool useCommonPool = false;
#ifdef SUPLA_ROLLERSHUTTER
  if (base == BASE_ROLLER_SHUTTER) useCommonPool = true;
#endif
#ifdef SUPLA_HVAC
  if (base == BASE_THERMOSTAT) useCommonPool = true;
#endif
  if (useCommonPool) {
    const uint8_t common = freeInRange(BASE_SENSOR_COMMON, BASE_RGBW, 1);
    if (common != 0xFF) return common;
  }
#ifdef SUPLA_IO_EXPANDER
  if (Supla::IoExpander::hasDevices())
    return findFreeExpanderTemplateChannel(base, nullptr);
#endif
  return 0xFF;
}

#ifdef SUPLA_IO_EXPANDER
uint8_t findFreeExpanderTemplateChannel(SuplaBase base, const uint8_t *reserved,
                                        const uint8_t *replaceable) {
  uint16_t end = 0;
  switch (base) {
    case BASE_RELAY:
    case BASE_ROLLER_SHUTTER:
    case BASE_RGBW:
    case BASE_THERMOSTAT:
      end = EXPANDER_OUTPUT_END;
      break;
    case BASE_BUTTON:
    case BASE_BINARY_SENSOR:
      end = EXPANDER_INPUT_END;
      break;
    default: return 0xFF;
  }
  const uint16_t first = replaceable ?
      (base == BASE_BUTTON || base == BASE_BINARY_SENSOR ? EXPANDER_OUTPUT_END : 0) :
      Supla::IoExpander::firstUnusedChannel(base);
  const uint8_t width = base == BASE_ROLLER_SHUTTER ? 2 : 1;
  const auto available = [&](uint16_t channel) -> bool {
    if (channel + width > SUPLA_CHANNELMAXCOUNT ||
        (channel < EXPANDER_OUTPUT_END && channel + width > EXPANDER_OUTPUT_END) ||
        (channel < EXPANDER_INPUT_END && channel + width > EXPANDER_INPUT_END)) return false;
    for (uint8_t offset = 0; offset < width; ++offset) {
      const uint16_t number = channel + offset;
      if ((reserved && (reserved[number / 8] & (1u << (number % 8)))) ||
          (!isSuplaChannelRangeAvailable(number, 1) &&
           !(replaceable && (replaceable[number / 8] & (1u << (number % 8)))))) return false;
    }
    return true;
  };
  for (uint16_t channel = first; channel < end; ++channel)
    if (available(channel)) return channel;
  for (uint16_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    if (channel >= EXPANDER_INPUT_END && channel < EXPANDER_SENSOR_FIRST) continue;
    const uint16_t firstAvailable = replaceable ?
        (channel < EXPANDER_OUTPUT_END ? 0 : EXPANDER_OUTPUT_END) :
        Supla::IoExpander::firstUnusedChannel(
            channel < EXPANDER_OUTPUT_END ? BASE_RELAY : BASE_BUTTON);
    if (channel < firstAvailable) continue;
    if (available(channel)) return channel;
  }
  return 0xFF;
}
#endif

uint8_t assignGroupedSuplaChannel(uint8_t group, SuplaBase base,
                                  ChannelType sharedChannel,
                                  const ConfigData *previous, bool *changed,
                                  const ChannelConfig *current) {
  if (sharedChannel != CHANNEL_NONE) {
    uint8_t number = 0xFF;
    const ConfigData *sources[] = {&config, previous};
    for (const auto *source : sources) {
      if (!source || number != 0xFF) break;
      // Older HLW8012 configurations used the last pin's channel.
      for (uint8_t i = source->channelCount; i > 0; --i) {
        const auto &pin = source->channels[i - 1];
        if (pin.suplaChannelNumber >= SUPLA_CHANNELMAXCOUNT ||
            getFunctionByType(pin.type).sharedChannel != sharedChannel)
          continue;
        if (source == &config || !isSuplaChannelConfigured(pin.suplaChannelNumber))
          number = pin.suplaChannelNumber;
        break;
      }
    }
    if (number == 0xFF) return findLowestFreeSuplaChannel(base);
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      auto &pin = config.channels[i];
      if (pin.suplaChannelNumber == number ||
          getFunctionByType(pin.type).sharedChannel != sharedChannel)
        continue;
      pin.suplaChannelNumber = number;
      if (changed) *changed = true;
    }
    return number;
  }

#ifdef SUPLA_IO_EXPANDER
  if (base >= BASE_ELECTRICITY_METER && base < BASE_RGBW &&
      Supla::IoExpander::hasDevices()) {
    if (group) {
      for (uint8_t i = 0; i < config.channelCount; ++i) {
        const auto function = getFunctionByType(config.channels[i].type);
        if (function.name && function.base == base && config.channels[i].group == group)
          return config.channels[i].suplaChannelNumber;
      }
    }
    return findFreeSensorChannel(base);
  }
#endif
  if (base == BASE_NONE || group <= 0)
    return (base == BASE_NONE) ? 0xFF : base;

#ifdef SUPLA_RGBW
  if (base == BASE_RGBW) {
    const uint8_t original = current ? current->suplaChannelNumber : 0xFF;
    uint8_t shared = 0xFF;
    bool conflict = false;
    bool separateDimmer = false;
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto &pin = config.channels[i];
      if (&pin == current || getFunctionByType(pin.type).base != base) continue;
      const bool bothWarm = current && current->type == CHANNEL_CCT_WARM && pin.type == CHANNEL_CCT_WARM;
      if (pin.suplaChannelNumber == original && (pin.group != group || bothWarm)) conflict = true;
      if (pin.group != group) continue;
      if (bothWarm) separateDimmer = true;
      if (shared == 0xFF) shared = pin.suplaChannelNumber;
    }
    if (!separateDimmer && shared != 0xFF && shared != original) return shared;
    if (!conflict && original != 0xFF) return original;
    return findLowestFreeSuplaChannel(base);
  }
#else
  (void)current;
#endif

  uint16_t candidate = static_cast<uint16_t>(base) + group - 1;
#ifdef SUPLA_ROLLERSHUTTER
  if (base == BASE_ROLLER_SHUTTER) {
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto &c = config.channels[i];
      const auto type = c.type;
      if (c.group == group && c.suplaChannelNumber != 0xFF &&
          (type == CHANNEL_ROLLER_SHUTTER_MOTOR_UP || type == CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN)) {
        return c.suplaChannelNumber;
      }
    }
    candidate = static_cast<uint16_t>(base) + 2u * (group - 1);
    if (candidate + 2 > rangeEnd(base) || !isSuplaChannelRangeAvailable(candidate, 2))
      return findLowestFreeSuplaChannel(base);
    return static_cast<uint8_t>(candidate);
  }
#endif
  if (candidate >= rangeEnd(base))
    return findLowestFreeSuplaChannel(base);
#ifdef SUPLA_RF433
  if (Rf433::isChannelUsed(candidate))
    return findLowestFreeSuplaChannel(base);
#endif
#ifdef SUPLA_VIRTUAL_RELAY
  if (VirtualRelays::isChannelUsed(candidate))
    return findLowestFreeSuplaChannel(base);
#endif
#ifdef SUPLA_WAKE_ON_LAN
  if (WakeOnLan::isChannelUsed(candidate))
    return findLowestFreeSuplaChannel(base);
#endif

#ifdef SUPLA_IO_EXPANDER
  if (Supla::IoExpander::isChannelUsed(candidate))
    return findLowestFreeSuplaChannel(base);
#endif

  for (uint8_t i = 0; i < config.channelCount; i++) {
    auto &c = config.channels[i];

    auto f = getFunctionByType(c.type);
    if (!f.name)
      continue;

    const uint16_t end = static_cast<uint16_t>(c.suplaChannelNumber) +
                         getReservedChannelSpan(c.type);
    if (f.base != BASE_NONE && candidate >= c.suplaChannelNumber && candidate < end &&
        !(f.base == base && c.suplaChannelNumber == candidate && c.group == group)) {
      return findLowestFreeSuplaChannel(base);
    }
  }
  return static_cast<uint8_t>(candidate);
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
