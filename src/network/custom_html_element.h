#pragma once

#include <supla/network/web_sender.h>
#include <supla/network/html_element.h>

namespace Supla {

class CustomHtmlElement : public HtmlElement {
 public:
  explicit CustomHtmlElement(HtmlSection section = HTML_SECTION_FORM);
  virtual ~CustomHtmlElement();

  virtual void sendCustom(Supla::WebSender *sender) = 0;
  virtual bool customHandleResponse(const char *key, const char *value);
};

}  // namespace Supla