// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#include "../network/flash_web.h"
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

void sendSuplaSettings(Supla::WebSender* sender, bool collectOnly) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  char buf[512] = {};
      sender->tag("div").attr("class", "box").body([&]() {
        sender->tag("h3").body("Supla Settings");
        sender->formField([&]() {
          sender->labelFor("protocol_supla", "Supla protocol");
          auto select = sender->selectTag("protocol_supla", "protocol_supla");
          select.attr("onchange", "protocolChanged()").body([&]() {
            sender->selectOption(
                0, "DISABLED", !cfg->isSuplaCommProtocolEnabled());
            sender->selectOption(
                1, "ENABLED", cfg->isSuplaCommProtocolEnabled());
          });
        });
        sender->toggleBox("proto_supla", true, [&]() {
          // Parameters for Supla protocol
          sender->voidTag("input")
              .attr("type", "hidden")
              .attr("name", "pro")
              .attr("value", "0")
              .finish();
          sender->formField([&]() {
            sender->labelFor("svr", "Server");
            auto input = sender->voidTag("input");
            input.attr("maxlength", 64)
                .attr("placeholder",
                      "Custom server (leave empty for official servers)")
                .attr("name", "svr")
                .attr("id", "svr");
            if (cfg->getSuplaServer(buf)) {
              input.attr("value", buf);
            }
            input.finish();
          });

          sender->formField([&]() {
            sender->labelFor("eml", "E-mail");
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
            sender->labelFor("sec", "Certificate verification");
            auto select = sender->selectTag("sec", "sec");
            select.attr("onchange", "securityChange();").body([&]() {
              sender->selectOption(0, "Supla CA", securityLevel == 0);
              sender->selectOption(1, "Custom CA", securityLevel == 1);
              sender->selectOption(2,
                                   "Skip certificate verification (INSECURE)",
                                   securityLevel == 2);
            });
          });

          sender->toggleBox("custom_ca_input", securityLevel == 1, [&]() {
            sender->formField([&]() {
              sender->labelFor(
                  "custom_ca",
                  "Custom CA (paste here CA certificate in PEM format)");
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

void sendMqttSettings(Supla::WebSender* sender, bool collectOnly) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  char buf[512] = {};
    auto sendMqttCA = [&]() {
      bool showMqttCA = cfg->isMqttTlsEnabled() &&
                        cfg->isMqttBrokerVerificationEnabled();
      sender->toggleBox("mqtt_ca_input", showMqttCA, [&]() {
        sender->formField([&]() {
          sender->labelFor("mqtt_ca", "Broker CA certificate (PEM)");
          auto textarea = sender->tag("textarea");
          textarea.attr("maxlength", 3999)
              .attr("name", "mqtt_ca")
              .attr("id", "mqtt_ca")
              .attr("placeholder", "Leave empty to use the system CA bundle");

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
          sender->tag("h3").body("MQTT Settings");
          sender->formField([&]() {
            sender->labelFor("protocol_mqtt", "MQTT protocol");
            auto select = sender->selectTag("protocol_mqtt", "protocol_mqtt");
            select.attr("onchange", "protocolChanged();").body([&]() {
              sender->selectOption(
                  0, "DISABLED", !cfg->isMqttCommProtocolEnabled());
              sender->selectOption(
                  1, "ENABLED", cfg->isMqttCommProtocolEnabled());
            });
          });
          sender->tag("div").attr("class", "mqtt").body([&]() {
            // Parameters for MQTT protocol
            sender->formField([&]() {
              sender->labelFor("mqttserver", "Server");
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
                    0, "NO (INSECURE)", !cfg->isMqttTlsEnabled());
                sender->selectOption(1, "YES", cfg->isMqttTlsEnabled());
              });
            });

            sender->formField([&]() {
              sender->labelFor("mqttverify", "Broker certificate verification");
              auto select = sender->selectTag("mqttverify", "mqttverify");
              select.attr("onchange", "mqttVerificationChange();").body([&]() {
                bool verify = cfg->isMqttBrokerVerificationEnabled();
                sender->selectOption(1, "YES", verify);
                sender->selectOption(
                    0, "NO (INSECURE, LEGACY)", !verify);
              });
            });

            sendMqttCA();

            sender->formField([&]() {
              sender->labelFor("mqttport", "Port");
              sender->numberInput("mqttport",
                                  {
                                      .min = 1,
                                      .max = 65535,
                                      .value = cfg->getMqttServerPort(),
                                      .step = 1,
                                  });
            });

            sender->formField([&]() {
              sender->labelFor("mqttauth", "Auth");
              auto select = sender->selectTag("mqttauth", "mqttauth");
              select.attr("onchange", "mAuthChanged();");
              select.body([&]() {
                sender->selectOption(0, "NO", !cfg->isMqttAuthEnabled());
                sender->selectOption(1, "YES", cfg->isMqttAuthEnabled());
              });
            });

            sender->formField([&]() {
              sender->labelFor("mqttuser", "Username");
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
              sender->labelFor("mqttpasswd", "Password (required, max 255)");
              auto input = sender->voidTag("input");
              input.attr("maxlength", 255)
                  .attr("type", "password")
                  .attr("name", "mqttpasswd")
                  .attr("id", "mqttpasswd")
                  .finish();
            }, "form-field sensitive");

            sender->formField([&]() {
              sender->labelFor("mqttprefix", "Topic prefix");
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
                sender->selectOption(0, "NO", !cfg->isMqttRetainEnabled());
                sender->selectOption(1, "YES", cfg->isMqttRetainEnabled());
              });
            });
          });
        });
}
}
}
