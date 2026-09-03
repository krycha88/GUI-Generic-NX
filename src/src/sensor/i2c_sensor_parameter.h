#pragma once

#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include "../device/device_types.h"

#if defined(SUPLA_BMP180) || defined(SUPLA_BMP280) || defined(SUPLA_BME280) || defined(SUPLA_BH1750) || defined(SUPLA_OLED)
#define SUPLA_I2C
#endif

// ======================================================================
//   STRUKTURY OPISUJĄCE CZUJNIKI
// ======================================================================
#ifdef SUPLA_I2C
struct I2CSensorDesc {
  I2CSensorType type;
  uint8_t address;
  const char *label;
  SuplaBase base;
};

extern const I2CSensorDesc i2cSensorList[];
extern const uint8_t i2cSensorListCount;

// ======================================================================
//   KLASA HTML PARAMETER (BEZ ZMIAN W INTERFEJSIE)
// ======================================================================

namespace Supla {
namespace Html {

class I2CSensorParameter : public Supla::HtmlElement {
 public:
  I2CSensorParameter();

  bool isTypeEnabledInConfig(I2CSensorType t);
  void send(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla
#endif
