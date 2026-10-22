// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mqtt_settings_page.h"

#ifdef SUPLA_MQTT
#include "../network/flash_web.h"
#include "../language/language.h"
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <new>

namespace Supla {
namespace Html {
namespace {
const char kMqttTlsScript[] SUPLA_WEB_PROGMEM =
"<script>"
"function mqttTlsChange(){"
"var port=document.getElementById(\"mqttport\"),"
"mqtt_tls=document.getElementById(\"mqtttls\");"
"if(mqtt_tls.value==\"0\")"
"{port.value=1883;}else{port.value=8883;}"
"mqttVerificationChange();"
"}"
"function mqttVerificationChange(){"
"var mqtt_tls=document.getElementById(\"mqtttls\"),"
"mqtt_verify=document.getElementById(\"mqttverify\"),"
"mqtt_ca=document.getElementById(\"mqtt_ca_input\");"
"mqtt_ca.style.display=mqtt_tls.value==\"1\"&&"
"mqtt_verify.value==\"1\"?\"block\":\"none\";"
"}"
"</script>";
}  // namespace

MqttSettingsPage::MqttSettingsPage(Supla::HtmlElement* protocolSettings)
    : SettingsPage("/mqtt", SettingsPageKind::Mqtt, protocolSettings) {}

void MqttSettingsPage::send(Supla::WebSender* sender) {
  sender->tag("a").attr("href", getUrl()).attr("class", "wide-link").body(S_MQTT_SETTINGS);
}

void MqttSettingsPage::sendSettings(Supla::WebSender* sender, bool collectOnly) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  char buf[512] = {};
    auto sendMqttCA = [&]() {
      bool showMqttCA = cfg->isMqttTlsEnabled() &&
                        cfg->isMqttBrokerVerificationEnabled();
      sender->toggleBox("mqtt_ca_input", showMqttCA, [&]() {
        sender->formField([&]() {
          sender->labelFor("mqtt_ca", S_MQTT_CA);
          auto textarea = sender->tag("textarea");
          textarea.attr("maxlength", 3999)
              .attr("name", "mqtt_ca")
              .attr("id", "mqtt_ca")
#ifdef ARDUINO_ARCH_ESP8266
              .attr("placeholder", S_MQTT_CA_REQUIRED);
#else
              .attr("placeholder", S_MQTT_CA_SYSTEM);
#endif

          if (collectOnly) {
            textarea.body("");
            return;
          }
          char* bufCert = new (std::nothrow) char[4001]();
          if (bufCert && cfg->getMqttCA(bufCert, 4001)) {
            textarea.body(bufCert);
          } else {
            textarea.body("");
          }
          delete[] bufCert;
        }, "form-field sensitive");
      });
    };
        sender->tag("div").attr("class", "box").body([&]() {
          sender->tag("h3").body(S_MQTT_SETTINGS);
          sender->formField([&]() {
            sender->labelFor("protocol_mqtt", S_MQTT_PROTOCOL);
            auto select = sender->selectTag("protocol_mqtt", "protocol_mqtt");
            select.attr("onchange", "protocolChanged();").body([&]() {
              sender->selectOption(
                  0, S_DISABLED_CAPS, !cfg->isMqttCommProtocolEnabled());
              sender->selectOption(
                  1, S_ENABLED_CAPS, cfg->isMqttCommProtocolEnabled());
            });
#ifdef SUPLA_MQTT_SINGLE_PROTOCOL
            sender->tag("div").attr("class", "hint").body([&]() {
              Supla::sendFlash(sender, PSTR(S_ONE_PROTOCOL_ESP8266_MQTT));
            });
#endif
          });
          sender->tag("div").attr("class", "mqtt").body([&]() {
            // Parameters for MQTT protocol
            sender->formField([&]() {
              sender->labelFor("mqttserver", S_SERVER);
              auto input = sender->voidTag("input");
              input.attr("maxlength", 64)
                  .attr("name", "mqttserver")
                  .attr("id", "mqttserver");
              if (cfg->getMqttServer(buf)) {
                input.attr("value", buf);
              }
              input.finish();
            });

            if (!collectOnly) sender->sendStatic(kMqttTlsScript, sizeof(kMqttTlsScript) - 1);

            sender->formField([&]() {
              sender->labelFor("mqtttls", "TLS");
              auto select = sender->selectTag("mqtttls", "mqtttls");
              select.attr("onchange", "mqttTlsChange();").body([&]() {
                sender->selectOption(
                    0, S_NO_INSECURE, !cfg->isMqttTlsEnabled());
                sender->selectOption(1, S_YES, cfg->isMqttTlsEnabled());
              });
            });

            sender->formField([&]() {
              sender->labelFor("mqttverify", S_MQTT_VERIFY);
              auto select = sender->selectTag("mqttverify", "mqttverify");
              select.attr("onchange", "mqttVerificationChange();").body([&]() {
                bool verify = cfg->isMqttBrokerVerificationEnabled();
                sender->selectOption(1, S_YES, verify);
                sender->selectOption(
                    0, S_NO_INSECURE_LEGACY, !verify);
              });
            });

            sendMqttCA();

            sender->formField([&]() {
              sender->labelFor("mqttport", S_PORT);
              sender->numberInput("mqttport",
                                  {
                                      .min = 1,
                                      .max = 65535,
                                      .value = cfg->getMqttServerPort(),
                                      .step = 1,
                                  });
            });

            sender->formField([&]() {
              sender->labelFor("mqttauth", S_AUTH);
              auto select = sender->selectTag("mqttauth", "mqttauth");
              select.attr("onchange", "mAuthChanged();");
              select.body([&]() {
                sender->selectOption(0, S_NO, !cfg->isMqttAuthEnabled());
                sender->selectOption(1, S_YES, cfg->isMqttAuthEnabled());
              });
            });

            sender->formField([&]() {
              sender->labelFor("mqttuser", S_USERNAME);
              auto input = sender->voidTag("input");
              input.attr("maxlength", 255)
                  .attr("name", "mqttuser")
                  .attr("id", "mqttuser");
              if (cfg->getMqttUser(buf)) {
                input.attr("value", buf);
              }
              input.finish();
            }, "form-field sensitive");

            sender->formField([&]() {
              sender->labelFor("mqttpasswd", S_MQTT_PASSWORD);
              auto input = sender->voidTag("input");
              input.attr("maxlength", 255)
                  .attr("type", "password")
                  .attr("name", "mqttpasswd")
                  .attr("id", "mqttpasswd")
                  .finish();
            }, "form-field sensitive");

            sender->formField([&]() {
              sender->labelFor("mqttprefix", S_TOPIC_PREFIX);
              auto input = sender->voidTag("input");
              input.attr("maxlength", 48)
                  .attr("name", "mqttprefix")
                  .attr("id", "mqttprefix");
              if (cfg->getMqttPrefix(buf)) {
                input.attr("value", buf);
              }
              input.finish();
            });

            sender->formField([&]() {
              sender->labelFor("mqttqos", "QoS");
              sender->numberInput("mqttqos",
                                  {
                                      .min = 0,
                                      .max = 2,
                                      .value = cfg->getMqttQos(),
                                      .step = 1,
                                  });
            });

            sender->formField([&]() {
              sender->labelFor("mqttretain", "Retain");
              auto select = sender->selectTag("mqttretain", "mqttretain");
              select.body([&]() {
                sender->selectOption(0, S_NO, !cfg->isMqttRetainEnabled());
                sender->selectOption(1, S_YES, cfg->isMqttRetainEnabled());
              });
            });
          });
        });
}
}
}
#endif
