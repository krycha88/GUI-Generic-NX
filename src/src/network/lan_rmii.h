// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_LAN_RMII
#include <Arduino.h>
#endif

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
#include <supla/network/esp32eth.h>
#include <supla/network/html/ethernet_parameters.h>

namespace Supla {
namespace Lan {
struct Settings {
  uint8_t version = 1;
  int8_t address = 0;
  int8_t power = -1;
  int8_t mdc = 23;
  int8_t mdio = 18;
  uint8_t clock = 0;
};
static_assert(sizeof(Settings) == 6, "Invalid LAN settings size");
Settings load();
bool valid(const Settings &settings);
bool save(const Settings &settings);
void loadRuntime();
const char *pinFunction(int gpio);
const char *pinFunction(int gpio, const Settings &settings);
bool parseTemplate(const char *json, Settings *settings, bool *present);
void sendTemplate(Supla::WebSender *sender);

class Ethernet : public Supla::ESPETH {
 public:
  Ethernet() : ESPETH(ETH_PHY_LAN8720, 0, 23, 18, -1, ETH_CLOCK_GPIO0_IN) {}
  void setup() override;
};
}
namespace Html {
class LanEthernetParameters : public EthernetParameters {
 public:
  void send(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;
 protected:
  void sendHardware(Supla::WebSender *sender);
 private:
  Supla::Lan::Settings pending;
  uint8_t fields = 0;
  bool invalid = false;
};
}
}
#endif
