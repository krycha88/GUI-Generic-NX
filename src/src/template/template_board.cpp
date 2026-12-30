// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "../language/language.h"

#include "template_board.h"
#ifdef SUPLA_ADC_INPUT
#include "../sensor/AdcPin.h"
#endif

#include "../device/device_config.h"
#ifdef SUPLA_RF433
#include "../rf/rf433.h"
#endif
#include "../display/tm1621.h"
#include "../sensor/wts01.h"
#include "../device/gpio_board_profiles.h"
#include "../device/storage.h"
#include "../sensor/i2c_sensor_parameter.h"
#ifdef SUPLA_TFT_ILI9341
#include "../display/tft_ili9341.h"
#endif
#include "../html/web_message.h"
#include "../network/lan_config.h"
#include "../io_expander/io_expander.h"

#include <Arduino.h>
#include <memory>
#include <new>
#include <SuplaDevice.h>
#include <supla/log_wrapper.h>

#include <supla/device/register_device.h>

namespace Supla {
namespace Html {
namespace {
#ifdef SUPLA_I2C_SENSOR_UI
const char *i2cTemplateName(I2CSensorType type) {
  switch (type) {
#ifdef SUPLA_LM75
    case I2C_SENSOR_LM75: return "LM75";
#endif
#ifdef SUPLA_TMP102
    case I2C_SENSOR_TMP102: return "TMP102";
#endif
#ifdef SUPLA_VL53L0X
    case I2C_SENSOR_VL53L0X: return "VL53L0X";
#endif
#ifdef SUPLA_BMP280
    case I2C_SENSOR_BMP280: return "BMP280";
#endif
#ifdef SUPLA_BMP180
    case I2C_SENSOR_BMP180: return "BMP180";
#endif
#ifdef SUPLA_BME280
    case I2C_SENSOR_BME280: return "BME280";
#endif
#ifdef SUPLA_SHT4X
    case I2C_SENSOR_SHT4X: return "SHT4X";
#endif
#ifdef SUPLA_SHT3X
    case I2C_SENSOR_SHT3X: return "SHT3X";
#endif
#ifdef SUPLA_AHT10
    case I2C_SENSOR_AHT10: return "AHT10";
#endif
#ifdef SUPLA_BH1750
    case I2C_SENSOR_BH1750: return "BH1750";
#endif
#ifdef SUPLA_INA219
    case I2C_SENSOR_INA219: return "INA219";
#endif
#ifdef SUPLA_OLED
    case I2C_OLED: return "OLED";
#endif
    default: return nullptr;
  }
}
#endif

const char *templateValue(const char *board, const char *key) {
  const size_t length = strlen(key);
  for (const char *field = strstr(board, key); field; field = strstr(field + length, key)) {
    const char *colon = field + length;
    colon += strspn(colon, " \t\r\n");
    if (*colon == ':') {
      const char *value = colon + 1;
      return value + strspn(value, " \t\r\n");
    }
  }
  return nullptr;
}

bool parseI2cSensors(const char *board, I2CSensorConfig *sensors,
                     uint8_t &count, bool &present) {
  const char *cursor = templateValue(board, "\"I2C_SENSORS\"");
  present = cursor != nullptr;
  count = 0;
  if (!present) return true;
  const auto consume = [&cursor](char token) {
    cursor += strspn(cursor, " \t\r\n");
    if (*cursor != token) return false;
    ++cursor;
    return true;
  };
#ifdef SUPLA_I2C_SENSOR_UI
  const auto number = [&cursor](uint8_t &value) {
    cursor += strspn(cursor, " \t\r\n");
    if (*cursor < '0' || *cursor > '9') return false;
    char *end = nullptr;
    const long parsed = strtol(cursor, &end, 10);
    if (parsed < 0 || parsed > 255) return false;
    value = parsed;
    cursor = end;
    return true;
  };
#else
  (void)sensors;
#endif
  if (!consume('[')) return false;
  cursor += strspn(cursor, " \t\r\n");
  if (*cursor == ']') return true;
#ifdef SUPLA_I2C_SENSOR_UI
  for (uint8_t index = 0; index < MAX_I2C_SENSORS; ++index) {
    if (!consume('[') || !consume('"')) return false;
    const I2CSensorDesc *desc = nullptr;
    for (uint8_t i = 0; i < i2cSensorListCount; ++i) {
      const char *name = i2cTemplateName(i2cSensorList[i].type);
      if (name && strncmp(cursor, name, strlen(name)) == 0 &&
          cursor[strlen(name)] == '"') {
        desc = &i2cSensorList[i];
        cursor += strlen(name) + 1;
        break;
      }
    }
    if (!desc) return false;
    uint8_t enabled = 0;
    auto &sensor = sensors[count];
    sensor = {desc->type, false, 0, 0xFF, 0xFF};
    if (!consume(',') || !number(enabled) || enabled > 1 ||
        !consume(',') || !number(sensor.suplaChannelNumber)) return false;
    sensor.enabled = enabled;
    if (desc->secondaryBase != BASE_NONE &&
        (!consume(',') || !number(sensor.pressureChannelNumber))) return false;
    if ((desc->base == BASE_NONE ? sensor.suplaChannelNumber != 0xFF :
         sensor.suplaChannelNumber >= SUPLA_CHANNELMAXCOUNT) ||
        (desc->secondaryBase != BASE_NONE &&
         (sensor.pressureChannelNumber >= SUPLA_CHANNELMAXCOUNT ||
          sensor.pressureChannelNumber == sensor.suplaChannelNumber))) return false;
    I2CSensorLocation target = {};
    if (consume(',')) {
      if (desc->type == I2C_OLED || !number(target.bus) || !consume(',') ||
          !number(target.address)) return false;
      sensor.slot = desc->slotFor(target);
      if (!sensor.slot) return false;
    }
    for (uint8_t i = 0; i < count; ++i) {
      const auto &other = sensors[i];
      if (other.type == sensor.type && (!other.slot || !sensor.slot || other.slot == sensor.slot))
        return false;
      if (sensor.enabled && other.enabled && sensor.slot && other.slot &&
          getI2CSensorLocation(other) == target) return false;
    }
    if (!consume(']')) return false;
    ++count;
    cursor += strspn(cursor, " \t\r\n");
    if (*cursor == ']') return true;
    if (!consume(',')) return false;
  }
#endif
  return false;
}

#ifdef SUPLA_BUTTON
struct TemplateButtonConfig {
  uint8_t gpio;
  uint8_t function;
};

const char *const templateButtonFunctionCodes[] = {
    "lighting", "hvac_minus", "hvac_plus", "hvac_mode", "roller_up",
    "roller_down", "panel_minus", "panel_plus", "panel_ok",
#ifdef SUPLA_STAIRCASE_BUTTON
    "staircase",
#endif
};

bool parseButtonConfigs(const char *board, TemplateButtonConfig *buttons,
                        uint8_t &count) {
  const char *cursor = templateValue(board, "\"BUTTONS\"");
  count = 0;
  if (!cursor) return true;
  if (*cursor++ != '[') return false;
  while (count < MAX_CHANNELS) {
    cursor += strspn(cursor, " \t\r\n");
    if (*cursor == ']') return true;
    unsigned gpio = 0;
    char function[20] = {};
    int consumed = 0;
    if (sscanf(cursor,
               " { \"gpio\" : %u , \"button_function\" : \"%19[^\"]\" } %n",
               &gpio, function, &consumed) != 2 || gpio > 255 || !consumed)
      return false;
    auto &button = buttons[count];
    button.gpio = static_cast<uint8_t>(gpio);
    button.function = 0xFF;
    for (uint8_t i = 0; i < sizeof(templateButtonFunctionCodes) / sizeof(templateButtonFunctionCodes[0]); ++i)
      if (!strcmp(function, templateButtonFunctionCodes[i])) button.function = i;
    if (!isButtonFunctionValid(button.function)) return false;
    for (uint8_t i = 0; i < count; ++i)
      if (buttons[i].gpio == button.gpio) return false;
    ++count;
    cursor += consumed;
    cursor += strspn(cursor, " \t\r\n");
    if (*cursor == ']') return true;
    if (*cursor++ != ',') return false;
  }
  return false;
}
#endif

#if defined(CONFIG_IDF_TARGET_ESP32C3) || defined(ARDUINO_ESP32C3_DEV)
constexpr uint8_t kGpioSlots = 22;
#elif defined(CONFIG_IDF_TARGET_ESP32C5) || defined(ARDUINO_ESP32C5_DEV)
constexpr uint8_t kGpioSlots = 29;
#elif defined(CONFIG_IDF_TARGET_ESP32C6) || defined(ARDUINO_ESP32C6_DEV)
constexpr uint8_t kGpioSlots = 31;
#elif defined(CONFIG_IDF_TARGET_ESP32S3) || defined(ARDUINO_ESP32S3_DEV)
constexpr uint8_t kGpioSlots = 38;
#elif defined(CONFIG_IDF_TARGET_ESP32S2) || defined(ARDUINO_ESP32S2_DEV) || defined(ARDUINO_ARCH_ESP32)
constexpr uint8_t kGpioSlots = 36;
#else
constexpr uint8_t kGpioSlots = 14;
#endif

#ifdef SUPLA_NTC10K
uint8_t ntcTemplateGroup(int id) {
  return id >= NewTemperatureAnalog && id < NewTemperatureAnalog + Adc::ntcGroups
             ? id - NewTemperatureAnalog + 1 : 0;
}
#endif

void sendTemplateName(Supla::WebSender *sender) {
  sender->send("{\"NAME\":\"");
  const char *name = Supla::RegisterDevice::getName();
  for (; *name; ++name) {
    switch (*name) {
      case '\\': sender->send("\\\\"); break;
      case '"': sender->send("\\\""); break;
      case '\n': sender->send("\\n"); break;
      case '\r': sender->send("\\r"); break;
      case '\t': sender->send("\\t"); break;
      default: {
        char value[2] = {*name, '\0'};
        sender->send(value);
      }
    }
  }
  sender->send("\",\"GPIO\":[");
}

bool readTemplateString(const char *&cursor, size_t capacity, char *out = nullptr,
                        bool allowWhitespaceEscapes = false) {
  cursor += strspn(cursor, " \t\r\n");
  if (*cursor++ != '"') return false;
  for (; *cursor && *cursor != '"'; ++cursor) {
    if (--capacity == 0 || static_cast<unsigned char>(*cursor) < 32) return false;
    char ch = *cursor;
    if (ch == '\\') {
      ch = *++cursor;
      if (allowWhitespaceEscapes && ch == 'n') ch = '\n';
      else if (allowWhitespaceEscapes && ch == 'r') ch = '\r';
      else if (allowWhitespaceEscapes && ch == 't') ch = '\t';
      else if (ch != '"' && ch != '\\' && ch != '/') return false;
    }
    if (out) *out++ = ch;
  }
  if (*cursor != '"') return false;
  if (out) *out = 0;
  ++cursor;
  return true;
}

void importTemplateName(const char *board) {
  const char *name = templateValue(board, "\"NAME\"");
  char deviceName[SUPLA_DEVICE_NAME_MAXSIZE] = {};
  if (!name || !readTemplateString(name, sizeof(deviceName), deviceName, true) || !deviceName[0])
    return;

  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg && cfg->setDeviceName(deviceName)) {
    SuplaDevice.setName(deviceName);
    cfg->saveWithDelay(1000);
  }
}

struct TemplateConnection {
  const char *ssid = nullptr;
  const char *password = nullptr;
  const char *server = nullptr;
  const char *email = nullptr;

