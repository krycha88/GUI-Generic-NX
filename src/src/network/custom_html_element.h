#pragma once

#include <supla/network/web_sender.h>
#include <supla/network/html_element.h>
#include <stdint.h>

namespace Supla {

class CustomHtmlElement : public HtmlElement {
 public:
  explicit CustomHtmlElement(const char *url, HtmlSection section = HTML_SECTION_FORM);
  virtual ~CustomHtmlElement() = default;

  virtual void sendCustom(Supla::WebSender *sender) = 0;
  virtual bool customHandleResponse(const char *key, const char *value);
#ifdef SUPLA_SETTINGS_PAGES
  virtual bool isSettingsPage() const { return false; }
#endif

  const char *getUrl() const {
    return url_;
  }

  static CustomHtmlElement **elements() {
    return registry;
  }

  static uint8_t count() {
    return registryCount;
  }

 private:
#ifdef SUPLA_SETTINGS_PAGES
  static constexpr uint8_t MAX_ELEMENTS = 15;
#else
  static constexpr uint8_t MAX_ELEMENTS = 8;
#endif

  const char *url_;

  static void registerElement(CustomHtmlElement *el) {
    if (registryCount < MAX_ELEMENTS) {
      registry[registryCount++] = el;
    }
  }

  static CustomHtmlElement *registry[MAX_ELEMENTS];
  static uint8_t registryCount;
};

}  // namespace Supla
