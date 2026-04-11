#pragma once

#include <supla/network/web_sender.h>
#include <supla/network/html_element.h>
#include <stddef.h>

namespace Supla {

class CustomHtmlElement : public HtmlElement {
 public:
  explicit CustomHtmlElement(const char *url, HtmlSection section = HTML_SECTION_FORM);
  virtual ~CustomHtmlElement();

  virtual void sendCustom(Supla::WebSender *sender) = 0;
  virtual bool customHandleResponse(const char *key, const char *value);

  const char *getUrl() const {
    return url_;
  }

  static CustomHtmlElement **elements() {
    return registry;
  }

  static size_t count() {
    return registryCount;
  }

 private:
  const char *url_;

  static void registerElement(CustomHtmlElement *el) {
    registry[registryCount++] = el;
  }

  static CustomHtmlElement *registry[10];
  static size_t registryCount;
};

}  // namespace Supla