  bool read(const char *board, char *filtered);
  bool readSection(const char *&cursor, bool wifi);
  bool save() const;
};

bool TemplateConnection::read(const char *board, char *filtered) {
  bool wifiSeen = false, suplaSeen = false;
  int depth = 0;
  const char *start = board;
  char *out = filtered;
  for (const char *p = board; *p;) {
    if (*p != '"') {
      if (*p == '{' || *p == '[') ++depth;
      if (*p == '}' || *p == ']') --depth;
      ++p;
      continue;
    }
    const char *key = p++;
    for (; *p && *p != '"'; ++p)
      if (*p == '\\' && p[1]) ++p;
    if (!*p) return false;
    ++p;
    if (depth != 1) continue;
    const bool wifi = !strncmp(key, "\"WIFI\"", 6);
    if (!wifi && strncmp(key, "\"SUPLA\"", 7)) continue;
    p += strspn(p, " \t\r\n");
    if (*p != ':') continue;
    ++p;
    bool &seen = wifi ? wifiSeen : suplaSeen;
    if (seen || !readSection(p, wifi)) return false;
    seen = true;
    p += strspn(p, " \t\r\n");
    if (*p != ',' && *p != '}') return false;
    if (out) {
      memcpy(out, start, key - start);
      out += key - start;
      if (*p == ',') {
        ++p;
      } else {
        for (; out > filtered && strchr(" \t\r\n", out[-1]); --out) {}
        if (out > filtered && out[-1] == ',') --out;
      }
      start = p;
    }
  }
  if (out) memcpy(out, start, strlen(start) + 1);
  return true;
}

bool TemplateConnection::readSection(const char *&cursor, bool wifi) {
  auto take = [&](char ch) {
    cursor += strspn(cursor, " \t\r\n");
    if (*cursor != ch) return false;
    ++cursor;
    return true;
  };
  auto readField = [&](const char *&field, size_t capacity) {
    if (field) return false;
    field = cursor;
    return readTemplateString(cursor, capacity);
  };
  if (!take('{')) return false;
  if (take('}')) return true;
  for (;;) {
    char key[9];
    if (!readTemplateString(cursor, sizeof(key), key) || !take(':')) return false;
    bool valid;
    if (wifi && !strcmp(key, "SSID")) valid = readField(ssid, MAX_SSID_SIZE);
    else if (wifi && !strcmp(key, "PASSWORD")) valid = readField(password, MAX_WIFI_PASSWORD_SIZE);
    else if (!wifi && !strcmp(key, "SERVER")) valid = readField(server, SUPLA_SERVER_NAME_MAXSIZE);
    else if (!wifi && !strcmp(key, "EMAIL")) valid = readField(email, SUPLA_EMAIL_MAXSIZE);
    else return false;
    if (!valid) return false;
    if (take('}')) return true;
    if (!take(',')) return false;
  }
}

bool TemplateConnection::save() const {
  if (!ssid && !password && !server && !email) return true;
  auto cfg = Supla::Storage::ConfigInstance();
  bool changed = false;
  auto update = [&](const char *cursor, bool (Supla::Config::*get)(char *),
                    bool (Supla::Config::*set)(const char *)) {
    if (!cursor) return true;
    char value[SUPLA_EMAIL_MAXSIZE];
    char current[SUPLA_EMAIL_MAXSIZE] = {};
    if (!readTemplateString(cursor, sizeof(value), value)) return false;
    if (!value[0] || ((cfg->*get)(current) && !strcmp(value, current))) return true;
    if (!(cfg->*set)(value)) return false;
    changed = true;
    return true;
  };
  if (!cfg ||
      !update(ssid, &Config::getWiFiSSID, &Config::setWiFiSSID) ||
      !update(password, &Config::getWiFiPassword, &Config::setWiFiPassword) ||
      !update(server, &Config::getSuplaServer, &Config::setSuplaServer) ||
      !update(email, &Config::getEmail, &Config::setEmail)) {
    WebMessage::error(PSTR(S_SAVE_FAILED));
    return false;
  }
  if (changed) {
    cfg->saveWithDelay(1000);
    WebMessage::requireRestart();
  }
  return true;
}

}  // namespace

uint8_t TemplateParameter::getGPIO(uint8_t gpio) {
  if (gpio >= kGpioSlots)
    return 0xFF;

#ifdef ARDUINO_ARCH_ESP8266
  if (gpio == 6 || gpio == 7)
    gpio = gpio + 3;
  else if (gpio >= 8)
    gpio = gpio + 4;
#elif defined(CONFIG_IDF_TARGET_ESP32C3) || defined(ARDUINO_ESP32C3_DEV) || \
      defined(CONFIG_IDF_TARGET_ESP32C5) || defined(ARDUINO_ESP32C5_DEV) || \
      defined(CONFIG_IDF_TARGET_ESP32C6) || defined(ARDUINO_ESP32C6_DEV)
  return gpio;
#elif defined(CONFIG_IDF_TARGET_ESP32S2) || defined(ARDUINO_ESP32S2_DEV) || \
      defined(CONFIG_IDF_TARGET_ESP32S3) || defined(ARDUINO_ESP32S3_DEV)
  if (gpio >= 22)
    gpio = gpio + 11;
#elif defined(CONFIG_IDF_TARGET_ESP32) || defined(ARDUINO_ARCH_ESP32)
  if (gpio == 6 || gpio == 7)
    gpio = gpio + 3;
  else if (gpio >= 8 && gpio <= 23)
    gpio = gpio + 4;
  else if (gpio == 24)
    gpio = 6;
  else if (gpio == 25)
    gpio = 7;
  else if (gpio == 26)
    gpio = 8;
  else if (gpio == 27)
    gpio = 11;
  else if (gpio >= 28)
    gpio = gpio + 4;
#endif

  return gpio;
}

GpioFunction TemplateParameter::mapTemplateToFunction(int id, uint8_t &flags) {
  flags = 0;
#ifdef SUPLA_NTC10K
  if (ntcTemplateGroup(id)) return getFunctionByType(CHANNEL_NTC10K);
#endif
#ifdef SUPLA_IMPULSE_COUNTER
  if (id >= NewCounter1 && id < NewCounter1 + 4)
    return getFunctionByType(CHANNEL_IMPULSE_COUNTER);
  if (id >= NewCounter1n && id < NewCounter1n + 4) {
    flags = CHANNEL_FLAG_NO_PULLUP;
    return getFunctionByType(CHANNEL_IMPULSE_COUNTER);
  }
#endif
#ifdef SUPLA_THERMOCOUPLE
  if (id >= NewMax31855Cs && id < NewMax31855Cs + 32)
    return getFunctionByType(CHANNEL_MAX31855_CS);
  if (id == NewMax31855Clk) return getFunctionByType(CHANNEL_SPI_SCK);
  if (id == NewMax31855Do) return getFunctionByType(CHANNEL_SPI_MISO);
  if (id >= SuplaMax6675Cs && id < SuplaMax6675Cs + 64)
    return getFunctionByType(CHANNEL_MAX6675_CS);
  if (id >= SuplaMax31855Cs && id < SuplaMax31855Cs + 64)
    return getFunctionByType(CHANNEL_MAX31855_CS);
  if (id >= SuplaMax31856Cs && id < SuplaMax31856Cs + 64)
    return getFunctionByType(CHANNEL_MAX31856_CS);
#endif
#ifdef SUPLA_BL0942
  if (id >= NewBL0942Rx && id < NewBL0942Rx + 8)
    return getFunctionByType(CHANNEL_BL0942_RX);
#endif
#ifdef SUPLA_ADE7953
  if (id >= NewADE7953_IRQ && id < NewADE7953_IRQ + 6)
    return getFunctionByType(CHANNEL_ADE7953_IRQ);
#endif
  switch (id) {
#ifdef SUPLA_RF433
    case SuplaRf433Data: return getFunctionByType(CHANNEL_RF433_DATA);
    case SuplaRf433Rx: return getFunctionByType(CHANNEL_RF433_RX);
    case SuplaRf433Tx: return getFunctionByType(CHANNEL_RF433_TX);
#endif
#ifdef SUPLA_TM1621
    case NewTm1621Cs: return getFunctionByType(CHANNEL_TM1621_CS);
    case NewTm1621Wr: return getFunctionByType(CHANNEL_TM1621_WR);
    case NewTm1621Rd: return getFunctionByType(CHANNEL_TM1621_RD);
    case NewTm1621Dat: return getFunctionByType(CHANNEL_TM1621_DAT);
#endif
#ifdef SUPLA_WTS01
    case SuplaWts01Rx: return getFunctionByType(CHANNEL_WTS01_RX);
    case SuplaWts01Power: return getFunctionByType(CHANNEL_WTS01_POWER);
#endif
#ifdef SUPLA_SPI_GPIO
    case SuplaSpiMosi: return getFunctionByType(CHANNEL_SPI_MOSI);
    case SuplaSpiSck: return getFunctionByType(CHANNEL_SPI_SCK);
    case SuplaSpiMiso: return getFunctionByType(CHANNEL_SPI_MISO);
#endif
#ifdef SUPLA_TFT_ILI9341
    case SuplaTftCs: return getFunctionByType(CHANNEL_TFT_CS);
    case SuplaTftDc: return getFunctionByType(CHANNEL_TFT_DC);
    case SuplaTftRst: return getFunctionByType(CHANNEL_TFT_RST);
    case SuplaTftBl: return getFunctionByType(CHANNEL_TFT_BL);
    case SuplaTouchCs: return getFunctionByType(CHANNEL_TOUCH_CS);
    case SuplaTouchIrq: return getFunctionByType(CHANNEL_TOUCH_IRQ);
    case SuplaTouchMosi: return getFunctionByType(CHANNEL_TOUCH_MOSI);
    case SuplaTouchSck: return getFunctionByType(CHANNEL_TOUCH_SCK);
#endif
    case NewRelay1:
    case NewRelay2:
    case NewRelay3:
    case NewRelay4:
    case NewRelay5:
    case NewRelay6:
    case NewRelay7:
    case NewRelay8:
      flags = CHANNEL_FLAG_INVERTED;
      return getFunctionByType(CHANNEL_RELAY);

    case NewRelay1i:
    case NewRelay2i:
    case NewRelay3i:
    case NewRelay4i:
    case NewRelay5i:
    case NewRelay6i:
    case NewRelay7i:
    case NewRelay8i:
      return getFunctionByType(CHANNEL_RELAY);

    case NewButton1:
    case NewButton2:
    case NewButton3:
    case NewButton4:
    case NewButton5:
    case NewButton6:
    case NewButton7:
    case NewButton8:
    case NewSwitch1:
    case NewSwitch2:
    case NewSwitch3:
    case NewSwitch4:
    case NewSwitch5:
    case NewSwitch6:
    case NewSwitch7:
    case NewSwitch8:
      return getFunctionByType(CHANNEL_BUTTON);

    case NewButton1n:
    case NewButton2n:
    case NewButton3n:
    case NewButton4n:
    case NewSwitch1n:
    case NewSwitch2n:
    case NewSwitch3n:
    case NewSwitch4n:
    case NewSwitch5n:
    case NewSwitch6n:
    case NewSwitch7n:
      flags = CHANNEL_FLAG_NO_PULLUP;
      return getFunctionByType(CHANNEL_BUTTON);

    case NewButton1i:
    case NewButton2i:
    case NewButton3i:
    case NewButton4i:
      flags = CHANNEL_FLAG_INVERTED;
      return getFunctionByType(CHANNEL_BUTTON);

    case NewButton1in:
    case NewButton2in:
    case NewButton3in:
    case NewButton4in:
      flags = CHANNEL_FLAG_INVERTED | CHANNEL_FLAG_NO_PULLUP;
      return getFunctionByType(CHANNEL_BUTTON);

    case NewLed1:
    case NewLed2:
    case NewLed3:
    case NewLed4:
      return getFunctionByType(CHANNEL_LED);

    case NewLedLink:
      return getFunctionByType(CHANNEL_STATUS_LED);

    case NewLed1i:
    case NewLed2i:
    case NewLed3i:
    case NewLed4i:
      flags = CHANNEL_FLAG_INVERTED;
      return getFunctionByType(CHANNEL_LED);

    case NewLedLinki:
      flags = CHANNEL_FLAG_INVERTED;
      return getFunctionByType(CHANNEL_STATUS_LED);

    case NewDS18x20:
      return getFunctionByType(CHANNEL_DS18X20);

    case NewSI7021:
#ifdef SUPLA_SI7021_SONOFF
      return getFunctionByType(CHANNEL_SI7021_SONOFF);
#endif
    case NewAM2301:
      return getFunctionByType(CHANNEL_DHT22);

    case NewI2CSCL:
#ifdef SUPLA_SECOND_I2C
    case NewI2CSCL2:
#endif
      return getFunctionByType(CHANNEL_I2C_SCL);

    case NewI2CSDA:
#ifdef SUPLA_SECOND_I2C
    case NewI2CSDA2:
#endif
      return getFunctionByType(CHANNEL_I2C_SDA);

    case NewHLW8012CF:
    case NewBL0937CF:
      return getFunctionByType(CHANNEL_POWER_CF);

    case NewHLWBLCF1:
      return getFunctionByType(CHANNEL_POWER_CF1);

    case NewHLWBLSELi:
      return getFunctionByType(CHANNEL_POWER_SEL);

    case NewCSE7766Rx:
      return getFunctionByType(CHANNEL_CSE7766_RX);

#ifdef SUPLA_CSE7761
    case NewCSE7761Tx:
      return getFunctionByType(CHANNEL_CSE7761_TX);
    case NewCSE7761Rx:
      return getFunctionByType(CHANNEL_CSE7761_RX);
    case NewCSE7761RxPowCt:
      return getFunctionByType(CHANNEL_CSE7761_RX_POWCT);
    case SuplaCse7761RxDualR3:
      return getFunctionByType(CHANNEL_CSE7761_RX_DUAL_R3);
#endif
#ifdef SUPLA_BL0939
    case NewBL0939Tx:
      return getFunctionByType(CHANNEL_BL0939_TX);
    case NewBL0939Rx:
      return getFunctionByType(CHANNEL_BL0939_RX);
#endif
#ifdef SUPLA_ADE7953
    case NewADE7953_RST:
      return getFunctionByType(CHANNEL_ADE7953_RST);
#endif

    case NewPZEM0XXTx:
      return getFunctionByType(CHANNEL_PZEM_TX);
    case NewPZEM004Rx:
      return getFunctionByType(CHANNEL_PZEM_RX);

#ifdef SUPLA_RGBW
    case NewPWM1:
      return getFunctionByType(CHANNEL_CCT_WARM);
    case NewPWM2:
      return getFunctionByType(CHANNEL_CCT_COLD);
#endif

    case NewButtonResistorLadder:
      return getFunctionByType(CHANNEL_BUTTON_RESISTOR_LADDER);
#ifdef SUPLA_ADC
    case NewAdcPin:
      return getFunctionByType(CHANNEL_ADC);
#endif
  }

  return {};
}

int TemplateParameter::mapFunctionToTemplate(const ChannelConfig &channel) {
  const uint8_t group = channel.group ? channel.group : 1;
  const ::ChannelType type = channel.type;
  const bool inverted = channel.isInverted();
#ifdef SUPLA_THERMOCOUPLE
  if (type == CHANNEL_SPI_SCK || type == CHANNEL_SPI_MISO) {
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto owner = config.channels[i].type;
      if (owner == CHANNEL_MAX6675_CS || owner == CHANNEL_MAX31855_CS)
        return type == CHANNEL_SPI_SCK ? NewMax31855Clk : NewMax31855Do;
    }
  }
#endif
  switch (type) {
#ifdef SUPLA_RF433
    case CHANNEL_RF433_DATA: return SuplaRf433Data;
    case CHANNEL_RF433_RX: return SuplaRf433Rx;
    case CHANNEL_RF433_TX: return SuplaRf433Tx;
#endif
#ifdef SUPLA_TM1621
    case CHANNEL_TM1621_CS: return NewTm1621Cs;
    case CHANNEL_TM1621_WR: return NewTm1621Wr;
    case CHANNEL_TM1621_RD: return NewTm1621Rd;
    case CHANNEL_TM1621_DAT: return NewTm1621Dat;
#endif
#ifdef SUPLA_WTS01
    case CHANNEL_WTS01_RX: return SuplaWts01Rx;
    case CHANNEL_WTS01_POWER: return SuplaWts01Power;
#endif
#ifdef SUPLA_THERMOCOUPLE
    case CHANNEL_MAX6675_CS: return group <= 64 ? SuplaMax6675Cs + group - 1 : NewNone;
    case CHANNEL_MAX31855_CS:
      if (group <= 32) return NewMax31855Cs + group - 1;
      return group <= 64 ? SuplaMax31855Cs + group - 1 : NewNone;
    case CHANNEL_MAX31856_CS: return group <= 64 ? SuplaMax31856Cs + group - 1 : NewNone;
#endif
#ifdef SUPLA_SPI_GPIO
    case CHANNEL_SPI_MOSI: return SuplaSpiMosi;
    case CHANNEL_SPI_SCK: return SuplaSpiSck;
    case CHANNEL_SPI_MISO: return SuplaSpiMiso;
#endif
#ifdef SUPLA_TFT_ILI9341
    case CHANNEL_TFT_CS: return SuplaTftCs;
    case CHANNEL_TFT_DC: return SuplaTftDc;
    case CHANNEL_TFT_RST: return SuplaTftRst;
    case CHANNEL_TFT_BL: return SuplaTftBl;
    case CHANNEL_TOUCH_CS: return SuplaTouchCs;
    case CHANNEL_TOUCH_IRQ: return SuplaTouchIrq;
    case CHANNEL_TOUCH_MOSI: return SuplaTouchMosi;
    case CHANNEL_TOUCH_SCK: return SuplaTouchSck;
#endif
    case CHANNEL_RELAY:
      return group <= 8 ? (inverted ? NewRelay1 : NewRelay1i) + group - 1 : NewNone;
#ifdef SUPLA_IMPULSE_COUNTER
    case CHANNEL_IMPULSE_COUNTER:
      if (group > 4 || inverted) return NewNone;
      return (channel.usesPullup() ? NewCounter1 : NewCounter1n) + group - 1;
#endif
    case CHANNEL_BUTTON:
      if (!inverted && channel.usesPullup())
        return group <= 8 ? NewButton1 + group - 1 : NewNone;
      if (group > 4)
        return NewNone;
      if (!inverted)
        return NewButton1n + group - 1;
      return (channel.usesPullup() ? NewButton1i : NewButton1in) + group - 1;
    case CHANNEL_LED:
      return group <= 4 ? (inverted ? NewLed1i : NewLed1) + group - 1 : NewNone;
    case CHANNEL_STATUS_LED:
      return inverted ? NewLedLinki : NewLedLink;
    case CHANNEL_DS18X20:
      return NewDS18x20;
    case CHANNEL_DHT22:
      return NewAM2301;
#ifdef SUPLA_SI7021_SONOFF
    case CHANNEL_SI7021_SONOFF:
      return NewSI7021;
#endif
    case CHANNEL_I2C_SCL:
      return channel.group == 2 ? NewI2CSCL2 : NewI2CSCL;
    case CHANNEL_I2C_SDA:
      return channel.group == 2 ? NewI2CSDA2 : NewI2CSDA;
    case CHANNEL_POWER_CF:
      return NewHLW8012CF;
    case CHANNEL_POWER_CF1:
      return NewHLWBLCF1;
    case CHANNEL_POWER_SEL:
      return NewHLWBLSELi;
    case CHANNEL_CSE7766_RX:
      return NewCSE7766Rx;

#ifdef SUPLA_CSE7761
    case CHANNEL_CSE7761_TX:
      return NewCSE7761Tx;
    case CHANNEL_CSE7761_RX:
      return NewCSE7761Rx;
    case CHANNEL_CSE7761_RX_POWCT:
      return NewCSE7761RxPowCt;
    case CHANNEL_CSE7761_RX_DUAL_R3:
      return SuplaCse7761RxDualR3;
#endif
#ifdef SUPLA_BL0939
    case CHANNEL_BL0939_TX:
      return NewBL0939Tx;
    case CHANNEL_BL0939_RX:
      return NewBL0939Rx;
#endif
#ifdef SUPLA_BL0942
    case CHANNEL_BL0942_TX:
      return NewBL0939Tx;
    case CHANNEL_BL0942_RX:
      return group <= 8 ? NewBL0942Rx + group - 1 : NewNone;
#endif
#ifdef SUPLA_ADE7953
    case CHANNEL_ADE7953_IRQ:
      return group >= 1 && group <= 6 ? NewADE7953_IRQ + group - 1 : NewNone;
    case CHANNEL_ADE7953_RST:
      return NewADE7953_RST;
#endif
    case CHANNEL_PZEM_TX:
    case CHANNEL_PZEM_TX_3PHASE:
      return NewPZEM0XXTx;
    case CHANNEL_PZEM_RX:
    case CHANNEL_PZEM_RX_3PHASE:
      return NewPZEM004Rx;
#ifdef SUPLA_RGBW
    case CHANNEL_RGB_R:
    case CHANNEL_RGBW_R:
    case CHANNEL_DIMMER_W:
      return NewPWM1;
    case CHANNEL_RGB_G:
    case CHANNEL_RGBW_G:
      return NewPWM2;
    case CHANNEL_RGB_B:
    case CHANNEL_RGBW_B:
      return NewPWM3;
    case CHANNEL_RGBW_W:
      return NewPWM4;
    case CHANNEL_CCT_WARM:
    case CHANNEL_CCT_COLD: {
      bool hasRgb = false;
      for (uint8_t i = 0; i < config.channelCount; ++i) {
        const auto &candidate = config.channels[i];
        const ::ChannelType candidateType = candidate.type;
        if (candidate.group == channel.group &&
            (candidateType == CHANNEL_RGB_R ||
             candidateType == CHANNEL_RGB_G ||
             candidateType == CHANNEL_RGB_B)) {
          hasRgb = true;
          break;
        }
      }
      if (type == CHANNEL_CCT_WARM)
        return hasRgb ? NewPWM4 : NewPWM1;
      return hasRgb ? NewPWM5 : NewPWM2;
    }
#endif
    case CHANNEL_BUTTON_RESISTOR_LADDER:
      return NewButtonResistorLadder;
#ifdef SUPLA_ADC
    case CHANNEL_ADC:
      return NewAdcPin;
#endif
#ifdef SUPLA_NTC10K
    case CHANNEL_NTC10K:
      return group <= Adc::ntcGroups ? NewTemperatureAnalog + group - 1 : NewNone;
#endif
    default:
      return NewNone;
  }
}

