// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "../language/language.h"
#include "HLWCalibrationParameters.h"
#ifdef SUPLA_METER_CALIBRATION
#include "../sensor/CSE_7766.h"
#include "../sensor/HLW_8012.h"
#include "web_message.h"

namespace Supla {
namespace Html {

HLWCalibrationParameters::HLWCalibrationParameters() : CustomHtmlElement("/calibrate", HTML_SECTION_BUTTON_AFTER) {
}

HLWCalibrationParameters &HLWCalibrationParameters::instance() {
  static HLWCalibrationParameters page;
  return page;
}

void HLWCalibrationParameters::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type=\"button\" class=\"btn btn-primary\" onclick=\"location.href='/calibrate';\">"
      S_CALIBRATE_ENERGY_BTN
      "</button>"));
}

void HLWCalibrationParameters::sendCustom(Supla::WebSender *sender) {
#ifdef SUPLA_HLW8012
  if (hlw) hlw->sendCustom(sender);
#endif
#ifdef SUPLA_CSE7766
  if (cse) {
    Supla::sendFlash(sender, PSTR("<div class='box'><h3>CSE7766 / CSE7759B " S_CALIBRATION_LC "</h3>"));
    sendReferenceForm(sender, false);
    Supla::sendFlash(sender, PSTR("</div>"));
  }
#endif
}

void HLWCalibrationParameters::sendReferenceForm(Supla::WebSender *sender, bool withVoltage) {
  Supla::sendFlash(sender, PSTR("<p>" S_HLW_LOAD_HINT "</p><form method='POST' action='/calibrate'>"));
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
  const char *pKey = withVoltage ? "hlw_power" : "cse_power";
  labelForP(sender, pKey, PSTR(S_REF_POWER));
  Supla::sendFlash(sender, withVoltage ? PSTR("<input type='number' min='1' ")
                                      : PSTR("<input type='number' min='0' step='any' "));
  sender->sendNameAndId(pKey);
  Supla::sendFlash(sender, PSTR(" required></div>"));

  if (withVoltage) {
    Supla::sendFlash(sender, PSTR("<div class='form-field'>"));
    const char vKey[] = "hlw_voltage";
    labelForP(sender, vKey, PSTR(S_REF_VOLTAGE));
    Supla::sendFlash(sender, PSTR("<input type='number' min='100' "));
    sender->sendNameAndId(vKey);
    Supla::sendFlash(sender, PSTR(" value='230' required></div>"));
  }

  Supla::sendFlash(sender, PSTR("<button type='submit' class='btn btn-primary'"));
  if (withVoltage) Supla::sendFlash(sender, PSTR(" name='hlw_apply' value='1'"));
  Supla::sendFlash(sender, PSTR(">" S_CALIBRATE "</button></form>"));
}

bool HLWCalibrationParameters::handleResponse(const char *key, const char *value) {
#ifdef SUPLA_CSE7766
  if (cse && !strcmp(key, "cse_power")) {
    char *end;
    const double reference = strtod(value, &end);
    if (*end == '\0' && cse->calibratePower(reference))
      WebMessage::success(PSTR(S_HLW_DONE));
    else
      WebMessage::error(PSTR(S_HLW_INVALID));
    return true;
  }
#endif
#ifdef SUPLA_HLW8012
  if (hlw) return hlw->handleResponse(key, value);
#endif
  return false;
}
}  // namespace Html
}  // namespace Supla
#endif
