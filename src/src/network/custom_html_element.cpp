// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "custom_html_element.h"

namespace Supla {

CustomHtmlElement *CustomHtmlElement::registry[MAX_ELEMENTS];
uint8_t CustomHtmlElement::registryCount = 0;

CustomHtmlElement::CustomHtmlElement(const char *url, HtmlSection section) : HtmlElement(section), url_(url) {
  registerElement(this);
}

void CustomHtmlElement::sendMenu(Supla::WebSender *sender, MenuGroup group) {
  for (uint8_t i = 0; i < registryCount; ++i)
    if (registry[i]->getMenuGroup() == group)
      registry[i]->send(sender);
}

bool CustomHtmlElement::customHandleResponse(const char *key, const char *value) {
  (void)key;
  (void)value;
  return false;
}

}  // namespace Supla