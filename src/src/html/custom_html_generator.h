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
  void sendForm(Supla::WebSender *sender) override;
  void sendJavascript(Supla::WebSender *sender) override;
#ifdef SUPLA_CHANNEL_READINGS
  void sendChannelReadings(Supla::WebSender *sender);
#endif
};

}  // namespace Supla
