#include "firmware_update_parameter.h"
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

extern Supla::EspWebServer suplaServer;

namespace Supla {
namespace Html {

FirmwareUpdateParameter::FirmwareUpdateParameter() : HtmlElement(HTML_SECTION_FORM) {
  httpUpdater.setup(suplaServer.getServerPtr(), "/update");
}

void FirmwareUpdateParameter::send(Supla::WebSender* sender) {
    sender->send("</div>");
    sender->send("<div class=\"box\">");
    sender->send("<h3>OTA Update</h3>");
    sender->send("<div class=\"form-field\">");

    String otaUrl = String("http://") + WiFi.localIP().toString() + "/update";

    String iframe = "<iframe src='" + otaUrl + "' "
                    "style='width:100%; height:150px; border:0;' "
                    "onload=\"try { if (this.contentWindow.location.pathname != '/update') window.location.reload(); } catch(e){ window.location.reload(); }\">"
                    "</iframe>";

    sender->send(iframe.c_str());

    sender->send("</div>");
    sender->send("</div>");
    sender->send("<div>");
}

}  // namespace Html
}  // namespace Supla