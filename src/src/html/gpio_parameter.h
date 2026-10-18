// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#if defined(SUPLA_RELAY) || defined(SUPLA_LIMIT_SWITCH) || defined(SUPLA_ROLLERSHUTTER)
#define SUPLA_GPIO_PARAMETERS
#endif

#if defined(SUPLA_GPIO_PARAMETERS) || defined(SUPLA_BUTTON) || defined(SUPLA_OUTPUT_PROTECTION) || defined(SUPLA_RGBW) || defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685) || defined(SUPLA_ADC)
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
