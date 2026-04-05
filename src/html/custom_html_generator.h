#pragma once
#include <supla/network/web_sender.h>
#include <supla/network/html_generator.h>

namespace Supla {

class CustomHtmlGenerator : public HtmlGenerator {
 public:
  CustomHtmlGenerator() = default;

  virtual void sendPageBegin(Supla::WebSender *sender);
  virtual void sendPageEnd(Supla::WebSender *sender);
};

}  // namespace Supla