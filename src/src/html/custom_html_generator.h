#pragma once
#include <supla/network/html_generator.h>
#include <supla/network/web_sender.h>

namespace Supla {

class CustomHtmlGenerator : public HtmlGenerator {
 public:
  CustomHtmlGenerator() = default;
  virtual ~CustomHtmlGenerator() = default;

  virtual void sendPageBegin(Supla::WebSender *sender);
  virtual void sendPageEnd(Supla::WebSender *sender);
#ifdef SUPLA_SETTINGS_PAGES
  void sendForm(Supla::WebSender *sender) override;
  void sendJavascript(Supla::WebSender *sender) override;
#endif
};

}  // namespace Supla
