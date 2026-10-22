// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#if defined(ARDUINO_ARCH_ESP32) && \
    (defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII))
#include "../network/flash_web.h"
#include "../language/language.h"
#include <supla/network/network.h>
#include <supla/storage/config_tags.h>
#include <supla/storage/storage.h>

namespace Supla {
namespace Html {

void SettingsEthernetParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    const char ethEn[] = "eth_en";
    uint8_t ethDisabled = 0;
    cfg->getUInt8(Supla::EthDisableTag, &ethDisabled);

    Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
    sender->tag("h3").body(flashText(sender, PSTR(S_ETHERNET_SETTINGS)));
    labeledFieldP(sender,
        ethEn,
        PSTR(S_ENABLE_ETHERNET),
        [&]() {
          sender->tag("label").body([&]() {
            sender->tag("span").attr("class", "switch").body([&]() {
              auto input = sender->voidTag("input");
              input.attr("type", "checkbox");
              input.attr("value", "on");
              input.attrIf("checked", ethDisabled == 0);
              input.attr("name", ethEn);
              input.attr("id", ethEn);
              input.finish();
              sender->tag("span").attr("class", "slider").body([]() {});
            });
          });
        },
        "form-field right-checkbox");

#ifdef SUPLA_LAN_RMII
    sendHardware(sender);
    sender->tag("h3").body(flashText(sender, PSTR(S_ETHERNET_NETWORK)));
#endif
    sendEthernetNetworkAddress(sender);
    Supla::sendFlash(sender, PSTR("</div>"));
  }
}

}
}
#endif
