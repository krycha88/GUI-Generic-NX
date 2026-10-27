// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#ifdef SUPLA_TFT_ILI9341
#include "../device/device_types.h"
#endif

namespace Supla {
namespace Html {

class DeviceNameParameter : public Supla::HtmlElement {
 public:
  DeviceNameParameter();

  void send(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

class DeviceParameter : public Supla::HtmlElement {
 public:
  DeviceParameter();

#ifdef SUPLA_TFT_ILI9341
  static bool setPinRole(::ChannelType type, int pin);
#endif
  void send(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;
};

}  // namespace Html
}  // namespace Supla