void TemplateParameter::configureDefaultLadder(int gpio) {
#ifdef ARDUINO_ARCH_ESP32
  // 12-bit ADC
  static constexpr uint16_t kValues[] = {1200, 2400, 3200};
  static constexpr uint16_t kTolerance = 120;
#else
  static constexpr uint16_t kValues[] = {300, 600, 800};
  static constexpr uint16_t kTolerance = 30;
#endif
  setLadderButtonCount(gpio, sizeof(kValues) / sizeof(kValues[0]));
  for (uint8_t button = 0; button < sizeof(kValues) / sizeof(kValues[0]); ++button) {
    // Tasmota rule actions are intentionally not translated by the ladder model.
    auto config = getLadderButtonConfig(gpio, button + 1);
    config.targetValue = kValues[button];
    config.tolerance = kTolerance;
    config.type = 0;
    config.function = BUTTON_FUNCTION_LEGACY;
    setLadderButtonConfig(gpio, button + 1, config);
  }
}

bool TemplateParameter::sendTemplateJson(Supla::WebSender *sender) {
  int gpio[kGpioSlots] = {};
  bool unsupported = false;
#ifdef SUPLA_IMPULSE_COUNTER
  uint8_t counterNumber = 0;
#endif
#if defined(SUPLA_BTNADC) && defined(SUPLA_BUTTON)
  int ladderGpio = -1;
  uint8_t ladderCount = 0;
#endif

  for (uint8_t channelIndex = 0; channelIndex < config.channelCount; ++channelIndex) {
#ifdef SUPLA_IMPULSE_COUNTER
    auto channel = config.channels[channelIndex];
    if (channel.type == CHANNEL_IMPULSE_COUNTER && !channel.isInverted())
      channel.group = ++counterNumber;
#else
    const auto &channel = config.channels[channelIndex];
#endif
    const int function = mapFunctionToTemplate(channel);
    bool found = false;
    for (size_t slot = 0; slot < kGpioSlots; ++slot) {
      if (getGPIO(slot) == channel.gpio) {
        gpio[slot] = function;
        found = true;
        break;
      }
    }
    if (!found || function == NewNone)
      unsupported = true;
#if defined(SUPLA_BTNADC) && defined(SUPLA_BUTTON)
    if (found && channel.type == CHANNEL_BUTTON_RESISTOR_LADDER) {
      ladderGpio = channel.gpio;
      ++ladderCount;
    }
#endif
  }

  sendTemplateName(sender);
  char value[8];
  for (size_t slot = 0; slot < kGpioSlots; ++slot) {
    if (slot)
      sender->send(",");
    snprintf(value, sizeof(value), "%d", gpio[slot]);
    sender->send(value);
  }
  sender->send("]");
#ifdef SUPLA_BUTTON
  bool firstButton = true;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channel.type != CHANNEL_BUTTON) continue;
    const uint8_t function = getButtonFunction(channel.gpio);
    if (function == BUTTON_FUNCTION_LEGACY) continue;
    sender->send(firstButton ? ",\"BUTTONS\":[" : ",");
    firstButton = false;
    char record[80];
    snprintf(record, sizeof(record),
             "{\"gpio\":%u,\"button_function\":\"%s\"}",
             unsigned(channel.gpio),
             templateButtonFunctionCodes[function]);
    sender->send(record);
  }
  if (!firstButton) sender->send("]");
