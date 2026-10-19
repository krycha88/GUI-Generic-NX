// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_BUTTON
#include "../device/device_types.h"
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
    sender->labeledField("cfg_hold", "Enter configuration mode", [&]() {
      sender->selectInput("cfg_hold", "cfg_hold", [&]() {
        sender->selectOption(0, "10 clicks (default)", hold != 1);
        sender->selectOption(1, "Hold for 5 seconds", hold == 1);
      });
    });
#ifdef SUPLA_DISPLAY
    sender->send("<p>Applies to buttons with config mode enabled. Display panel buttons on expanders also support the 10-click gesture. For other display panel buttons, enter configuration mode from the display menu. Save and restart to apply.</p>");
#endif
  }

  bool handleResponse(const char* key, const char* value) override {
    if (strcmp(key, "cfg_hold") != 0) return false;
    auto cfg = Supla::Storage::ConfigInstance();
    if (!cfg) return false;
    if (strcmp(value, "1") == 0) cfg->setUInt8("cfg_hold", 1);
    else if (strcmp(value, "0") == 0) cfg->eraseKey("cfg_hold");
    else return false;
    cfg->saveWithDelay(500);
    return true;
  }
};

}
}
#endif
