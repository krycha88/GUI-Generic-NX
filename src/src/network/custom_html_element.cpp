#include "custom_html_element.h"

namespace Supla {

CustomHtmlElement::CustomHtmlElement(HtmlSection section) : HtmlElement(section) {
}

CustomHtmlElement::~CustomHtmlElement() {
}

void CustomHtmlElement::sendCustom(Supla::WebSender *sender) {
}
bool CustomHtmlElement::customHandleResponse(const char *key, const char *value) {
  return false;
}

}  // namespace Supla