// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_BUTTON
#include "../device/device_types.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include "web_message.h"
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include <supla/storage/storage.h>
#include <supla/storage/config.h>
#include <stdint.h>
#include <string.h>

namespace Supla {
namespace Html {

class ConfigGestureSettings : public Supla::HtmlElement {
 public:
  ConfigGestureSettings() : Supla::HtmlElement(HTML_SECTION_FORM) {}

  void send(Supla::WebSender* sender) override {
    uint8_t hold = 0;
    auto cfg = Supla::Storage::ConfigInstance();
    if (cfg) cfg->getUInt8("cfg_hold", &hold);
    labeledFieldP(sender, "cfg_hold", PSTR(S_ENTER_CONFIG_MODE), [&]() {
      sender->selectInput("cfg_hold", "cfg_hold", [&]() {
        selectOptionP(sender, 0, PSTR(S_10_CLICKS), hold != 1);
        selectOptionP(sender, 1, PSTR(S_HOLD_5S), hold == 1);
      });
    });
#ifdef SUPLA_DISPLAY
    Supla::sendFlash(sender, PSTR("<p>" S_GESTURE_HINT "</p>"));
#endif
  }

  bool handleResponse(const char* key, const char* value) override {
    if (strcmp(key, "cfg_hold") != 0) return false;
    auto cfg = Supla::Storage::ConfigInstance();
    if (!cfg) return false;
    if (strcmp(value, "1") && strcmp(value, "0")) return false;
    uint8_t hold = 0;
    cfg->getUInt8("cfg_hold", &hold);
    const bool enabled = value[0] == '1';
    if (enabled == (hold == 1)) return true;
    if (!(enabled ? cfg->setUInt8("cfg_hold", 1) : cfg->eraseKey("cfg_hold"))) {
      WebMessage::error(PSTR(S_SAVE_FAILED));
      return true;
    }
    cfg->saveWithDelay(500);
    WebMessage::requireRestart();
    return true;
  }
};

}
}
#endif
