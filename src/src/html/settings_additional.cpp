// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/storage/config_tags.h>

namespace Supla {
namespace Html {
void SettingsStatusLedParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    Supla::sendFlash(sender, PSTR("<h4>" S_GENERAL "</h4>"));
    int8_t value = 0;
    cfg->getInt8(Supla::ConfigTag::StatusLedCfgTag, &value);

    const char key[] = "led";
    labeledFieldP(sender, key, PSTR(S_FN_STATUS_LED), [&]() {
      sender->selectTag(key, key).body([&]() {
        selectOptionP(sender, 0, PSTR(S_LED_ON_WHEN_CONNECTED), value == 0);
        selectOptionP(sender, 1, PSTR(S_LED_OFF_WHEN_CONNECTED), value == 1);
        selectOptionP(sender, 2, PSTR(S_LED_ALWAYS_OFF), value == 2);
      });
    });
  }
}

#ifdef SUPLA_BUTTON
void SettingsButtonMulticlickParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    Supla::sendFlash(sender, PSTR("<h4>" S_BUTTON_PARAMETERS "</h4>"));
    uint32_t value = 300;  // default value
    cfg->getUInt32(Supla::ConfigTag::BtnMulticlickTag, &value);
    if (value < 200) {
      value = 200;
    } else if (value > 10000) {
      value = 10000;
    }

    labeledFieldP(sender,
        Supla::ConfigTag::BtnMulticlickTag,
        PSTR(S_MULTICLICK_TIME),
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

    labeledFieldP(sender,
        Supla::ConfigTag::BtnHoldTag,
        PSTR(S_HOLD_TIME),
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
