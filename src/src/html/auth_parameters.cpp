// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "auth_parameters.h"
#include "../language/language.h"

#include <supla/network/web_sender.h>
#include <supla/storage/storage.h>
#include <supla/storage/config.h>

#include <cstring>

namespace Supla {
namespace Html {

AuthParameters::AuthParameters(Supla::EspWebServerAuth *server)
    : CustomHtmlElement("/setup", HTML_SECTION_BUTTON_BEFORE), server(server) {
}

AuthParameters::~AuthParameters() {
}

void AuthParameters::send(Supla::WebSender *sender) {
  (void)(sender);
  // sender->send(
  //     "<button type=\"button\" onclick=\"location.href='/auth';\">"
  //     "USER AUTH"
  //     "</button>");
}

void AuthParameters::sendCustom(Supla::WebSender *sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    return;
  }

  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>" S_USER_AUTHENTICATION "</h3>"));

  Supla::sendFlash(sender, PSTR("<form method='POST' action='/setup'>"));

  char buf[128] = {};

  // ===== LOGIN =====
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
  const char loginKey[] = "auth_user";
  labelForP(sender, loginKey, PSTR(S_USER_NAME));
  Supla::sendFlash(sender, PSTR("<input "));
  sender->sendNameAndId(loginKey);

  if (cfg->getString(Supla::AuthUserTag, buf, sizeof(buf))) {
    Supla::sendFlash(sender, PSTR(" value=\""));
    sender->sendSafe(buf);
    Supla::sendFlash(sender, PSTR("\""));
  }

  Supla::sendFlash(sender, PSTR(">"));
  Supla::sendFlash(sender, PSTR("</div>"));

  // ===== PASSWORD =====
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
  const char passKey[] = "auth_pass";
  labelForP(sender, passKey, PSTR(S_PASSWORD));
  Supla::sendFlash(sender, PSTR("<input type=\"password\" "));
  sender->sendNameAndId(passKey);
  Supla::sendFlash(sender, PSTR(">"));
  Supla::sendFlash(sender, PSTR("</div>"));

  // ===== SAVE BUTTON =====
  Supla::sendFlash(sender, PSTR("</div>"));
  Supla::sendFlash(sender, PSTR("<button type='submit'>" S_SAVE "</button>"));

  Supla::sendFlash(sender, PSTR("</form>"));
}

bool AuthParameters::handleResponse(const char *key, const char *value) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    return false;
  }

  if (!strcmp(key, "auth_user")) {
    cfg->setString(Supla::AuthUserTag, value);
    return true;
  }
  else if (!strcmp(key, "auth_pass")) {
    if (strlen(value) > 0) {
      cfg->setString(Supla::AuthPasswordTag, value);
    }
    return true;
  }

  return false;
}

void AuthParameters::onProcessingEnd() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    return;
  }

  cfg->saveWithDelay(1000);

  if (server) {
    char user[32] = {};
    char pass[64] = {};
    cfg->getString(Supla::AuthUserTag, user, sizeof(user));
    cfg->getString(Supla::AuthPasswordTag, pass, sizeof(pass));
    server->setAuth(user, pass);
  }
}

}  // namespace Html
}  // namespace Supla