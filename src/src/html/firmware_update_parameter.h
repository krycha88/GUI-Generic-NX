#pragma once
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>

#if defined(SUPLA_HTTP_UPDATE) && defined(ESP8266)
#include <ESP8266WebServer.h>
#include <ESP8266httpUpdate.h>
#include <Updater.h>
extern ESP8266WebServer server;
#endif

#if defined(SUPLA_HTTP_UPDATE) && defined(ESP32)
#include <WebServer.h>
#include <Update.h>
extern WebServer server;
#endif

namespace Supla {
namespace Html {

class FirmwareUpdateParameter : public HtmlElement {
 public:
  FirmwareUpdateParameter();

  void send(Supla::WebSender* sender) override;
  
};

}  // namespace Html
}  // namespace Supla
