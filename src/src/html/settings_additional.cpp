// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#ifdef SUPLA_SETTINGS_PAGES
#include "../network/flash_web.h"
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/storage/config_tags.h>

namespace Supla {
namespace Html {
void SettingsStatusLedParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    Supla::sendFlash(sender, PSTR("<h4>General</h4>"));
    int8_t value = 0;
    cfg->getInt8(Supla::ConfigTag::StatusLedCfgTag, &value);

    const char key[] = "led";
    sender->labeledField(key, "Status LED", [&]() {
      sender->selectTag(key, key).body([&]() {
        sender->selectOption(0, "ON - WHEN CONNECTED", value == 0);
        sender->selectOption(1, "OFF - WHEN CONNECTED", value == 1);
        sender->selectOption(2, "ALWAYS OFF", value == 2);
      });
    });
  }
}

#ifdef SUPLA_BUTTON
void SettingsButtonMulticlickParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    Supla::sendFlash(sender, PSTR("<h4>Button Parameters</h4>"));
    uint32_t value = 300;  // default value
    cfg->getUInt32(Supla::ConfigTag::BtnMulticlickTag, &value);
    if (value < 200) {
      value = 200;
    } else if (value > 10000) {
      value = 10000;
    }

    sender->labeledField(
        Supla::ConfigTag::BtnMulticlickTag,
        "Multiclick detection time [s]",
        [&]() {
          sender->numberInput(
              Supla::ConfigTag::BtnMulticlickTag,
              {
                  .min = fixed(200, 3),
                  .max = fixed(10000, 3),
                  .value = fixed(static_cast<int>(value), 3),
                  .step = fixed(100, 3),
              });
        });
  }
}

#endif
#ifdef SUPLA_BUTTON
void SettingsButtonHoldTimeParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    uint32_t value = defaultHoldTime;  // default value
    cfg->getUInt32(Supla::ConfigTag::BtnHoldTag, &value);
    if (value < 200) {
      value = 200;
    } else if (value > 10000) {
      value = 10000;
    }

    sender->labeledField(
        Supla::ConfigTag::BtnHoldTag,
        "Hold detection time [s]",
        [&]() {
          sender->numberInput(
              Supla::ConfigTag::BtnHoldTag,
              {
                  .min = fixed(200, 3),
                  .max = fixed(10000, 3),
                  .value = fixed(static_cast<int>(value), 3),
                  .step = fixed(100, 3),
              });
        });
  }
}

#endif
void SettingsLocalWebServerParameter::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    cfg->getUInt8(tag, &checkboxValue);
    sender->formField(
        [&]() {
          sender->labelFor(tag, label);
          auto wrapper = sender->tag("label");
          wrapper.body([&]() {
            auto switchTag = sender->tag("span");
            switchTag.attr("class", "switch");
            switchTag.body([&]() {
              sender->checkboxInput(tag, tag, checkboxValue);
              sender->tag("span").attr("class", "slider").body("");
            });
          });
        },
        "form-field right-checkbox");
  }
}

}
}
#endif
