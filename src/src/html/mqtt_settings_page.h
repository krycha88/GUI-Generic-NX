// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_types.h"

#ifdef SUPLA_MQTT
#include "settings_pages.h"

namespace Supla {
namespace Html {

class MqttSettingsPage : public SettingsPage {
 public:
  explicit MqttSettingsPage(Supla::HtmlElement* protocolSettings);
  MenuGroup getMenuGroup() const override { return MenuGroup::Integrations; }
  void send(Supla::WebSender* sender) override;
  static void sendSettings(Supla::WebSender* sender, bool collectOnly = false);
};

}
}
#endif
