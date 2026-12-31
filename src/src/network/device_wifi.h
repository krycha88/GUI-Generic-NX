// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/esp_wifi.h>

#ifdef ARDUINO_ARCH_ESP8266
class DeviceWifi : public Supla::ESPWifi {
 private:
  void startConfigModeScan() override {}
};
#else
#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_ESP_SSLCLIENT)
namespace Supla {
Client *nxSslClient();
}

template <class Base>
class DeviceNetwork : public Base {
 public:
  using Base::Base;
  Supla::Client *createClient() override { return Supla::nxSslClient(); }
};
#else
template <class Base>
using DeviceNetwork = Base;
#endif

using DeviceWifi = DeviceNetwork<Supla::ESPWifi>;
#endif

extern DeviceWifi wifi;
