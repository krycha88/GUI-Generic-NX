// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "../language/language.h"
#include "HLWCalibrationParameters.h"
#ifdef SUPLA_METER_CALIBRATION
#include "../sensor/CSE_7766.h"
#include "../sensor/HLW_8012.h"
#include "web_message.h"
#ifdef SUPLA_CSE7761
#include "../sensor/CSE_7761.h"
#include <math.h>
#include <supla/network/esp_web_server.h>
#endif

namespace Supla {
namespace Html {

namespace {
#ifdef SUPLA_CSE7761
constexpr char cse7761InputKey[] = "cse7761_input";
constexpr char cse7761PowerKey[] = "cse7761_power";
constexpr char cse7761CurrentKey[] = "cse7761_current";
#endif

void renderReferenceForm(Supla::WebSender *sender, bool withVoltage,
                         const Sensor::CSE_7761 *meter = nullptr) {
  Supla::sendFlash(sender, PSTR("<p>" S_HLW_LOAD_HINT "</p><form method='POST' action='/calibrate'>"));
  const char *powerKey = withVoltage ? "hlw_power" : "cse_power";
#ifdef SUPLA_CSE7761
  if (meter) {
    powerKey = cse7761PowerKey;
    sender->sendCsrfField();
    const int channels[] = {meter->calibrationChannel(0), meter->calibrationChannel(1)};
    if (channels[0] >= 0 && channels[1] >= 0) {
      labeledFieldP(sender, cse7761InputKey, PSTR(S_CHANNEL_WORD), [&]() {
        sender->selectInput(cse7761InputKey, cse7761InputKey, [&]() {
          for (uint8_t input = 0; input < 2; ++input) {
            char label[36];
            SUPLA_WEB_SNPRINTF(label, sizeof(label), S_CHANNEL_FMT " (%c)", channels[input], 'A' + input);
            sender->tag("option").attr("value", input ? "1" : "0").body(label);
          }
        });
      });
    } else {
      sender->voidTag("input").attr("type", "hidden").attr("name", cse7761InputKey)
          .attr("value", channels[1] >= 0 ? "1" : "0");
    }
  }
#endif
  labeledFieldP(sender, powerKey, PSTR(S_REF_POWER), [&]() {
    auto input = sender->voidTag("input");
    input.attr("type", "number").attr("name", powerKey).attr("id", powerKey)
        .attr("min", withVoltage ? "1" : "0").attrIf("required", !meter);
    if (!withVoltage) input.attr("step", "any");
  });
  if (withVoltage) {
    const char voltageKey[] = "hlw_voltage";
    labeledFieldP(sender, voltageKey, PSTR(S_REF_VOLTAGE), [&]() {
      sender->voidTag("input").attr("type", "number").attr("name", voltageKey)
          .attr("id", voltageKey).attr("min", "100").attr("value", "230").attrIf("required", true);
    });
  }
#ifdef SUPLA_CSE7761
  if (meter) {
    labeledFieldP(sender, cse7761CurrentKey, PSTR(S_REF_CURRENT), [&]() {
      sender->voidTag("input").attr("type", "number").attr("name", cse7761CurrentKey)
          .attr("id", cse7761CurrentKey).attr("min", "0").attr("step", "any");
    });
  }
#endif
  auto submit = sender->tag("button");
  submit.attr("type", "submit").attr("class", "btn btn-primary");
  if (withVoltage) submit.attr("name", "hlw_apply").attr("value", "1");
  submit.body(flashText(sender, PSTR(S_CALIBRATE)));
  Supla::sendFlash(sender, PSTR("</form>"));
}
}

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
#ifdef SUPLA_CSE7761
  if (cse7761) {
    Supla::sendFlash(sender, PSTR("<div class='box'><h3>CSE7761 " S_CALIBRATION_LC "</h3>"));
    renderReferenceForm(sender, false, cse7761);
    Supla::sendFlash(sender, PSTR("</div>"));
  }
#endif
}

#ifdef SUPLA_CSE7761
bool HLWCalibrationParameters::handlePost(Supla::EspWebServer *server) {
  auto *request = server->getServerPtr();
  if (!cse7761 || !request->hasArg(cse7761InputKey)) return false;
  if (!server->isCsrfTokenValid(request->arg("csrf").c_str())) {
    request->send(403, "text/plain", "Invalid CSRF token");
    return true;
  }

  const auto parseReference = [](const char *value) -> double {
    if (!*value) return 0;
    char *end;
    const double reference = strtod(value, &end);
    return end != value && !*end && reference > 0 ? reference : NAN;
  };
  const uint8_t input = request->arg(cse7761InputKey) == "0" ? 0 :
      request->arg(cse7761InputKey) == "1" ? 1 : 2;
  const double current = parseReference(request->arg(cse7761CurrentKey).c_str());
  const double power = parseReference(request->arg(cse7761PowerKey).c_str());
  if (cse7761->calibrateInput(input, current, power))
    WebMessage::success(PSTR(S_HLW_DONE));
  else
    WebMessage::error(PSTR(S_HLW_INVALID));
  request->sendHeader("Location", "/calibrate");
  request->send(303);
  return true;
}
#endif

void HLWCalibrationParameters::sendReferenceForm(Supla::WebSender *sender, bool withVoltage) {
  renderReferenceForm(sender, withVoltage);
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
