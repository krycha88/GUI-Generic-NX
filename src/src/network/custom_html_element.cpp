#include "custom_html_element.h"

namespace Supla {

CustomHtmlElement *CustomHtmlElement::registry[MAX_ELEMENTS];
uint8_t CustomHtmlElement::registryCount = 0;

CustomHtmlElement::CustomHtmlElement(const char *url, HtmlSection section) : HtmlElement(section), url_(url) {
  registerElement(this);
}

bool CustomHtmlElement::customHandleResponse(const char *key, const char *value) {
  (void)key;
  (void)value;
  return false;
}

}  // namespace Supla