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
using DeviceWifi = Supla::ESPWifi;
#endif

extern DeviceWifi wifi;
