#include "custom_html_generator.h"
#include "../web_message.h"
#include <string.h>

namespace Supla {

const char wrapperBegin[] =
    "<div class=\"wrapper\">"
    "<div class=\"content\">";

void CustomHtmlGenerator::sendPageBegin(Supla::WebSender *sender) {
  sendHeaderBegin(sender);
  sendHeader(sender);
  sendHeaderEnd(sender);
  sendBodyBegin(sender);

  sender->send(wrapperBegin, strlen(wrapperBegin));
  sendLogo(sender);
  sender->send("<div id='loader'>Loading...</div>");
  sender->send("<div class='form' id='form_content'>");

  WebMessage::send(sender);
}

void CustomHtmlGenerator::sendPageEnd(Supla::WebSender *sender) {
  sender->send("</div></div></div>");
  sendBodyEnd(sender);
}

}  // namespace Supla