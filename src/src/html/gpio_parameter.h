// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_types.h"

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
