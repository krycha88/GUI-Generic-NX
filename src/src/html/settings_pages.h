// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../network/custom_html_element.h"
#include <supla/network/esp_web_server.h>

namespace Supla {
namespace Html {

enum class SettingsSaveResult { Saved, InvalidForm, Rejected };

enum class SettingsPageKind {
  General, Wifi, Supla,
#ifdef SUPLA_MQTT
  Mqtt,
#endif
  Additional, Hvac, Gpio,
#if defined(ARDUINO_ARCH_ESP32) && (defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII))
  Ethernet,
#endif
};

class SettingsPage : public CustomHtmlElement {
 public:
  SettingsPage(const char* url, SettingsPageKind kind, Supla::HtmlElement* element = nullptr,
               Supla::HtmlElement* secondary = nullptr);
  void send(Supla::WebSender* sender) override;
  void sendCustom(Supla::WebSender* sender) override;
  bool isSettingsPage() const override { return true; }
  SettingsSaveResult save(::ESPWebServer* request);
  void redirectUrl(::ESPWebServer* request, char* url, size_t size) const;

  static void sendGeneral(Supla::WebSender* sender);
  static SettingsSaveResult saveGeneral(::ESPWebServer* request);

 private:
  SettingsPageKind kind;
};

}
}
