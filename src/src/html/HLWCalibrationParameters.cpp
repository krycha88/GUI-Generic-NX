#include "HLWCalibrationParameters.h"

namespace Supla {
namespace Html {

HLWCalibrationParameters::HLWCalibrationParameters() : CustomHtmlElement("aa", HTML_SECTION_BUTTON_AFTER) {
}

HLWCalibrationParameters::~HLWCalibrationParameters() {
}

void HLWCalibrationParameters::send(Supla::WebSender *sender) {
  sender->send(
      "<button type=\"button\" class=\"btn btn-primary\" onclick=\"location.href='/calibrate';\">"
      "CALIBRATE ENERGY"
      "</button>");
}

void HLWCalibrationParameters::sendCustom(Supla::WebSender *sender) {
  sender->send("<div class=\"box\">");
  sender->send("<h3>HLW8012 / BL0937 calibration</h3>");

  sender->send("<form method='POST' action='/'>");

  char buf[32] = {};

  // ===== POWER =====
  sender->send("<div class=\"form-field\">");
  const char pKey[] = "hlw_power";
  sender->sendLabelFor(pKey, "Reference power (W)");
  sender->send("<input type='number' ");
  sender->sendNameAndId(pKey);
  sender->send(">");
  sender->send("</div>");

  // ===== VOLTAGE =====
  sender->send("<div class=\"form-field\">");
  const char vKey[] = "hlw_voltage";
  sender->sendLabelFor(vKey, "Reference voltage (V)");
  sender->send("<input type='number' ");
  sender->sendNameAndId(vKey);
  sender->send(">");
  sender->send("</div>");

  // ===== BUTTON =====
  sender->send("<button type='submit'>Calibrate</button>");

  sender->send("</form>");
  sender->send("</div>");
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