#endif
#ifdef SUPLA_I2C_SENSOR_UI
  bool firstSensor = true;
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; ++i) {
    const auto &sensor = config.i2cSensors[i];
    if (sensor.type == I2C_SENSOR_NONE) continue;
    const auto *desc = getI2CSensorDesc(sensor.type);
    const char *name = i2cTemplateName(sensor.type);
    if (!desc || !name) { unsupported = true; continue; }
    const auto location = desc->location(sensor.slot);
    if (sensor.slot && !location.bus) { unsupported = true; continue; }
    sender->send(firstSensor ? ",\"I2C_SENSORS\":[" : ",");
    firstSensor = false;
    char record[64], pressure[6] = {}, target[10] = {};
    if (desc->secondaryBase != BASE_NONE)
      snprintf(pressure, sizeof(pressure), ",%u", sensor.pressureChannelNumber);
    if (sensor.slot)
      snprintf(target, sizeof(target), ",%u,%u", location.bus, location.address);
    snprintf(record, sizeof(record), "[\"%s\",%u,%u%s%s]", name, unsigned(sensor.enabled),
             unsigned(sensor.suplaChannelNumber), pressure, target);
    sender->send(record);
  }
  if (!firstSensor) sender->send("]");
#endif
#ifdef SUPLA_ADC
  Adc::exportJson(sender);
#endif
#if defined(SUPLA_BTNADC) && defined(SUPLA_BUTTON)
  if (ladderCount == 1) {
    sender->send(",\"BTNADC\":[");
    for (uint8_t button = 1; button <= getLadderButtonCount(ladderGpio); ++button) {
      if (button > 1)
        sender->send(",");
      snprintf(value, sizeof(value), "%u", getLadderButtonConfig(ladderGpio, button).targetValue);
      sender->send(value);
    }
    sender->send("]");
  }
  else if (ladderCount > 1) {
    unsupported = true;
  }
