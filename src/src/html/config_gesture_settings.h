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
    auto sendChoice = [&](const char *key, const char *label, const char *off, const char *on, const char *selectedOnly) {
      uint8_t value = 0;
      if (cfg) cfg->getUInt8(key, &value);
      labeledFieldP(sender, key, label, [&]() {
        sender->selectInput(key, key, [&]() {
          selectOptionP(sender, 0, off, value == 0);
          selectOptionP(sender, 1, on, value == 1);
#ifdef SUPLA_BUTTON_LOCKS
          if (selectedOnly) selectOptionP(sender, BUTTON_LOCK_SELECTED, selectedOnly, value == BUTTON_LOCK_SELECTED);
#else
          (void)selectedOnly;
#endif
        });
      });
    };
    sendChoice("cfg_hold", PSTR(S_ENTER_CONFIG_MODE), PSTR(S_10_CLICKS), PSTR(S_HOLD_5S), nullptr);
#ifdef SUPLA_DISPLAY
    Supla::sendFlash(sender, PSTR("<p>" S_GESTURE_HINT "</p>"));
#endif
#ifdef SUPLA_BUTTON_LOCKS
    sendChoice("btn_lock", PSTR(S_BUTTON_LOCK), PSTR(S_NO), PSTR(S_BUTTON_LOCK_ALL), PSTR(S_BUTTON_LOCK_SELECTED));
#endif
  }

  bool handleResponse(const char* key, const char* value) override {
    uint8_t maximum = 1;
    if (strcmp(key, "cfg_hold")) {
#ifdef SUPLA_BUTTON_LOCKS
      if (strcmp(key, "btn_lock")) return false;
      maximum = BUTTON_LOCK_SELECTED;
#else
      return false;
#endif
    }
    auto cfg = Supla::Storage::ConfigInstance();
    if (!cfg) return false;
    if (value[0] < '0' || value[0] > '0' + maximum || value[1]) return false;
    uint8_t previous = 0;
    cfg->getUInt8(key, &previous);
    const uint8_t requested = value[0] - '0';
    if (requested == previous) return true;
    if (!(requested ? cfg->setUInt8(key, requested) : cfg->eraseKey(key))) {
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
