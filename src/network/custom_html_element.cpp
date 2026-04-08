#include "custom_html_element.h"

namespace Supla {

CustomHtmlElement::CustomHtmlElement(HtmlSection section) : HtmlElement(section) {
}

CustomHtmlElement::~CustomHtmlElement() {
}

bool CustomHtmlElement::customHandleResponse(const char *key, const char *value) {
  return false;
}

}  // namespace Supla