#endif
#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
  Supla::Lan::sendTemplate(sender);
#endif
#ifdef SUPLA_IO_EXPANDER
  Supla::IoExpander::sendJson(sender, true);
#endif
  sender->send("}");

  return unsupported;
}

int TemplateParameter::getFunctionIndexFromEnum(int id) {
#ifdef SUPLA_NTC10K
  if (const uint8_t group = ntcTemplateGroup(id)) return group;
#endif
#ifdef SUPLA_THERMOCOUPLE
  if (id >= NewMax31855Cs && id < NewMax31855Cs + 32) return id - NewMax31855Cs + 1;
  if (id >= SuplaMax6675Cs && id < SuplaMax6675Cs + 64) return id - SuplaMax6675Cs + 1;
  if (id >= SuplaMax31855Cs && id < SuplaMax31855Cs + 64) return id - SuplaMax31855Cs + 1;
  if (id >= SuplaMax31856Cs && id < SuplaMax31856Cs + 64) return id - SuplaMax31856Cs + 1;
#endif
#ifdef SUPLA_BL0942
  if (id >= NewBL0942Rx && id < NewBL0942Rx + 8) return id - NewBL0942Rx + 1;
#endif
#ifdef SUPLA_ADE7953
  if (id >= NewADE7953_IRQ && id < NewADE7953_IRQ + 6) return id - NewADE7953_IRQ + 1;
#endif
  if (id == NewI2CSCL2 || id == NewI2CSDA2) return 2;
  if (id >= NewRelay1 && id <= NewRelay8)
    return id - NewRelay1 + 1;

  if (id >= NewRelay1i && id <= NewRelay8i)
    return id - NewRelay1i + 1;

  if (id >= NewButton1 && id <= NewButton8)
    return id - NewButton1 + 1;

  if (id >= NewButton1n && id <= NewButton4n)
    return id - NewButton1n + 1;

  if (id >= NewButton1i && id <= NewButton4i)
    return id - NewButton1i + 1;

  if (id >= NewButton1in && id <= NewButton4in)
    return id - NewButton1in + 1;

  if (id >= NewSwitch1 && id <= NewSwitch8)
    return id - NewSwitch1 + 1;

  if (id >= NewSwitch1n && id <= NewSwitch7n)
    return id - NewSwitch1n + 1;

  if (id >= NewLed1 && id <= NewLed4)
    return id - NewLed1 + 1;

  if (id >= NewLed1i && id <= NewLed4i)
    return id - NewLed1i + 1;

  // SINGLE / FALLBACK
  return 1;
}

#ifdef SUPLA_IO_EXPANDER
bool TemplateParameter::prepareGpioImport(const uint16_t *values, uint8_t count,
                                          const ConfigData &previous) {
  const auto fail = [](const char *message) {
    WebMessage::error(message);
    return false;
  };
  if (count != kGpioSlots) {
    char message[96];
    SUPLA_WEB_SNPRINTF(message, sizeof(message), S_TPL_SLOTS_FMT, count, kGpioSlots);
    return fail(message);
  }
  for (uint8_t i = 0; i < MAX_CHANNELS; ++i) config.channels[i] = {-1, CHANNEL_NONE, 0, 0, 0, 0};
  config.channelCount = 0;
#ifdef SUPLA_BL0942
  bool bl0942Template = false;
  for (uint8_t slot = 0; slot < count; ++slot)
    if (values[slot] >= NewBL0942Rx && values[slot] < NewBL0942Rx + 8) bl0942Template = true;
#endif
  for (uint8_t slot = 0; slot < count; ++slot) {
    const int id = values[slot];
    if (id == NewNone || id == NewUsers) continue;
#ifndef SUPLA_SECOND_I2C
    if (id == NewI2CSCL2 || id == NewI2CSDA2)
      return fail(PSTR(S_TPL_SECOND_I2C));
#endif
    const int gpio = getGPIO(slot);
    bool available = false;
    for (size_t i = 0; i < gpioListSize; ++i)
      if (getGpioInfo(i).gpio == gpio) available = true;
    uint8_t flags;
    auto function = mapTemplateToFunction(id, flags);
#ifdef SUPLA_IMPULSE_COUNTER
    if (function.type == CHANNEL_IMPULSE_COUNTER && !isImpulseCounterGpio(gpio)) function = {};
#endif
#ifdef SUPLA_TM1621
    if (!Tm1621::validAssignment(function.type, gpio)) return fail(PSTR("Invalid TM1621 GPIO"));
#endif
#ifdef SUPLA_WTS01
    if (!Supla::Sensor::Wts01::validAssignment(function.type, gpio))
      return fail(PSTR("Invalid WTS01 GPIO"));
#endif
#ifdef SUPLA_BL0942
    if (bl0942Template && id == NewBL0939Tx) function = getFunctionByType(CHANNEL_BL0942_TX);
#endif
#ifdef SUPLA_TFT_ILI9341
    if (!TftIli9341::validGpio(function.type, gpio) ||
        !TftIli9341::gpioRoleAvailable(function.type, gpio)) return fail(PSTR(S_TPL_TFT_GPIO));
#endif
#ifdef SUPLA_ADC_INPUT
    if (!Adc::validAssignment(function.type, gpio)) return fail(PSTR(S_TPL_ADC_GPIO));
#endif
    if (!available || lanPinFunction(gpio) || !function.name ||
        function.type == CHANNEL_BUTTON_RESISTOR_LADDER || config.channelCount >= MAX_CHANNELS)
    {
      char message[64];
      snprintf(message, sizeof(message), "GPIO %d: template function %d unavailable or capacity full", gpio, id);
      return fail(message);
    }
    auto &channel = config.channels[config.channelCount];
    channel = {static_cast<int8_t>(gpio), function.type,
               static_cast<uint8_t>(getFunctionIndexFromEnum(id)), 0, 0, flags};
    const ChannelConfig *old = nullptr;
    for (uint8_t i = 0; i < previous.channelCount; ++i) {
      const auto &pin = previous.channels[i];
      if (pin.gpio != gpio || pin.type != channel.type || pin.flags != channel.flags)
        continue;
      if (pin.group == channel.group
#ifdef SUPLA_IMPULSE_COUNTER
          || channel.type == CHANNEL_IMPULSE_COUNTER
#endif
      ) old = &pin;
    }
    if (old) channel = *old;
    if (function.grouped && (!old || function.sharedChannel != CHANNEL_NONE))
      channel.suplaChannelNumber = assignGroupedSuplaChannel(channel.group, function.base,
                                                            function.sharedChannel, &previous);
    else if (!old)
      channel.suplaChannelNumber = getReservedChannelSpan(function.type) > 1 ?
          findFreeSensorChannel(function.base, getReservedChannelSpan(function.type)) :
          findLowestFreeSuplaChannel(function.base);
    if (function.base != BASE_NONE && channel.suplaChannelNumber == 0xFF) return fail(PSTR(S_TPL_NO_CHANNEL));
    ++config.channelCount;
  }
#ifdef SUPLA_RF433
  if (!Rf433::validateConfiguration(config.channels, config.channelCount)) return false;
#endif
  for (uint8_t i = 0; i < previous.channelCount; ++i) {
    const auto type = previous.channels[i].type;
    if (type != CHANNEL_I2C_SDA && type != CHANNEL_I2C_SCL) continue;
    if (previous.i2cSensorCount && getChannelGpio(type, previous.channels[i].group) != previous.channels[i].gpio)
      return fail(PSTR(S_TPL_I2C_PINS));
  }
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &a = config.channels[i];
    const auto fa = getFunctionByType(a.type);
    if (fa.base == BASE_NONE) continue;
    const uint16_t end = static_cast<uint16_t>(a.suplaChannelNumber) + getReservedChannelSpan(a.type);
    if (end > SUPLA_CHANNELMAXCOUNT) return fail(PSTR(S_TPL_RANGE));
    for (uint8_t j = 0; j < i; ++j) {
      const auto &b = config.channels[j];
      const auto fb = getFunctionByType(b.type);
      if (fb.base == BASE_NONE) continue;
      const uint16_t otherEnd = static_cast<uint16_t>(b.suplaChannelNumber) + getReservedChannelSpan(b.type);
      if (a.suplaChannelNumber >= otherEnd || b.suplaChannelNumber >= end) continue;
      if (a.suplaChannelNumber == b.suplaChannelNumber && fa.grouped && fb.grouped &&
          fa.sharedChannel == fb.sharedChannel &&
          (fa.sharedChannel != CHANNEL_NONE || (fa.base == fb.base && a.group && a.group == b.group)))
        continue;
      return fail(PSTR(S_TPL_OVERLAP));
    }
  }
  return true;
}
#endif

void TemplateParameter::applyTemplateToChannels(const char *board) {
  TemplateConnection connection;
  const bool expanders = templateValue(board, "\"EXPANDERS\"") != nullptr;
  std::unique_ptr<char[]> filtered;
  if (templateValue(board, "\"WIFI\"") || templateValue(board, "\"SUPLA\"")) {
#ifdef SUPLA_IO_EXPANDER
    if (expanders) {
      filtered.reset(new (std::nothrow) char[strlen(board) + 1]);
      if (!filtered) {
        WebMessage::error(PSTR(S_EJ_MEMORY));
        return;
      }
    }
#endif
    if (!connection.read(board, filtered.get())) {
      WebMessage::error(PSTR(S_TPL_INVALID_JSON));
      return;
    }
    if (filtered) board = filtered.get();
  }
#ifdef SUPLA_BUTTON
  TemplateButtonConfig importedButtons[MAX_CHANNELS] = {};
  uint8_t importedButtonCount = 0;
  if (!parseButtonConfigs(board, importedButtons, importedButtonCount)) {
    WebMessage::error("Invalid BUTTONS settings");
    return;
  }
#endif
  I2CSensorConfig importedSensors[MAX_I2C_SENSORS] = {};
  uint8_t importedCount = 0;
  bool i2cPresent = false;
  if (!parseI2cSensors(board, importedSensors, importedCount, i2cPresent) ||
      (i2cPresent && expanders)) {
    WebMessage::error("Invalid or unsupported I2C_SENSORS settings");
    return;
  }
  for (uint8_t i = 0; i < importedCount; ++i) {
    const auto &sensor = importedSensors[i];
    const uint8_t channels[] = {sensor.suplaChannelNumber, sensor.pressureChannelNumber};
    for (uint8_t channel : channels) {
      if (channel == 0xFF) continue;
      bool ownChannel = false;
      for (uint8_t j = 0; j < MAX_I2C_SENSORS; ++j) {
        const auto &old = config.i2cSensors[j];
        if (old.type == sensor.type &&
            (old.suplaChannelNumber == channel || old.pressureChannelNumber == channel))
          ownChannel = true;
      }
      bool duplicate = false;
      for (uint8_t j = 0; j < i; ++j)
        if (importedSensors[j].suplaChannelNumber == channel ||
            importedSensors[j].pressureChannelNumber == channel) duplicate = true;
      if (duplicate || (!ownChannel && !isSuplaChannelRangeAvailable(channel, 1))) {
        WebMessage::error("I2C sensor channel unavailable");
        return;
      }
    }
  }
#ifdef SUPLA_ADC
  if (!Adc::importJson(board, false)) {
    WebMessage::error(PSTR(S_TPL_ADC_SETTINGS));
    return;
  }
#endif
#ifdef SUPLA_IO_EXPANDER
  if (Supla::IoExpander::isJsonRestartPending()) {
    WebMessage::error(PSTR(S_RESTART_PENDING));
    return;
  }
#endif
  if (expanders) {
#ifdef SUPLA_IO_EXPANDER
    if (Supla::IoExpander::importJson(board)) connection.save();
#else
    WebMessage::error(PSTR(S_TPL_NO_EXPANDERS));
#endif
    return;
  }
  // -------- FIND GPIO ARRAY --------
  const char *gpioStart = templateValue(board, "\"GPIO\"");
  if (!gpioStart || *gpioStart != '[') {
    SUPLA_LOG_WARNING("[TPL] GPIO array not found");
    WebMessage::info("No supported functions found");
    return;
  }

  ++gpioStart;
  const char *gpioEnd = strchr(gpioStart, ']');
  if (!gpioEnd) {
    WebMessage::error(PSTR(S_TPL_BAD_GPIO));
    return;
  }

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
  Supla::Lan::Settings lanSettings = Supla::Lan::load();
  bool lanPresent = false;
  if (!Supla::Lan::parseTemplate(board, &lanSettings, &lanPresent)) {
    WebMessage::error(PSTR(S_TPL_BAD_LAN));
    return;
  }
  size_t lanSlot = 0;
#endif

  uint8_t btnAdcCount = 0;
#if defined(SUPLA_BTNADC) && defined(SUPLA_BUTTON)
  uint16_t btnAdcValues[MAX_LADDER_BUTTONS] = {};
  const char *btnAdc = templateValue(board, "\"BTNADC\"");
  if (btnAdc) {
    if (*btnAdc++ != '[') {
      WebMessage::error(PSTR(S_TPL_BAD_BTNADC));
      return;
    }
    for (;;) {
      char *end = nullptr;
      const long value = strtol(btnAdc, &end, 10);
      if (end == btnAdc || value < 0 || value > 4095 || btnAdcCount >= MAX_LADDER_BUTTONS) {
        WebMessage::error(PSTR(S_TPL_BAD_BTNADC_VALUES));
        return;
      }
      btnAdcValues[btnAdcCount++] = static_cast<uint16_t>(value);
      btnAdc = end + strspn(end, " \t\r\n");
      if (*btnAdc == ']')
        break;
      if (*btnAdc++ != ',') {
        WebMessage::error(PSTR(S_TPL_BAD_BTNADC));
        return;
      }
    }
  }
  int ladderGpio = -1;
  uint8_t ladderCount = 0;
  size_t pwmSlot = 0;
#endif

#ifdef ARDUINO_ARCH_ESP8266
  // -------- OLD TEMPLATE DETECTION --------
  bool oldVersion = false;
  {
    int count = 1;
    const char *tmp = gpioStart;

    while (*tmp && *tmp != ']') {
      if (*tmp == ',') {
        count++;
      }
      tmp++;
    }

    if (count == 13) {
      oldVersion = true;
      SUPLA_LOG_INFO("[TPL] Old template version detected");
    }
  }
#endif

#ifdef SUPLA_BL0942
  bool bl0942Template = false;
#endif
  uint8_t pwmCount = 0;
#ifdef SUPLA_ADC_INPUT
  uint8_t adcSlot = 0;
#endif
  for (const char *pwmStart = gpioStart; pwmStart < gpioEnd;) {
#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
    char *end = nullptr;
    const long function = strtol(pwmStart, &end, 10);
    if (end == pwmStart) {
      WebMessage::error(PSTR(S_TPL_BAD_GPIO));
      return;
    }
    end += strspn(end, " \t\r\n");
    if (end != gpioEnd && *end != ',') {
      WebMessage::error(PSTR(S_TPL_BAD_GPIO));
      return;
    }
    if (lanSlot < kGpioSlots && function != NewNone && function != NewUsers &&
        Supla::Lan::pinFunction(getGPIO(lanSlot), lanSettings)) {
      WebMessage::error(PSTR(S_TPL_ETH_GPIO));
      return;
    }
    ++lanSlot;
    int pwm = function;
#else
    int pwm = strtol(pwmStart, nullptr, 10);
#endif
#ifdef ARDUINO_ARCH_ESP8266
    if (oldVersion)
      pwm = convertOldToNew(pwm);
#endif
#ifdef SUPLA_BL0942
    if (pwm >= NewBL0942Rx && pwm < NewBL0942Rx + 8) bl0942Template = true;
#endif
    if (pwm >= NewPWM1 && pwm <= NewPWM5)
      ++pwmCount;
#ifdef SUPLA_ADC_INPUT
    bool adcInput = false;
#ifdef SUPLA_ADC
    adcInput = pwm == NewAdcPin;
#endif
#ifdef SUPLA_NTC10K
    adcInput |= ntcTemplateGroup(pwm) != 0;
#endif
    if (adcInput && !Adc::validPin(getGPIO(adcSlot))) {
      WebMessage::error(PSTR(S_TPL_ADC_INPUT));
      return;
    }
    ++adcSlot;
#endif
#if defined(SUPLA_BTNADC) && defined(SUPLA_BUTTON)
    if (pwm == NewButtonResistorLadder) {
      ++ladderCount;
      ladderGpio = pwmSlot < kGpioSlots ? getGPIO(pwmSlot) : 0xFF;
    }
    ++pwmSlot;
#endif
    pwmStart = strchr(pwmStart, ',');
    if (!pwmStart || pwmStart >= gpioEnd)
      break;
    ++pwmStart;
  }

#if defined(SUPLA_BTNADC) && defined(SUPLA_BUTTON)
  bool addAdcLadder = false;
#ifdef ARDUINO_ARCH_ESP8266
  if (btnAdcCount && !ladderCount && oldVersion) {
    ladderCount = 1;
    ladderGpio = 17;
    addAdcLadder = true;
  }
#endif
  if (btnAdcCount) {
    bool available = false;
    for (size_t pin = 0; pin < gpioListSize; ++pin) {
      if (getGpioInfo(pin).gpio == ladderGpio)
        available = true;
    }
#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
    const bool lanReserved = Supla::Lan::pinFunction(ladderGpio, lanSettings) != nullptr;
#else
    const bool lanReserved = lanPinFunction(ladderGpio) != nullptr;
#endif
    if (ladderCount != 1 || !available || lanReserved) {
      WebMessage::error(PSTR(S_TPL_BTNADC_GPIO));
      return;
    }
  }
#endif

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
  if (lanPresent && !Supla::Lan::save(lanSettings)) {
    WebMessage::error(PSTR(S_TPL_LAN_SAVE));
    return;
  }
#endif
  // -------- RESET CONFIG --------
  const ConfigData previousConfig = config;
  bool restartRequired = i2cPresent;
#ifdef SUPLA_RF433
  const bool hadRf = Rf433::configured();
#endif
  cleanupChannelsAndI2C();
  for (uint8_t i = 0; i < importedCount; ++i)
    config.i2cSensors[i] = importedSensors[i];
  config.i2cSensorCount = importedCount;
  size_t index = 0;
  char unsupportedList[128] = {0};
  bool unsupportedFound = false;

  // -------- PARSE GPIO LIST --------
  while (gpioStart < gpioEnd && config.channelCount < MAX_CHANNELS) {
    char *endPtr = nullptr;
    int gpioJSON = strtol(gpioStart, &endPtr, 10);

    int gpio = index < kGpioSlots ? getGPIO(index) : 0xFF;

#ifdef ARDUINO_ARCH_ESP8266
    if (oldVersion) {
      gpioJSON = convertOldToNew(gpioJSON);
    }
#endif

    if (gpioJSON != NewNone && gpioJSON != NewUsers) {
      bool gpioAvailable = false;
      for (size_t pin = 0; pin < gpioListSize; ++pin) {
        if (getGpioInfo(pin).gpio == gpio) {
          gpioAvailable = true;
          break;
        }
      }
#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
      if (Supla::Lan::pinFunction(gpio, lanSettings))
#else
      if (lanPinFunction(gpio))
#endif
        gpioAvailable = false;

      GpioFunction func{};
      uint8_t flags = 0;
      if (gpioAvailable && gpioJSON >= NewPWM1 && gpioJSON <= NewPWM5) {
#ifdef SUPLA_RGBW
        if (pwmCount == 1 && gpioJSON == NewPWM1)
          func = getFunctionByType(CHANNEL_CCT_WARM);
        else if (pwmCount == 3) {
          if (gpioJSON == NewPWM1)
            func = getFunctionByType(CHANNEL_RGB_R);
          else if (gpioJSON == NewPWM2)
            func = getFunctionByType(CHANNEL_RGB_G);
          else if (gpioJSON == NewPWM3)
            func = getFunctionByType(CHANNEL_RGB_B);
        }
        else if (pwmCount == 4) {
          if (gpioJSON == NewPWM1)
            func = getFunctionByType(CHANNEL_RGB_R);
          else if (gpioJSON == NewPWM2)
            func = getFunctionByType(CHANNEL_RGB_G);
          else if (gpioJSON == NewPWM3)
            func = getFunctionByType(CHANNEL_RGB_B);
          else if (gpioJSON == NewPWM4)
            func = getFunctionByType(CHANNEL_CCT_WARM);
        }
        else if (pwmCount == 5) {
          if (gpioJSON == NewPWM1)
            func = getFunctionByType(CHANNEL_RGB_R);
          else if (gpioJSON == NewPWM2)
            func = getFunctionByType(CHANNEL_RGB_G);
          else if (gpioJSON == NewPWM3)
            func = getFunctionByType(CHANNEL_RGB_B);
          else if (gpioJSON == NewPWM4)
            func = getFunctionByType(CHANNEL_CCT_WARM);
          else if (gpioJSON == NewPWM5)
            func = getFunctionByType(CHANNEL_CCT_COLD);
        }
        if (pwmCount == 2) {
          if (gpioJSON == NewPWM1)
            func = getFunctionByType(CHANNEL_CCT_WARM);
          else if (gpioJSON == NewPWM2)
            func = getFunctionByType(CHANNEL_CCT_COLD);
        }
#endif
      }
      else if (gpioAvailable) {
        func = mapTemplateToFunction(gpioJSON, flags);
#ifdef SUPLA_IMPULSE_COUNTER
        if (func.type == CHANNEL_IMPULSE_COUNTER && !isImpulseCounterGpio(gpio)) func = {};
#endif
#ifdef SUPLA_TM1621
        if (!Tm1621::validAssignment(func.type, gpio)) func = {};
#endif
#ifdef SUPLA_WTS01
        if (!Supla::Sensor::Wts01::validAssignment(func.type, gpio)) func = {};
#endif
#ifdef SUPLA_BL0942
        if (bl0942Template && gpioJSON == NewBL0939Tx) func = getFunctionByType(CHANNEL_BL0942_TX);
#endif
      }
#ifdef SUPLA_TFT_ILI9341
      if (!TftIli9341::validGpio(func.type, gpio) || !TftIli9341::gpioRoleAvailable(func.type, gpio))
        func = {};
#endif

      if (!func.name) {
        SUPLA_LOG_WARNING("[TPL] Unsupported GPIO JSON=%d (slot=%u, GPIO=%d)", gpioJSON, static_cast<unsigned>(index), gpio);

        char tmp[32];
        if (gpio == 0xFF)
          snprintf(tmp, sizeof(tmp), "%d(slot%u)", gpioJSON, static_cast<unsigned>(index));
        else if (!gpioAvailable)
          snprintf(tmp, sizeof(tmp), "%d(GPIO%d)", gpioJSON, gpio);
        else
          snprintf(tmp, sizeof(tmp), "%d", gpioJSON);

        if (strlen(unsupportedList) + strlen(tmp) + 2 < sizeof(unsupportedList)) {
          if (unsupportedFound) {
            strlcat(unsupportedList, ", ", sizeof(unsupportedList));
          }
          strlcat(unsupportedList, tmp, sizeof(unsupportedList));
        }

        unsupportedFound = true;
      }
      else {
        uint8_t group = getFunctionIndexFromEnum(gpioJSON);

        ChannelConfig &ch = config.channels[config.channelCount];
        ch.gpio = gpio;
        ch.type = func.type;
        ch.flags = flags;
        ch.group = group;
#ifdef SUPLA_ADC
        if (ch.type == CHANNEL_ADC) ch.group = 0;
#endif
        ch.buttonType = 0;

        ch.suplaChannelNumber = 0xFF;
        const uint8_t span = getReservedChannelSpan(ch.type);
        if (func.base != BASE_NONE && func.sharedChannel == CHANNEL_NONE) {
          const uint8_t width = func.base == BASE_ROLLER_SHUTTER ? 2 : span;
          for (uint8_t i = 0; i < previousConfig.channelCount; ++i) {
            const auto &old = previousConfig.channels[i];
            if (old.gpio != ch.gpio || old.type != ch.type)
              continue;
            if (old.group != ch.group
#ifdef SUPLA_IMPULSE_COUNTER
                && ch.type != CHANNEL_IMPULSE_COUNTER
#endif
            )
              continue;
            const uint16_t end = static_cast<uint16_t>(old.suplaChannelNumber) + width;
            if (end > SUPLA_CHANNELMAXCOUNT) break;

            // The running channel may belong to this same GPIO assignment.
            uint16_t number = old.suplaChannelNumber;
            for (; number < end; ++number)
              if (isSuplaChannelConfigured(number)) break;
            if (number == end) ch.suplaChannelNumber = old.suplaChannelNumber;
            break;
          }
        }

        if (func.base != BASE_NONE && ch.suplaChannelNumber == 0xFF) {
          if (func.grouped) {
            ch.suplaChannelNumber = assignGroupedSuplaChannel(group, func.base, func.sharedChannel,
                                                             &previousConfig);
            if (func.sharedChannel != CHANNEL_NONE) restartRequired = true;
          }
          else {
            ch.suplaChannelNumber = span > 1 ? findFreeSensorChannel(func.base, span) :
                                               findLowestFreeSuplaChannel(func.base);
          }
          if (ch.suplaChannelNumber == 0xFF) {
            config = previousConfig;
            WebMessage::error(PSTR(S_TPL_NO_CHANNEL));
            return;
          }
        }

        SUPLA_LOG_DEBUG("[TPL] GPIO=%d JSON=%d TYPE=%d GROUP=%u SUPLA=%u", gpio, gpioJSON, ch.type, ch.group, ch.suplaChannelNumber);
        config.channelCount++;
      }
    }

    // move to next element
    gpioStart = strchr(gpioStart, ',');
    if (!gpioStart || gpioStart >= gpioEnd) {
      break;
    }
    gpioStart++;  // skip comma
    index++;
  }

#ifdef SUPLA_RF433
  if (!Rf433::validateConfiguration(config.channels, config.channelCount)) {
    config = previousConfig;
    return;
  }
  if ((hadRf || Rf433::configured()) &&
      (config.channelCount != previousConfig.channelCount ||
       memcmp(config.channels, previousConfig.channels,
              config.channelCount * sizeof(ChannelConfig)) != 0))
    restartRequired = true;
#endif
  if (!btnAdcCount) {
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto &ch = config.channels[i];
      if (ch.type == CHANNEL_BUTTON_RESISTOR_LADDER) configureDefaultLadder(ch.gpio);
    }
  }

