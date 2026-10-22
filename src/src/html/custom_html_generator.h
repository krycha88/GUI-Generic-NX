// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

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
  void sendPage(Supla::WebSender *sender, bool dataSaved = false, bool includeSessionLinks = false) override;
  void sendDataSaved(Supla::WebSender *sender) override;
  void sendForm(Supla::WebSender *sender) override;
  void sendJavascript(Supla::WebSender *sender) override;
  void sendChannelReadings(Supla::WebSender *sender);
};

}  // namespace Supla
