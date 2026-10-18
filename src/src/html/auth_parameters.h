// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../network/custom_html_element.h"
#include "../network/esp_web_server_auth.h"

namespace Supla {

static const char AuthUserTag[] = "auth_user";
static const char AuthPasswordTag[] = "auth_pass";

namespace Html {

class AuthParameters : public CustomHtmlElement {
 public:
  explicit AuthParameters(Supla::EspWebServerAuth *server);
  virtual ~AuthParameters();

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  Supla::EspWebServerAuth *server = nullptr;
};

}  // namespace Html
}  // namespace Supla