#ifdef SUPLA_BUTTON
  for (uint8_t i = 0; i < importedButtonCount; ++i) {
    bool configured = false;
    for (uint8_t channel = 0; channel < config.channelCount; ++channel) {
      auto &ch = config.channels[channel];
      if (ch.gpio != importedButtons[i].gpio ||
          ch.type != CHANNEL_BUTTON) continue;
      ch.buttonType = (ch.buttonType & ~BUTTON_FUNCTION_MASK) |
                      (importedButtons[i].function << BUTTON_FUNCTION_SHIFT);
      configured = true;
      break;
    }
    if (!configured) {
      WebMessage::error("BUTTONS entry requires a configured button GPIO");
      return;
    }
  }
#endif

#if defined(SUPLA_BTNADC) && defined(SUPLA_BUTTON)
  if (btnAdcCount) {
    if (addAdcLadder && config.channelCount < MAX_CHANNELS) {
      ChannelConfig &ch = config.channels[config.channelCount];
      ch.gpio = ladderGpio;
      ch.type = CHANNEL_BUTTON_RESISTOR_LADDER;
      ch.flags = 0;
      ch.group = 1;
      ch.buttonType = 0;
      ch.suplaChannelNumber = assignGroupedSuplaChannel(ch.group, BASE_BUTTON);
      if (ch.suplaChannelNumber != 0xFF)
        ++config.channelCount;
    }
    bool configured = false;
    for (uint8_t channel = 0; channel < config.channelCount; ++channel) {
      const auto &ch = config.channels[channel];
      if (ch.type != CHANNEL_BUTTON_RESISTOR_LADDER || ch.gpio != ladderGpio)
        continue;
      configured = setLadderButtonCount(ladderGpio, btnAdcCount);
      for (uint8_t button = 0; configured && button < btnAdcCount; ++button) {
        const LadderButtonConfig buttonConfig = {
            btnAdcValues[button], 30, 0, BUTTON_FUNCTION_LEGACY, ch.group};
        configured = setLadderButtonConfig(ladderGpio, button + 1, buttonConfig);
      }
      break;
    }
    if (!configured) {
      WebMessage::error(PSTR(S_TPL_BTNADC_FAILED));
      return;
    }
  }
#endif

#ifdef SUPLA_ADC
  Adc::clear();
  if (!Adc::importJson(board, true)) {
    WebMessage::error(PSTR(S_TPL_ADC_MISMATCH));
    return;
  }
  if (!Adc::syncAndSave()) return;
