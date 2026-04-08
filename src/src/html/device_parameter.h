#pragma once
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>

namespace Supla {
namespace Html {

class DeviceParameter : public Supla::HtmlElement {
 public:
  DeviceParameter();

  void send(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla