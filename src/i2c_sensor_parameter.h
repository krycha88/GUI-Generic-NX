#pragma once
#include "device_config.h"
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include <supla/tools.h>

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
    sender->send("</div>");
    sender->send("<div class=\"box\">");
    sender->send("<div id=\"i2cSection\" style=\"display:none;\">");
    sender->send("<h3>I2C Sensors</h3>");

    const uint8_t listCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

    for (uint8_t idx = 0; idx < listCount; idx++) {
      const auto& d = i2cSensorList[idx];

      char name[24];
      snprintf(name, sizeof(name), "i2c_%u", idx);

      int suplaCh = -1;
      bool enabled = false;

      for (uint8_t i = 0; i < i2cSensorCount; i++) {
        auto& cfg = i2cSensors[i];

        if (cfg.type == d.type && cfg.type != I2C_SENSOR_NONE) {
          suplaCh = cfg.suplaChannelNumber;
          enabled = cfg.enabled;
          break;
        }
      }

      char label[96];
      if (suplaCh >= 0) {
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

    sender->send("</div>");
  }

  bool handleResponse(const char* key, const char* value) {
    if (strncmp(key, "i2c_", 4) != 0)
      return false;

    const int listIdx = atoi(key + 4);
    const size_t listCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

    if (listIdx < 0 || (size_t)listIdx >= listCount)
      return false;

    const I2CSensorDesc& desc = i2cSensorList[listIdx];
    const bool enabled = (atoi(value) != 0);

    // Serial.printf("[I2C] key=%s index=%d type=%d enabled=%d base=%d\n", key, listIdx, desc.type, enabled, desc.base);

    // --- aktualizacja istniejącego sensora ---
    for (uint8_t i = 0; i < i2cSensorCount; i++) {
      if (i2cSensors[i].type == desc.type) {
        // Serial.printf("[I2C] Found existing sensor slot=%d supla=%u\n", i, i2cSensors[i].suplaChannelNumber);

        i2cSensors[i].enabled = enabled;

        // suplaChannelNumber NIE zmieniamy
        //  saveI2CSensors();
        return true;
      }
    }

    // --- dodawanie nowego sensora ---
    if (enabled) {
      for (uint8_t i = 0; i < i2cSensorCount; i++) {
        if (i2cSensors[i].type == I2C_SENSOR_NONE || !i2cSensors[i].enabled) {
          // Serial.printf("[I2C] Adding new sensor slot=%d\n", i);

          i2cSensors[i].type = desc.type;
          i2cSensors[i].enabled = true;

          // WYZNACZAMY NUMER SUPLA RAZ NA ZAWSZE
          i2cSensors[i].suplaChannelNumber = findLowestFreeSuplaChannel(desc.base);

          // Serial.printf("[I2C] Assigned SUPLA=%u base=%u\n", i2cSensors[i].suplaChannelNumber, desc.base);

          //  saveI2CSensors();
          return true;
        }
      }
    }

    return true;
  }

};  // namespace Html
}  // namespace Html
}  // namespace Supla