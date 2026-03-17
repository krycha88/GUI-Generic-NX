#pragma once
#include "device_config.h"
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include <supla/tools.h>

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
};

// stała lista wszystkich możliwych czujników
static const I2CSensorDesc i2cSensorList[] = {
    {I2C_SENSOR_BMP280, 0x76, "BMP280"}, {I2C_SENSOR_BMP180, 0x77, "BMP180"}, {I2C_SENSOR_BME280, 0x60, "BME280"}};

struct I2CSensorConfig {
  I2CSensorType type;  // typ sensora (może być I2C_SENSOR_NONE)
  bool enabled;        // czy włączony
  uint8_t suplaChannelNumber;
};

#define MAX_I2C_SENSORS 8
I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
uint8_t i2cSensorCount = sizeof(i2cSensors) / sizeof(i2cSensors[0]);

namespace Supla {
namespace Html {

class I2CSensorParameter : public Supla::HtmlElement {
 public:
  I2CSensorParameter() : HtmlElement(HTML_SECTION_FORM) {
  }

  static bool isTypeEnabledInConfig(I2CSensorType t) {
    for (uint8_t i = 0; i < i2cSensorCount; i++) {
      if (i2cSensors[i].type == t) {
        return i2cSensors[i].enabled;
      }
    }
    return false;
  }

  void send(Supla::WebSender* sender) {
    sender->send("<h3>I2C Sensors</h3>");

    const uint8_t listCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

    for (uint8_t idx = 0; idx < listCount; idx++) {
      const auto& d = i2cSensorList[idx];

      char name[24];
      snprintf(name, sizeof(name), "i2c_%u", idx);

      char label[64];
      snprintf(label, sizeof(label), "%s (0x%02X)", d.label, d.address);

      bool enabled = isTypeEnabledInConfig(d.type);

      sender->send("<div class=\"form-field\">");

      sender->sendLabelFor(name, label);

      sender->send("<input type=\"hidden\" name=\"");
      sender->send(name);
      sender->send("\" value=\"0\">");

      sender->send("<input type=\"checkbox\" name=\"");
      sender->send(name);
      sender->send("\" value=\"1\"");

      if (enabled)
        sender->send(" checked");

      sender->send(">");

      sender->send("</div>");
    }
  }

  bool handleResponse(const char* key, const char* value) {
    if (strncmp(key, "i2c_", 4) != 0)
      return false;

    const int listIdx = atoi(key + 4);
    const size_t listCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

    if (listIdx < 0 || (size_t)listIdx >= listCount)
      return false;

    const I2CSensorType type = i2cSensorList[listIdx].type;
    const bool enabled = (atoi(value) != 0);

    // 1) aktualizacja istniejącego sensora
    for (uint8_t i = 0; i < i2cSensorCount; i++) {
      if (i2cSensors[i].type == type) {
        i2cSensors[i].enabled = enabled;

        // Jeśli sensor właśnie został włączony → nadaj numer SUPLA
        if (enabled && i2cSensors[i].suplaChannelNumber == 0) {
          i2cSensors[i].suplaChannelNumber = calcI2CSensorChannel(i);
        }

        return true;
      }
    }

    // 2) dodawanie nowego sensora
    if (enabled) {
      for (uint8_t i = 0; i < i2cSensorCount; i++) {
        if (i2cSensors[i].type == I2C_SENSOR_NONE || !i2cSensors[i].enabled) {
          i2cSensors[i].type = type;
          i2cSensors[i].enabled = true;

          // Nadajemy numer SUPLA (spójna nazwa)
          i2cSensors[i].suplaChannelNumber = calcI2CSensorChannel(i);

          return true;
        }
      }
    }

    return true;
  }

};  // namespace Html
}  // namespace Html
}  // namespace Supla