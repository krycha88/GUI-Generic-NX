#include "../network/flash_web.h"
#include "i2c_sensor_parameter.h"
#include "../device/device_config.h"
#include "../device/storage.h"

// ======================================================================
//   TYLKO WŁĄCZONE SENSORY TRAFIAJĄ DO LISTY
// ======================================================================
#ifdef SUPLA_I2C
const I2CSensorDesc i2cSensorList[] = {

#ifdef SUPLA_BMP280
    {I2C_SENSOR_BMP280, 0x76, "BMP280", BASE_TEMP_PRESS},
#endif

#ifdef SUPLA_BMP180
    {I2C_SENSOR_BMP180, 0x77, "BMP180", BASE_TEMP_PRESS},
#endif

#ifdef SUPLA_BME280
    {I2C_SENSOR_BME280, 0x60, "BME280", BASE_TEMP_HUMID_PRESS},
#endif

#ifdef SUPLA_BH1750
    {I2C_SENSOR_BH1750, 0x23, "BH1750", BASE_KPOP},
#endif

#ifdef SUPLA_OLED
    {I2C_OLED, 0xFF, "OLED", BASE_NONE},
#endif
};

const uint8_t i2cSensorListCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

// ======================================================================
//   KOD HTML — DYNAMICZNIE TWORZONY NA PODSTAWIE LISTY
// ======================================================================

namespace Supla {
namespace Html {

I2CSensorParameter::I2CSensorParameter() : Supla::HtmlElement(HTML_SECTION_FORM) {
}

bool I2CSensorParameter::isTypeEnabledInConfig(I2CSensorType t) {
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    if (config.i2cSensors[i].type == t)
      return config.i2cSensors[i].enabled;
  }
  return false;
}

void I2CSensorParameter::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("</div>"));  // zamknięcie poprzedniej sekcji

  Supla::sendFlash(sender, PSTR("<div id=\"i2cSection\" style=\"display:none;\">"));
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>I2C Sensors</h3>"));

  for (uint8_t idx = 0; idx < i2cSensorListCount; idx++) {
    const auto &d = i2cSensorList[idx];

    char name[24];
    snprintf(name, sizeof(name), "i2c_%u", idx);

    int16_t suplaCh = -1;
    bool enabled = false;

    for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
      auto &cfg = config.i2cSensors[i];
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

    Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
    sender->sendLabelFor(name, label);

    Supla::sendFlash(sender, PSTR("<input type=\"hidden\" name=\""));
    sender->send(name);
    Supla::sendFlash(sender, PSTR("\" value=\"0\">"));

    Supla::sendFlash(sender, PSTR("<input type=\"checkbox\" name=\""));
    sender->send(name);
    Supla::sendFlash(sender, PSTR("\" value=\"1\""));
    if (enabled)
      Supla::sendFlash(sender, PSTR(" checked"));
    Supla::sendFlash(sender, PSTR(">"));

    Supla::sendFlash(sender, PSTR("</div>"));
  }

  Supla::sendFlash(sender, PSTR("</div>"));  // .box
 // Supla::sendFlash(sender, PSTR("</div>"));  // #i2cSection
}

bool I2CSensorParameter::handleResponse(const char *key, const char *value) {
  if (strncmp(key, "i2c_", 4) != 0)
    return false;

  int listIdx = atoi(key + 4);
  if (listIdx < 0 || listIdx >= i2cSensorListCount)
    return false;

  const I2CSensorDesc &desc = i2cSensorList[listIdx];
  bool enabled = (atoi(value) != 0);

  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    if (config.i2cSensors[i].type == desc.type) {
      config.i2cSensors[i].enabled = enabled;
      saveChannels();
      return true;
    }
  }

  if (enabled) {
    for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
      if (config.i2cSensors[i].type == I2C_SENSOR_NONE || !config.i2cSensors[i].enabled) {
        config.i2cSensors[i].type = desc.type;
        config.i2cSensors[i].enabled = true;
        config.i2cSensors[i].suplaChannelNumber = findLowestFreeSuplaChannel(desc.base);
        saveChannels();
        return true;
      }
    }
  }

  return true;
}

}  // namespace Html
}  // namespace Supla
#endif