#endif
#ifdef SUPLA_I2C_SENSOR_UI
  for (uint8_t i = 0; i < importedCount; ++i) {
    const auto &sensor = importedSensors[i];
    const uint8_t bus = sensor.slot ? getI2CSensorLocation(sensor).bus : 0;
    const bool pinsAvailable = bus ? getI2CSensorBus(bus) != nullptr :
                                    getI2CSensorBus(1) || getI2CSensorBus(2);
    if (pinsAvailable) continue;
    config = previousConfig;
    WebMessage::error("I2C sensor requires configured I2C GPIOs");
    return;
  }
#endif
  if (!saveChannels()) {
    WebMessage::error(PSTR(S_SAVE_FAILED));
    return;
  }
  if (!connection.save()) return;
  importTemplateName(board);
  if (restartRequired) WebMessage::requireRestart();

  // -------- UI MESSAGE --------
  if (unsupportedFound) {
    char msg[160];
    snprintf(msg, sizeof(msg), "Unsupported template functions: %s", unsupportedList);
    WebMessage::info(msg);
  }
  else {
    WebMessage::success(PSTR(S_TPL_APPLIED));
  }

  SUPLA_LOG_INFO("[TPL] DONE, channels=%u", config.channelCount);
}

int TemplateParameter::convertOldToNew(int oldId) {
#ifdef SUPLA_IMPULSE_COUNTER
  if (oldId >= Counter1 && oldId < Counter1 + 4) return NewCounter1 + oldId - Counter1;
  if (oldId >= Counter1n && oldId < Counter1n + 4) return NewCounter1n + oldId - Counter1n;
#endif
  switch (oldId) {
#ifdef SUPLA_THERMOCOUPLE
    case 119: return NewMax31855Cs;
    case 120: return NewMax31855Clk;
    case 121: return NewMax31855Do;
#endif
    // ========== NONE ==========
    case None:
      return NewNone;

    // ========== BUTTON ==========
    case Button1:  // 17
      return NewButton1;
    case Button2:  // 18
      return NewButton2;
    case Button3:  // 19
      return NewButton3;
    case Button4:  // 20
      return NewButton4;

    // ========== BUTTON INVERTED ==========
    case Button1n:  // 90
      return NewButton1n;
    case Button2n:
      return NewButton2n;
    case Button3n:
      return NewButton3n;
    case Button4n:
      return NewButton4n;

    // ========== SWITCH ==========
    case Switch1:  // 9
      return NewSwitch1;
    case Switch2:  // 10
      return NewSwitch2;
    case Switch3:  // 11
      return NewSwitch3;
    case Switch4:  // 12
      return NewSwitch4;
    case Switch5:
      return NewSwitch5;
    case Switch6:
      return NewSwitch6;
    case Switch7:
      return NewSwitch7;
    case Switch8:
      return NewSwitch8;

    // ========== SWITCH INVERTED ==========
    case Switch1n:  // 82
      return NewSwitch1n;
    case Switch2n:
      return NewSwitch2n;
    case Switch3n:
      return NewSwitch3n;
    case Switch4n:
      return NewSwitch4n;
    case Switch5n:
      return NewSwitch5n;
    case Switch6n:
      return NewSwitch6n;
    case Switch7n:
      return NewSwitch7n;

    // ========== RELAYS ==========
    case Relay1:  // 21
      return NewRelay1;
    case Relay2:
      return NewRelay2;
    case Relay3:
      return NewRelay3;
    case Relay4:
      return NewRelay4;

    // ========== RELAYS INVERTED ==========
    case Relay1i:  // 29
      return NewRelay1i;
    case Relay2i:
      return NewRelay2i;
    case Relay3i:
      return NewRelay3i;
    case Relay4i:
      return NewRelay4i;

    // ========== LED ==========
    case Led1:  // 52
      return NewLed1;
    case Led2:
      return NewLed2;
    case Led3:
      return NewLed3;
    case Led4:
      return NewLed4;

    // ========== LED INVERTED ==========
    case Led1i:  // 56
      return NewLed1i;
    case Led2i:
      return NewLed2i;
    case Led3i:
      return NewLed3i;
    case Led4i:
      return NewLed4i;

    // ========== SPECIAL LED ==========
    case LedLink:  // 157
      return NewLedLink;
    case LedLinki:  // 158
      return NewLedLinki;

    // ========== I2C ==========
    case I2CSCL:  // 5
      return NewI2CSCL;
    case I2CSDA:  // 6
      return NewI2CSDA;

    // ========== SENSORS ==========
    case DS18x20:  // 4
      return NewDS18x20;
    case OldAM2301:
      return NewAM2301;
    case SI7021:  // 3
      return NewSI7021;

    // ========== ENERGY METERS ==========
    case HLWBLSELi:  // 131
      return NewHLWBLSELi;
    case HLWBLCF1:  // 132
      return NewHLWBLCF1;
    case HLW8012CF:
      return NewHLW8012CF;
    case BL0937CF:
      return NewBL0937CF;

    // ========== UART ENERGY ==========
    case CSE7766Tx:  // 145
      return NewCSE7766Tx;
    case CSE7766Rx:  // 146
      return NewCSE7766Rx;
    case PZEM0XXTx:
      return NewPZEM0XXTx;
    case PZEM004Rx:
      return NewPZEM004Rx;

    // ========== IRQ ENERGY ==========
    case ADE7953_IRQ:  // 156
      return NewADE7953_IRQ;

    // ========== BINARY ==========
    case Binary1:  // 217
      return NewBinary1;
    case Binary2:
      return NewBinary2;
    case Binary3:
      return NewBinary3;
    case Binary4:
      return NewBinary4;

    // ========== USERS ==========
    case Users:  // 255
      return NewUsers;

    default:
      return oldId;  // już NEW
  }
}

void TemplateParameter::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<form data-nx-page='import' method='POST' action='/tools' onsubmit='"
      "try{var t=this.elements.applyTemplateToChannels;t.value=JSON.stringify(JSON.parse(t.value));}"
      "catch(e){alert(\"" S_TPL_INVALID_JSON ": \"+e.message);return false;}'>"));
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
#ifdef SUPLA_IO_EXPANDER
  Supla::sendFlash(sender, PSTR("<h3>" S_TPL_IMPORT_JSON "</h3>"));
#else
  Supla::sendFlash(sender, PSTR("<h3>" S_TPL_IMPORT "</h3>"));
#endif

  Supla::sendFlash(sender, PSTR("<p style='margin:4px 0 8px 0;'>" S_TPL_LIST ": "
      "<a href=\"https://templates.blakadder.com/\" "
      "target=\"_blank\" "
      "style=\"color:#007bff; text-decoration:underline;\">"
      "https://templates.blakadder.com/"
      "</a></p>"));

  Supla::sendFlash(sender, PSTR("<textarea "
      "id=\"applyTemplateToChannels\" "
      "name=\"applyTemplateToChannels\" "
      "rows=\"6\" "
      "style=\"width:100%; font-family:monospace;\" "
#ifdef SUPLA_IO_EXPANDER
      "placeholder='" S_EXAMPLE ": {\"NAME\":\"Device\",\"GPIO\":[...],\"EXPANDERS\":[...]}'>"));
#else
      "placeholder='" S_EXAMPLE ": {\"NAME\":\"Sonoff Basic R2\",\"GPIO\":[...]}'>"));
#endif

  Supla::sendFlash(sender, PSTR("</textarea><button type='submit'>" S_TPL_APPLY "</button></div></form>"));
  Supla::sendFlash(sender, PSTR("<div class='box' data-nx-page='export' hidden><h3>" S_TPL_CURRENT "</h3>"));
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    char value[SUPLA_EMAIL_MAXSIZE] = {};
    Supla::sendFlash(sender, PSTR("<label>"));
    sender->voidTag("input").attr("type", "checkbox").attr("id", "tplWifi")
        .attr("data-ssid", cfg->getWiFiSSID(value) ? value : "").finish();
    Supla::sendFlash(sender, PSTR(" " S_WIFI_SETTINGS "</label><label>"));
    sender->voidTag("input").attr("type", "checkbox").attr("id", "tplSupla")
        .attr("data-server", cfg->getSuplaServer(value) ? value : "")
        .attr("data-email", cfg->getEmail(value) ? value : "").finish();
    Supla::sendFlash(sender, PSTR(" " S_SUPLA_SETTINGS "</label>"));
  }
  Supla::sendFlash(sender, PSTR("<textarea id='tplCurrent' rows=\"6\" readonly style=\"width:100%; font-family:monospace;\">"));
  const bool unsupported = sendTemplateJson(sender);
  Supla::sendFlash(sender, PSTR("</textarea>"));
  if (cfg) {
    Supla::sendFlash(sender, PSTR("<script>(function(){"
        "var w=document.getElementById('tplWifi'),s=document.getElementById('tplSupla'),"
        "t=document.getElementById('tplCurrent');"
        "w.onchange=s.onchange=function(){var j=JSON.parse(t.defaultValue);"
        "if(w.checked)j.WIFI={SSID:w.dataset.ssid,PASSWORD:''};"
        "if(s.checked)j.SUPLA={SERVER:s.dataset.server,EMAIL:s.dataset.email};"
        "t.value=JSON.stringify(j);};})();</script>"));
  }
  if (unsupported) {
    sender->tag("div").attr("class", "info")
        .body(flashText(sender, PSTR(S_TPL_UNSUPPORTED)));
  }
  Supla::sendFlash(sender, PSTR("</div>"));
}
bool TemplateParameter::handleResponse(const char *key, const char *value) {
  if (strcmp(key, "applyTemplateToChannels") != 0)
    return false;

  if (!value || strlen(value) == 0) {
    WebMessage::error(PSTR(S_TPL_EMPTY));
    return true;
  }

  SUPLA_LOG_INFO("[TEMPLATE] Received %u JSON bytes", static_cast<unsigned>(strlen(value)));

  applyTemplateToChannels(value);

  return true;
}

}  // namespace Html
}  // namespace Supla
