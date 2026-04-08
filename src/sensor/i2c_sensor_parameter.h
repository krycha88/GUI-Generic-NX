#pragma once

#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include "../device/device_config.h"

#if defined(SUPLA_BMP180) || defined(SUPLA_BMP280) || defined(SUPLA_BME280) || defined(SUPLA_OLED)
#define SUPLA_I2C
#endif

// ======================================================================
//   ENUM – TYLKO WŁĄCZONE CZUJNIKI
// ======================================================================

enum I2CSensorType
{
  I2C_SENSOR_NONE = 0,
  I2C_SENSOR_BMP180,
  I2C_SENSOR_BMP280,
  I2C_SENSOR_BME280,
  I2C_OLED,
};

// ======================================================================
//   STRUKTURY OPISUJĄCE CZUJNIKI
// ======================================================================

struct I2CSensorDesc {
  I2CSensorType type;
  uint8_t address;
  const char *label;
  SuplaBase base;
};

extern const I2CSensorDesc i2cSensorList[];
extern const uint8_t i2cSensorListCount;

// ======================================================================
//   KONFIGURACJE CZUJNIKÓW (TYLKO WŁĄCZONE)
// ======================================================================

struct I2CSensorConfig {
  I2CSensorType type;
  bool enabled;
  uint8_t suplaChannelNumber;
};

#ifdef ESP8266
#define MAX_I2C_SENSORS 8
#else
#define MAX_I2C_SENSORS 16
#endif

extern I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
extern uint8_t i2cSensorCount;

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