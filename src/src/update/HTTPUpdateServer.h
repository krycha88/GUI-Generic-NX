#pragma once
#include "../network/custom_html_element.h"

#include <Arduino.h>
#include <supla/network/web_sender.h>
#include <supla/network/esp_web_server.h>

namespace Supla {
class WebSender;
}

#define HOST_BUILDER "http://gui-generic-builder-dev.supla.io/"

namespace Supla {
namespace Html {

class HTTPUpdateServer : public Supla::CustomHtmlElement {
 public:
  HTTPUpdateServer(Supla::EspWebServer *server, bool serial_debug = false);

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  void handleOnlineUpdate(bool doUpdate);

 protected:
  void successUpdateManualRefresh();

 private:
  Supla::EspWebServer *_server;
  bool _serial_output = false;

#ifdef OPTIONS_HASH
  const char *getUpdateBuilderUrl();
  char _urlBuffer[128];
  char _optionsHash[33];

#ifdef ARDUINO_ARCH_ESP8266
  void autoUpdate2Step();
  //   void setUpdaterError();
#endif

#endif  // OPTIONS_HASH

  void updateManual();
};
}  // namespace Html
}  // namespace Supla