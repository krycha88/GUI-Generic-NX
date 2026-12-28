// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_types.h"
#include <supla/network/html/wifi_parameters.h>
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#if defined(ARDUINO_ARCH_ESP32) && (defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII))
#define SUPLA_ETHERNET_SETTINGS
#include <supla/network/html/ethernet_parameters.h>
#ifdef SUPLA_LAN_RMII
#include "../network/lan_rmii.h"
#endif
#endif
#include "local_web_server_parameter.h"
#ifdef SUPLA_BUTTON
#include <supla/network/html/button_multiclick_parameters.h>
#include <supla/network/html/button_hold_time_parameters.h>
#endif
#ifdef SUPLA_HVAC
#include <supla/network/html/hvac_parameters.h>
#endif

namespace Supla {
namespace Html {

class SettingsWifiParameters : public WifiParameters {
 public:
  void send(Supla::WebSender* sender) override;
};
void sendWifiSettings(Supla::WebSender* sender, bool showNetworkOptions);
void sendWifiNetworkAddress(Supla::WebSender* sender);

#ifdef SUPLA_ETHERNET_SETTINGS
#ifdef SUPLA_LAN_RMII
class SettingsEthernetParameters : public LanEthernetParameters {
#else
class SettingsEthernetParameters : public EthernetParameters {
#endif
 public:
  void send(Supla::WebSender* sender) override;
};
void sendEthernetNetworkAddress(Supla::WebSender* sender);
#endif

class SettingsProtocolParameters : public ProtocolParameters {
 public:
  void send(Supla::WebSender*) override {}
#ifdef SUPLA_MQTT
  bool handleResponse(const char* key, const char* value) override;
  void onProcessingEnd() override;

 private:
  bool suplaSelected = false;
#endif
};

void sendSuplaSettings(Supla::WebSender* sender, bool showProtocolOptions, bool collectOnly);

class SettingsStatusLedParameters : public StatusLedParameters {
 public:
  void send(Supla::WebSender* sender) override;
};

class SettingsLocalWebServerParameter : public LocalWebServerParameter {
 public:
  void send(Supla::WebSender* sender) override;
};

#ifdef SUPLA_BUTTON
class SettingsButtonMulticlickParameters : public ButtonMulticlickParameters {
 public:
  void send(Supla::WebSender* sender) override;
};

class SettingsButtonHoldTimeParameters : public ButtonHoldTimeParameters {
 public:
  void send(Supla::WebSender* sender) override;
};
#endif

#ifdef SUPLA_HVAC
class SettingsHvacParameters : public HvacParameters {
 public:
  explicit SettingsHvacParameters(Supla::Control::HvacBase* hvac);
  void send(Supla::WebSender* sender) override;
  bool handleResponse(const char* key, const char* value) override;
  void onProcessingEnd() override;
  bool save();
  int channelNumber() const { return hvac->getChannelNumber(); }
  SettingsHvacParameters* nextSettings;
  static SettingsHvacParameters* first;
};
#endif

}
}
