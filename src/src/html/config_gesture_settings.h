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
    auto cfg = Supla::Storage::ConfigInstance();
    auto sendChoice = [&](const char *key, const char *label, const char *off, const char *on) {
      uint8_t value = 0;
      if (cfg) cfg->getUInt8(key, &value);
      labeledFieldP(sender, key, label, [&]() {
        sender->selectInput(key, key, [&]() {
          selectOptionP(sender, 0, off, value != 1);
          selectOptionP(sender, 1, on, value == 1);
        });
      });
    };
    sendChoice("cfg_hold", PSTR(S_ENTER_CONFIG_MODE), PSTR(S_10_CLICKS), PSTR(S_HOLD_5S));
#ifdef SUPLA_DISPLAY
    Supla::sendFlash(sender, PSTR("<p>" S_GESTURE_HINT "</p>"));
#endif
#ifdef SUPLA_BUTTON_LOCKS
    sendChoice("btn_lock", PSTR(S_BUTTON_LOCK), PSTR(S_NO), PSTR(S_YES));
#endif
  }

  bool handleResponse(const char* key, const char* value) override {
    bool supported = !strcmp(key, "cfg_hold");
#ifdef SUPLA_BUTTON_LOCKS
    supported = supported || !strcmp(key, "btn_lock");
#endif
    if (!supported) return false;
    auto cfg = Supla::Storage::ConfigInstance();
    if (!cfg) return false;
    if (strcmp(value, "1") && strcmp(value, "0")) return false;
    uint8_t previous = 0;
    cfg->getUInt8(key, &previous);
    const bool enabled = value[0] == '1';
    if (enabled == (previous == 1)) return true;
    if (!(enabled ? cfg->setUInt8(key, 1) : cfg->eraseKey(key))) {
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
