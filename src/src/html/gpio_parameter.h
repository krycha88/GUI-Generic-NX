#pragma once

#if defined(SUPLA_RELAY) || defined(SUPLA_LIMIT_SWITCH)
#define SUPLA_GPIO_PARAMETERS
#endif

#if defined(SUPLA_GPIO_PARAMETERS) || defined(SUPLA_BUTTON)
#define SUPLA_IO_PARAMETERS
#endif

#ifdef SUPLA_IO_PARAMETERS

#include "../network/custom_html_element.h"

namespace Supla {
namespace Html {

class IoParameter : public Supla::CustomHtmlElement {
 public:
  IoParameter();

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;
};

}  // namespace Html
}  // namespace Supla

#endif  // SUPLA_IO_PARAMETERS
