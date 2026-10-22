// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <new>
#include <string.h>

namespace Supla {
namespace Html {
namespace {
const char kSecurityScript[] SUPLA_WEB_PROGMEM =
"<script>"
"function securityChange(){"
"var e=document.getElementById(\"sec\"),"
"c=document.getElementById(\"custom_ca_input\"),"
"l=\"1\"==e.value?\"block\":\"none\";"
"c.style.display=l;}"
"</script>";

}  // namespace

#ifdef SUPLA_MQTT
// The hidden "pro" field enables SUPLA only when the form has no protocol
// selector; it must not disable MQTT.
bool SettingsProtocolParameters::handleResponse(const char* key, const char* value) {
  if (strcmp(key, "pro") == 0) {
    auto cfg = Supla::Storage::ConfigInstance();
    if (cfg && !suplaSelected) {
      cfg->setSuplaCommProtocolEnabled(true);
#ifdef SUPLA_MQTT_SINGLE_PROTOCOL
      cfg->setMqttCommProtocolEnabled(false);
#endif
    }
    return true;
  }
  if (strcmp(key, "protocol_supla") == 0) suplaSelected = true;
  bool handled = ProtocolParameters::handleResponse(key, value);
#ifdef SUPLA_MQTT_SINGLE_PROTOCOL
  // Enabling one protocol disables the other
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg && strcmp(value, "1") == 0) {
    if (strcmp(key, "protocol_supla") == 0) cfg->setMqttCommProtocolEnabled(false);
    if (strcmp(key, "protocol_mqtt") == 0) cfg->setSuplaCommProtocolEnabled(false);
  }
#endif
  return handled;
}

void SettingsProtocolParameters::onProcessingEnd() {
  suplaSelected = false;
  ProtocolParameters::onProcessingEnd();
}
#endif

void sendSuplaSettings(Supla::WebSender* sender, bool collectOnly) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  char buf[512] = {};
      sender->tag("div").attr("class", "box").body([&]() {
        sender->tag("h3").body(flashText(sender, PSTR(S_SUPLA_SETTINGS)));
        sender->formField([&]() {
          labelForP(sender, "protocol_supla", PSTR(S_SUPLA_PROTOCOL));
          auto select = sender->selectTag("protocol_supla", "protocol_supla");
          select.attr("onchange", "protocolChanged()").body([&]() {
            selectOptionP(sender,
                0, PSTR(S_DISABLED_CAPS), !cfg->isSuplaCommProtocolEnabled());
            selectOptionP(sender,
                1, PSTR(S_ENABLED_CAPS), cfg->isSuplaCommProtocolEnabled());
          });
#ifdef SUPLA_MQTT_SINGLE_PROTOCOL
          sender->tag("div").attr("class", "hint").body([&]() {
            Supla::sendFlash(sender, PSTR(S_ONE_PROTOCOL_ESP8266));
          });
#endif
        });
        sender->toggleBox("proto_supla", true, [&]() {
          // Parameters for Supla protocol
          sender->voidTag("input")
              .attr("type", "hidden")
              .attr("name", "pro")
              .attr("value", "0")
              .finish();
          sender->formField([&]() {
            labelForP(sender, "svr", PSTR(S_SERVER));
            auto input = sender->voidTag("input");
            input.attr("maxlength", 64)
                .attrStatic("placeholder",
                      PSTR(S_CUSTOM_SERVER_PLACEHOLDER))
                .attr("name", "svr")
                .attr("id", "svr");
            if (cfg->getSuplaServer(buf)) {
              input.attr("value", buf);
            }
            input.finish();
          });

          sender->formField([&]() {
            labelForP(sender, "eml", PSTR(S_EMAIL));
            auto input = sender->voidTag("input");
            input.attr("maxlength", 255).attr("name", "eml").attr("id", "eml");
            if (cfg->getEmail(buf)) {
              input.attr("value", buf);
            }
            input.finish();
          }, "form-field sensitive");

          if (!collectOnly) sender->sendStatic(kSecurityScript, sizeof(kSecurityScript) - 1);

          uint8_t securityLevel = 0;
          cfg->getUInt8("security_level", &securityLevel);
          sender->formField([&]() {
            labelForP(sender, "sec", PSTR(S_CERTIFICATE_VERIFICATION));
            auto select = sender->selectTag("sec", "sec");
            select.attr("onchange", "securityChange();").body([&]() {
              sender->selectOption(0, "Supla CA", securityLevel == 0);
              selectOptionP(sender, 1, PSTR(S_CUSTOM_CA), securityLevel == 1);
              selectOptionP(sender, 2,
                                   PSTR(S_SKIP_CERTIFICATE_VERIFICATION),
                                   securityLevel == 2);
            });
          });

          sender->toggleBox("custom_ca_input", securityLevel == 1, [&]() {
            sender->formField([&]() {
              labelForP(sender,
                  "custom_ca",
                  PSTR(S_CUSTOM_CA_PEM));
              auto textarea = sender->tag("textarea");
              textarea.attr("name", "custom_ca")
                  .attr("id", "custom_ca")
                  .attr("maxlength", 4000)
                  .close();
              if (collectOnly) {
                textarea.body("");
                return;
              }
              char* bufCert = new (std::nothrow) char[4000]();
              if (bufCert && cfg->getCustomCA(bufCert, 4000)) {
                textarea.body(bufCert);
              } else {
                textarea.body("");
              }
              delete[] bufCert;
            });
          });
        });
      });
}

}
}
