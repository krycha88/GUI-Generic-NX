// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_CALCULATED_SENSORS
#include <stdint.h>
#include <supla/element.h>
#include "../network/custom_html_element.h"

namespace CalculatedSensors {
void load();
bool isChannelUsed(uint8_t channel);
}

namespace Supla { namespace Html {
class CalculatedSensorsParameter : public Supla::CustomHtmlElement, public Supla::Element {
 public:
  CalculatedSensorsParameter();
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handlePost(Supla::EspWebServer *server) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;
  void onLoadConfig(SuplaDeviceClass *device) override;
 private:
  bool invalid = false;
};
} }
#endif
