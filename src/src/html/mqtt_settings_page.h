#pragma once

#ifdef SUPLA_MQTT_SETTINGS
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
