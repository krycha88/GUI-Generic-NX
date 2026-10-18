// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../sensor/i2c_sensor_parameter.h"

#ifdef SUPLA_I2C
#include "../network/custom_html_element.h"

namespace Supla {
namespace Html {

class I2cDiagnostics : public Supla::CustomHtmlElement {
 public:
  I2cDiagnostics();
  MenuGroup getMenuGroup() const override { return MenuGroup::Hardware; }
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handlePost(Supla::EspWebServer *server) override;
};

}  // namespace Html
}  // namespace Supla
#endif
