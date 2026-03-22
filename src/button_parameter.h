#pragma once

#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include <supla/tools.h>

namespace Supla {
namespace Html {

class ButtonParameter : public Supla::HtmlElement {
 public:
  ButtonParameter();

  void send(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla