#pragma once

#include <supla/network/web_sender.h>
#include <supla/tools.h>
#include "../network/custom_html_element.h"

namespace Supla {
namespace Html {

class ButtonParameter : public Supla::CustomHtmlElement {
 public:
  ButtonParameter();

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;
};

}  // namespace Html
}  // namespace Supla
