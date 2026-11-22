// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../network/custom_html_element.h"

namespace Supla {
namespace Sensor {
class CSE_7766;
class HLW_8012;
}
namespace Html {

#ifdef SUPLA_METER_CALIBRATION
class HLWCalibrationParameters : public CustomHtmlElement {
 public:
  static HLWCalibrationParameters &instance();
#ifdef SUPLA_HLW8012
  Sensor::HLW_8012 *hlw = nullptr;
#endif
#ifdef SUPLA_CSE7766
  Sensor::CSE_7766 *cse = nullptr;
#endif

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  static void sendReferenceForm(Supla::WebSender *sender, bool withVoltage);

 private:
  HLWCalibrationParameters();
};
#endif

}  // namespace Html
}  // namespace Supla
