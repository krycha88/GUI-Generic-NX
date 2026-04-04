
#include <string.h>
#include <supla/network/web_sender.h>
#include <supla/storage/storage.h>
#include <supla/storage/config.h>

#include "auth_parameters.h"

namespace Supla {
namespace Html {

AuthParameters::AuthParameters() : HtmlElement(HTML_SECTION_NETWORK) {
}

AuthParameters::~AuthParameters() {
}

void AuthParameters::send(Supla::WebSender *sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    return;
  }

  sender->send("</div>");
  sender->send("<div class=\"box\">");
  sender->send("<h3>User authentication</h3>");
  char buf[128] = {};

  // ===== LOGIN =====
  sender->send("<div class=\"form-field\">");
  const char loginKey[] = "auth_user";
  sender->sendLabelFor(loginKey, "User name");
  sender->send("<input ");
  sender->sendNameAndId(loginKey);

  if (cfg->getString(Supla::AuthUserTag, buf, sizeof(buf))) {
    sender->send(" value=\"");
    sender->send(buf);
    sender->send("\"");
  }

  sender->send(">");
  sender->send("</div>");

  // ===== PASSWORD =====
  sender->send("<div class=\"form-field\">");
  const char passKey[] = "auth_pass";
  sender->sendLabelFor(passKey, "Password");
  sender->send("<input type=\"password\" ");
  sender->sendNameAndId(passKey);
  sender->send(">");
  sender->send("</div>");
}

bool AuthParameters::handleResponse(const char *key, const char *value) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    return false;
  }

  if (strcmp(key, "auth_user") == 0) {
    cfg->setString(Supla::AuthUserTag, value);
    return true;
  }
  else if (strcmp(key, "auth_pass") == 0) {
    if (strlen(value) > 0) {
      cfg->setString(Supla::AuthPasswordTag, value);
    }
    return true;
  }

  return false;
}

}  // namespace Html
}  // namespace Supla