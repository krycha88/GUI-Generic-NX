// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "../language/language.h"
#include "HLWCalibrationParameters.h"

namespace Supla {
namespace Html {

HLWCalibrationParameters::HLWCalibrationParameters() : CustomHtmlElement("aa", HTML_SECTION_BUTTON_AFTER) {
}

HLWCalibrationParameters::~HLWCalibrationParameters() {
}

void HLWCalibrationParameters::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type=\"button\" class=\"btn btn-primary\" onclick=\"location.href='/calibrate';\">"
      S_CALIBRATE_ENERGY_BTN
      "</button>"));
}

void HLWCalibrationParameters::sendCustom(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>HLW8012 / BL0937 calibration</h3>"));

  Supla::sendFlash(sender, PSTR("<form method='POST' action='/'>"));

  char buf[32] = {};

  // ===== POWER =====
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
  const char pKey[] = "hlw_power";
  labelForP(sender, pKey, PSTR(S_REF_POWER));
  Supla::sendFlash(sender, PSTR("<input type='number' "));
  sender->sendNameAndId(pKey);
  Supla::sendFlash(sender, PSTR(">"));
  Supla::sendFlash(sender, PSTR("</div>"));

  // ===== VOLTAGE =====
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
  const char vKey[] = "hlw_voltage";
  labelForP(sender, vKey, PSTR(S_REF_VOLTAGE));
  Supla::sendFlash(sender, PSTR("<input type='number' "));
  sender->sendNameAndId(vKey);
  Supla::sendFlash(sender, PSTR(">"));
  Supla::sendFlash(sender, PSTR("</div>"));

  // ===== BUTTON =====
  Supla::sendFlash(sender, PSTR("<button type='submit'>" S_CALIBRATE "</button>"));

  Supla::sendFlash(sender, PSTR("</form>"));
  Supla::sendFlash(sender, PSTR("</div>"));
}

bool HLWCalibrationParameters::handleResponse(const char *key, const char *value) {
  //   auto cfg = Supla::Storage::ConfigInstance();
  //   if (!cfg)
  //     return false;

  //   if (!strcmp(key, "hlw_power")) {
  //     powerRef = atof(value);
  //     return true;
  //   }

  //   if (!strcmp(key, "hlw_voltage")) {
  //     voltageRef = atof(value);
  //     return true;
  //   }

  return false;
}
}  // namespace Html
}  // namespace Supla