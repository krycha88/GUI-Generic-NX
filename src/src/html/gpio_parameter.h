#pragma once

#if defined(SUPLA_RELAY) || defined(SUPLA_LIMIT_SWITCH)
#define SUPLA_GPIO_PARAMETERS
#endif

#ifdef SUPLA_GPIO_PARAMETERS

#include "../network/custom_html_element.h"

namespace Supla {
namespace Html {

class GpioParameter : public Supla::CustomHtmlElement {
 public:
  GpioParameter();

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla

#endif  // SUPLA_GPIO_PARAMETERS
