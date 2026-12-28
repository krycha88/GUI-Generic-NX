// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/web_sender.h>
#include "../network/custom_html_element.h"
#include "../device/device_types.h"

// ======================================================================
//   STRUKTURY OPISUJĄCE CZUJNIKI
// ======================================================================
#ifdef SUPLA_I2C_SENSOR_UI
class TwoWire;

struct I2CSensorLocation {
  uint8_t bus;
  uint8_t address;

  bool operator==(I2CSensorLocation other) const {
    return bus == other.bus && address == other.address;
  }
};

struct I2CSensorDesc {
  I2CSensorType type;
  uint8_t address;
  const char *label;
  SuplaBase base;
  SuplaBase secondaryBase;
  uint8_t alternateAddress;
  uint8_t chipIdD0;
  bool (*detect)(TwoWire *wire, uint8_t address);
  uint8_t lastAddress;

  I2CSensorLocation location(uint8_t slot) const;
  uint8_t slotFor(I2CSensorLocation target) const;
};

extern const I2CSensorDesc i2cSensorList[];
extern const uint8_t i2cSensorListCount;

const I2CSensorDesc *getI2CSensorDesc(I2CSensorType type);
TwoWire *getI2CSensorBus(uint8_t bus);
bool isI2CLocationInUse(I2CSensorLocation target, I2CSensorType type);
I2CSensorLocation detectI2CSensor(const I2CSensorDesc &desc,
                                 I2CSensorLocation target = {},
                                 bool remember = true);
I2CSensorLocation getI2CSensorLocation(I2CSensorType type);
I2CSensorLocation getI2CSensorLocation(const I2CSensorConfig &sensor);

// ======================================================================
//   KLASA HTML PARAMETER (BEZ ZMIAN W INTERFEJSIE)
// ======================================================================

namespace Supla {
namespace Html {

class I2CSensorParameter : public Supla::CustomHtmlElement {
 public:
  I2CSensorParameter();
  static bool setSensorEnabled(I2CSensorType type, bool enabled);

  static bool isTypeEnabledInConfig(I2CSensorType t);
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  bool invalid = false;
  uint16_t scanTypes = 0;
};

}  // namespace Html
}  // namespace Supla
#endif  // SUPLA_I2C_SENSOR_UI
