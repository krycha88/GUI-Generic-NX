// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_types.h"

#include "../network/custom_html_element.h"
#include "settings_views.h"
#ifdef SUPLA_BUTTON
#include "config_gesture_settings.h"
#endif

namespace Supla {
namespace Html {

class IoParameter : public Supla::CustomHtmlElement {
 public:
  IoParameter();

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handlePost(Supla::EspWebServer *server) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  SettingsStatusLedParameters statusLed;
#ifdef SUPLA_BUTTON
  SettingsButtonMulticlickParameters multiclick;
  SettingsButtonHoldTimeParameters holdTime;
  ConfigGestureSettings gesture;
#endif
};

}  // namespace Html
}  // namespace Supla
