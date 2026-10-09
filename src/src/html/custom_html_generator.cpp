#include "../network/flash_web.h"
#include "custom_html_generator.h"
#include "web_message.h"
#include "settings_pages.h"

namespace Supla {

void CustomHtmlGenerator::sendForm(Supla::WebSender *sender) {
  Html::SettingsPage::sendGeneral(sender);
  for (auto element = HtmlElement::begin(); element; element = element->next()) {
    if (element->section == HTML_SECTION_BUTTON_BEFORE || element->section == HTML_SECTION_BUTTON_AFTER)
      element->send(sender);
  }
  auto form = sender->tag("form");
  form.attr("method", "post").attr("action", "/").close();
  sender->sendCsrfField();
  Supla::sendFlash(sender, PSTR("<button type=\"submit\" name=\"rbt\" value=\"1\">RESTART</button>"));
  form.end();
}


const char wrapperBegin[] PROGMEM =
    "<div class=\"wrapper\">"
    "<div class=\"content\">";

void CustomHtmlGenerator::sendPageBegin(Supla::WebSender *sender) {
  sendHeaderBegin(sender);
  sendHeader(sender);
  sendHeaderEnd(sender);
  sendBodyBegin(sender);

  Supla::sendFlash(sender, wrapperBegin);
  sendLogo(sender);
  Supla::sendFlash(sender, PSTR("<div id='loader'>Loading...</div>"));

  Supla::sendFlash(sender, PSTR("<div class='form' id='form_content'>"));
  sendDeviceInfo(sender);

  WebMessage::send(sender);
}

void CustomHtmlGenerator::sendPageEnd(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type=\"button\" onclick=\"location.href='/';\">"
      "HOME"
      "</button>"));
  Supla::sendFlash(sender, PSTR("</div></div></div>"));
  sendBodyEnd(sender);
}

}  // namespace Supla
