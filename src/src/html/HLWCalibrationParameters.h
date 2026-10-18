// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../network/custom_html_element.h"

namespace Supla {
namespace Html {

class HLWCalibrationParameters : public CustomHtmlElement {
 public:
  HLWCalibrationParameters();
  virtual ~HLWCalibrationParameters();

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla