#include "i2c_sensor_parameter.h"

I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
uint8_t i2cSensorCount = MAX_I2C_SENSORS;

const I2CSensorDesc i2cSensorList[] = {
    {I2C_SENSOR_BMP280, 0x76, "BMP280", BASE_TEMP_PRESS},
    {I2C_SENSOR_BMP180, 0x77, "BMP180", BASE_TEMP_PRESS},
    {I2C_SENSOR_BME280, 0x60, "BME280", BASE_TEMP_HUMID_PRESS},
    {I2C_OLED, 0xFF, "OLED", BASE_NONE},
};
const int i2cSensorListCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

namespace Supla {
namespace Html {

I2CSensorParameter::I2CSensorParameter() : Supla::HtmlElement(HTML_SECTION_FORM) {
}

bool I2CSensorParameter::isTypeEnabledInConfig(I2CSensorType t) {
  for (uint8_t i = 0; i < i2cSensorCount; i++) {
    if (i2cSensors[i].type == t) {
      return i2cSensors[i].enabled;
    }
  }
  return false;
}

void I2CSensorParameter::send(Supla::WebSender *sender) {
  // zamknięcie poprzedniej sekcji
  sender->send("</div>");

  // i2c section
  sender->send("<div id=\"i2cSection\" style=\"display:none;\">");
  sender->send("<div class=\"box\">");
  sender->send("<h3>I2C Sensors</h3>");

  const uint8_t listCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

  for (uint8_t idx = 0; idx < listCount; idx++) {
    const auto &d = i2cSensorList[idx];

    char name[24];
    snprintf(name, sizeof(name), "i2c_%u", idx);

    int suplaCh = -1;
    bool enabled = false;

    for (uint8_t i = 0; i < i2cSensorCount; i++) {
      auto &cfg = i2cSensors[i];
      if (cfg.type == d.type && cfg.type != I2C_SENSOR_NONE) {
        suplaCh = cfg.suplaChannelNumber;
        enabled = cfg.enabled;
        break;
      }
    }

    char label[96];
    if (suplaCh == 0xFF) {
      snprintf(label, sizeof(label), "%s", d.label);
    }
    else if (suplaCh >= 0) {
      snprintf(label, sizeof(label), "%s (0x%02X) [%d]", d.label, d.address, suplaCh);
    }
    else {
      snprintf(label, sizeof(label), "%s (0x%02X)", d.label, d.address);
    }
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

  sender->send("</div>");  // #i2cSection
  sender->send("</div>");
}
bool I2CSensorParameter::handleResponse(const char *key, const char *value) {
  if (strncmp(key, "i2c_", 4) != 0)
    return false;

  const int listIdx = atoi(key + 4);
  const size_t listCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

  if (listIdx < 0 || (size_t)listIdx >= listCount)
    return false;

  const I2CSensorDesc &desc = i2cSensorList[listIdx];
  const bool enabled = (atoi(value) != 0);

  for (uint8_t i = 0; i < i2cSensorCount; i++) {
    if (i2cSensors[i].type == desc.type) {
      i2cSensors[i].enabled = enabled;
      return true;
    }
  }

  if (enabled) {
    for (uint8_t i = 0; i < i2cSensorCount; i++) {
      if (i2cSensors[i].type == I2C_SENSOR_NONE || !i2cSensors[i].enabled) {
        i2cSensors[i].type = desc.type;
        i2cSensors[i].enabled = true;

        // numer SUPLA przypisany tylko raz
        i2cSensors[i].suplaChannelNumber = findLowestFreeSuplaChannel(desc.base);
        return true;
      }
    }
  }

  return true;
}

}  // namespace Html
}  // namespace Supla