// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_DS18B20
#include <supla/network/esp_web_server.h>
#include "../language/language.h"
#include "../network/custom_html_element.h"
#include "../network/flash_web.h"
#include "../sensor/multi_ds_handler.h"

namespace Supla {
namespace Html {

class Ds18b20Page : public CustomHtmlElement {
 public:
  Ds18b20Page() : CustomHtmlElement("/ds18b20", HTML_SECTION_BUTTON_AFTER) {}
  MenuGroup getMenuGroup() const override { return MenuGroup::Hardware; }

  void send(Supla::WebSender *sender) override {
    sender->tag("a").attr("href", getUrl()).attr("class", "wide-link").body("DS18B20");
  }

  void sendCustom(Supla::WebSender *sender) override {
    auto panel = sender->tag("div");
    panel.attr("class", "box").close();
    sender->tag("h3").body("DS18B20");
    auto *handler = NxMultiDsHandler::pairingHandler();
    if (!handler) {
      sendFlash(sender, PSTR("<p>" S_DS_SETUP "</p>"));
      sender->tag("a").attr("href", "/gpio").attr("class", "wide-link")
          .body(flashText(sender, PSTR(S_GPIO_FUNCTIONS)));
      return;
    }

    const int result = handler->getPairingResult();
    if (result == SUPLA_CALCFG_PAIRINGRESULT_ONGOING) {
      sendFlash(sender, PSTR("<p>" S_DS_SEARCHING "</p>"
                             "<script>setTimeout(()=>location.reload(),1500)</script>"));
    } else {
      if (result == SUPLA_CALCFG_PAIRINGRESULT_SUCCESS)
        sendFlash(sender, PSTR("<p>" S_DS_PAIRED "</p>"));
      else if (result == SUPLA_CALCFG_PAIRINGRESULT_NO_NEW_DEVICE_FOUND)
        sendFlash(sender, PSTR("<p>" S_DS_NO_NEW "</p>"));
      else if (result == SUPLA_CALCFG_PAIRINGRESULT_RESOURCES_LIMIT_EXCEEDED)
        sendFlash(sender, PSTR("<p>" S_DS_FULL "</p>"));

      auto form = sender->tag("form");
      form.attr("method", "POST").attr("action", getUrl()).close();
      sender->sendCsrfField();
      sender->tag("button").attr("type", "submit").attr("name", "pair").attr("value", "1")
          .body(flashText(sender, PSTR(S_DS_PAIR)));
    }

    sendFlash(sender, PSTR("<table><thead><tr><th>1-Wire ROM</th><th>GPIO</th><th>"
                           S_CHANNEL_WORD "</th></tr></thead><tbody>"));
    const bool found = NxMultiDsHandler::forEachPairedSensor(
        [sender](uint8_t gpio, int channel, const char *rom) {
          char row[72];
          SUPLA_WEB_SNPRINTF(row, sizeof(row), "<tr><td>%s</td><td>%u</td><td>%d</td></tr>",
                             rom, unsigned(gpio), channel);
          sender->send(row);
        });
    if (!found) sendFlash(sender, PSTR("<tr><td colspan='3'>" S_DS_EMPTY "</td></tr>"));
    sendFlash(sender, PSTR("</tbody></table>"));
    if (found) sendFlash(sender, PSTR("<p>" S_DS_REMOVE_CLOUD "</p>"));
  }

  bool handlePost(EspWebServer *server) override {
    auto *srv = server->getServerPtr();
    if (!server->isCsrfTokenValid(srv->arg("csrf").c_str())) {
      srv->send(403);
    } else if (srv->arg("pair") != "1") {
      srv->send(400);
    } else {
      auto *handler = NxMultiDsHandler::pairingHandler();
      if (handler) handler->startPairing(nullptr, nullptr);
      srv->sendHeader("Location", getUrl());
      srv->send(303);
    }
    return true;
  }
};

}  // namespace Html
}  // namespace Supla
#endif
