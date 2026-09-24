#pragma once

#include "../device/device_config.h"
#include "../device/gpio_board_profiles.h"
#include "tasmota_functions.h"

#include <Arduino.h>
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include "../network/custom_html_element.h"

namespace Supla {
namespace Html {
class TemplateParameter : public Supla::CustomHtmlElement {
 public:
  TemplateParameter(Supla::CustomHtmlElement *backupPage = nullptr,
      Supla::CustomHtmlElement *updatePage = nullptr);
  int getOrCreateTemplateGroup(int base, int gpioJSON);
  int getFunctionIndexFromEnum(int id);
  uint8_t getGPIO(uint8_t gpio);
  GpioFunction mapTemplateToFunction(int id);
  int mapFunctionToTemplate(const ChannelConfig &channel);
  void configureDefaultLadder(int gpio);
  void sendTemplateJson(Supla::WebSender *sender);
  void applyTemplateToChannels(const char *board);
  int convertOldToNew(int oldId);
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;

 private:
  Supla::CustomHtmlElement *backupPage;
  Supla::CustomHtmlElement *updatePage;
};

}  // namespace Html
}  // namespace Supla
