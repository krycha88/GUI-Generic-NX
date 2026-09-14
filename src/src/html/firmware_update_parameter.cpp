#include "../network/flash_web.h"
#include "../network/esp_web_server_auth.h"
#include "firmware_update_parameter.h"

#ifdef SUPLA_HTTP_UPDATE
#include <supla/network/esp_web_server.h>

#ifdef ARDUINO_ARCH_ESP32
#include <HTTPUpdateServer.h>
#include <WiFi.h>
HTTPUpdateServer httpUpdater;
#else
#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266WiFi.h>
ESP8266HTTPUpdateServer httpUpdater;
#endif

extern Supla::EspWebServerAuth authServer;

namespace Supla {
namespace Html {

FirmwareUpdateParameter::FirmwareUpdateParameter() : HtmlElement(HTML_SECTION_FORM) {
  httpUpdater.setup(authServer.getServerPtr(), "/update");
}

void FirmwareUpdateParameter::send(Supla::WebSender* sender) {
  Supla::sendFlash(sender, PSTR("</div>"));
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>OTA Update</h3>"));
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));

  IPAddress ip = (WiFi.getMode() & WIFI_AP) ? WiFi.softAPIP() : WiFi.localIP();

  char iframe[512];

  snprintf(
      iframe,
      sizeof(iframe),
      "<iframe src='http://%u.%u.%u.%u/update' "
      "style='width:100%%; height:150px; border:0;' "
      "onload=\"try { "
      "if (this.contentWindow.location.pathname != '/update') "
      "window.top.location.reload(); "
      "} catch(e) {}\">"
      "</iframe>",
      ip[0], ip[1], ip[2], ip[3]);

  sender->send(iframe);

  Supla::sendFlash(sender, PSTR("</div>"));
  Supla::sendFlash(sender, PSTR("</div>"));
  Supla::sendFlash(sender, PSTR("<div>"));
}

}  // namespace Html
}  // namespace Supla
#endif  // SUPLA_HTTP_UPDATE
