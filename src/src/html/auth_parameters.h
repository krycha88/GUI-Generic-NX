#pragma once

#include "../network/custom_html_element.h"

namespace Supla {

static const char AuthUserTag[] = "auth_user";
static const char AuthPasswordTag[] = "auth_pass";

namespace Html {

class AuthParameters : public CustomHtmlElement {
 public:
  AuthParameters();
  virtual ~AuthParameters();

  //void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla