#pragma once

#ifdef SUPLA_ZIGBEE

#include "../network/custom_html_element.h"

namespace Supla {
namespace Html {

class ZigbeeParameter : public Supla::CustomHtmlElement {
 public:
  ZigbeeParameter();
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla

#endif
