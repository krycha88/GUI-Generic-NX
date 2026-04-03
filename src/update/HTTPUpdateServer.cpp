#include "HTTPUpdateServer.h"
#include "UpdateURL.h"
#include "UpdateBuilder.h"
#include "SuplaUpdateCommon.h"
#include "../web_message.h"

#include <supla/network/html_element.h>
#include <SuplaDevice.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <EEPROM.h>

#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266httpUpdate.h>
#else
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#endif

#include <supla/network/web_server.h>

namespace Supla {
namespace Html {
HTTPUpdateServer::HTTPUpdateServer(Supla::EspWebServer *server, bool serial_debug)
    : Supla::HtmlElement(HTML_SECTION_BUTTON_AFTER), _server(server), _serial_output(serial_debug) {
#ifdef OPTIONS_HASH
  _optionsHash = String(OPTIONS_HASH);
#endif
  auto *nativeServer = _server->getServerPtr();

  nativeServer->on(
      "/update", HTTP_POST, [this]() { successUpdateManualRefresh(); },  // final handler
      [this]() { updateManual(); }                                       // upload handler
  );
}

/* ============================================================
 *  HTML – strona OTA
 * ============================================================ */
void HTTPUpdateServer::send(Supla::WebSender *sender) {
  if (!sender)
    return;

  sender->send("</form>");

  sender->send("<div class='box'>");
  sender->send("<h3>Firmware update</h3>");

#ifdef OPTIONS_HASH
  sender->send("<div class='update-section'>");
  sender->send("<h4>Online update</h4>");

  sender->send("<form method='POST'>");
  sender->send(
      "<div class='update-buttons'>"
      "<button type='submit' name='otaAction' value='check'>"
      "🔍 Check update"
      "</button>"
      "<button type='submit' name='otaAction' value='update'>"
      "⬆ Update firmware"
      "</button>"
      "</div>");
  sender->send("</form>");
  sender->send("</div>");
#endif

  sender->send("<hr>");

  sender->send("<div class='update-section'>");
  sender->send("<h4>Manual update</h4>");
  sender->send(
      "<form class='update-file' method='POST' action='/update' enctype='multipart/form-data'>"
      "<input type='file' name='update' required><br>"
      "<button type='submit'>📤 Upload firmware</button>"
      "</form>");
  sender->send("</div>");

  sender->send("</div>");
}

/* ============================================================
 *  OTA przez URL
 * ============================================================ */
bool HTTPUpdateServer::handleResponse(const char *key, const char *value) {
  if (!key || !value)
    return false;

  if (strcmp(key, "otaAction") != 0)
    return false;

  Serial.println(F("===== OTA ACTION ====="));
  Serial.print(F("Action: "));
  Serial.println(value);

#ifdef OPTIONS_HASH
  bool doUpdate = strcmp(value, "update") == 0;
  bool doCheck = strcmp(value, "check") == 0;

  if (!doUpdate && !doCheck)
    return false;

  UpdateBuilder builder(getUpdateBuilderUrl());

  auto result = builder.check();

  switch (result) {
    case BUILDER_UPDATE_FAILED:
      Serial.println(F("Check failed"));
      WebMessage::error("Check failed");
      return true;

    case BUILDER_UPDATE_NO_UPDATES:
      Serial.println(F("No updates available"));
      WebMessage::info("No updates available");
      return true;

    case BUILDER_UPDATE_WAIT:
      Serial.println(F("Builder preparing firmware"));
      WebMessage::info("Builder preparing firmware...");
      return true;

    case BUILDER_UPDATE_READY:
      Serial.println(F("Firmware ready"));
      WebMessage::success("New firmware available");

      if (!doUpdate)
        return true;

      break;
  }

  Serial.println(F("Starting OTA update"));

#ifdef ARDUINO_ARCH_ESP8266
  UpdateURL update(getUpdateBuilderUrl() + "&type=gz");
#else
  UpdateURL update(getUpdateBuilderUrl() + "&type=bin");
#endif

  WebMessage::info("Downloading firmware...");

  switch (update.update()) {
    case HTTP_UPDATE_FAILED:

#ifdef ARDUINO_ARCH_ESP8266
      Serial.printf_P(PSTR("HTTP_UPDATE_FAILD Error (%d): %s\n"), ESPhttpUpdate.getLastError(), ESPhttpUpdate.getLastErrorString().c_str());

      if (ESPhttpUpdate.getLastError() == HTTP_UE_TOO_LESS_SPACE) {
        Serial.println(F("Not enough space - 2 step update"));
        autoUpdate2Step();
        return true;
      }

#else
      Serial.printf("HTTP_UPDATE_FAILD Error (%d): %s\n", httpUpdate.getLastError(), httpUpdate.getLastErrorString().c_str());
#endif

      WebMessage::error("Update failed");
      break;

    case HTTP_UPDATE_NO_UPDATES:
      Serial.println(F("HTTP_UPDATE_NO_UPDATES"));
      break;

    case HTTP_UPDATE_OK:
      Serial.println(F("HTTP_UPDATE_OK"));
      WebMessage::success("Update successful. Rebooting...");
      SuplaDevice.scheduleSoftRestart(5000);
      break;
  }

  return true;

#endif

  return false;
}
/* ============================================================
 *  OTA – upload pliku
 * ============================================================ */
void HTTPUpdateServer::updateManual() {
  if (!_server)
    return;

  auto *nativeServer = _server->getServerPtr();
  if (!nativeServer)
    return;

  HTTPUpload &upload = nativeServer->upload();

  switch (upload.status) {
    case UPLOAD_FILE_START: {
      WebMessage::info("Uploading firmware...");

      if (_serial_output)
        Serial.setDebugOutput(true);

      uint32_t maxSpace = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;

      if (!Update.begin(maxSpace)) {
        WebMessage::error("Cannot begin update");
        Update.printError(Serial);
      }

      break;
    }

    case UPLOAD_FILE_WRITE:

      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
        WebMessage::error("Write error");
      }

      break;

    case UPLOAD_FILE_END:

      if (Update.end(true)) {
        WebMessage::success("Update complete. Rebooting...");
        // SuplaDevice.scheduleSoftRestart(5000);
      }
      else {
        WebMessage::error("Update failed");
        Update.printError(Serial);
      }

      if (_serial_output)
        Serial.setDebugOutput(false);

      break;

    case UPLOAD_FILE_ABORTED:

      Update.end();
      WebMessage::error("Update aborted");
      break;
  }
}

/* ============================================================
 *  Po poprawnym uploadzie
 * ============================================================ */
void HTTPUpdateServer::successUpdateManualRefresh() {
  auto *nativeServer = _server->getServerPtr();

  WebMessage::success("Firmware uploaded. Rebooting...");
  SuplaDevice.scheduleSoftRestart(5000);
  nativeServer->sendHeader("Location", "/", true);
  nativeServer->send(303, "text/plain", "");
  nativeServer->sendHeader(F("Refresh"), F("6; url=/"));
}

#ifdef ARDUINO_ARCH_ESP8266

void HTTPUpdateServer::autoUpdate2Step() {
#define MAX_HASH     33
#define MAX_SSID     32
#define MAX_PASSWORD 64

  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  char bufSSID[MAX_SSID] = {};
  char bufPASS[MAX_PASSWORD] = {};
  char bufHASH[MAX_HASH] = {};

  struct {
    char SSID[MAX_SSID] = "";
    char PASS[MAX_PASSWORD] = "";
    char HASH[MAX_HASH] = "";
    int CFG_LED = -1;
  } settings;

  cfg->getWiFiSSID(bufSSID);
  cfg->getWiFiPassword(bufPASS);

  strncpy(settings.SSID, bufSSID, MAX_SSID);
  strncpy(settings.PASS, bufPASS, MAX_PASSWORD);

  strncpy(bufHASH, _optionsHash.c_str(), MAX_HASH);
  strncpy(settings.HASH, bufHASH, MAX_HASH);

  strncpy(settings.HASH, _optionsHash.c_str(), MAX_HASH);

  // if (ConfigESP->getGpio(FUNCTION_CFG_LED) != OFF_GPIO) {
  //   settings.CFG_LED = ConfigESP->getGpio(FUNCTION_CFG_LED);
  // }

  const unsigned int address = 800;
  EEPROM.begin(1024);
  EEPROM.put(address, settings);
  EEPROM.commit();
  EEPROM.end();

  Serial.println(F("Starting 2-step OTA update"));

  // tutaj poprawka
  String url = String(HOST_BUILDER) + "files/AutoUploader.bin";
  UpdateURL update(url.c_str());

  WebMessage::info("Preparing 2-step update...");

  switch (update.update()) {
    case HTTP_UPDATE_FAILED:

      Serial.printf_P(PSTR("HTTP_UPDATE_FAILD Error (%d): %s\n"), ESPhttpUpdate.getLastError(), ESPhttpUpdate.getLastErrorString().c_str());

      if (ESPhttpUpdate.getLastError() == HTTP_UE_TOO_LESS_SPACE) {
        Serial.println(F("Still not enough space"));
        WebMessage::error("Not enough space for update");
        return;
      }

      WebMessage::error("2-step update failed");
      break;

    case HTTP_UPDATE_NO_UPDATES:

      Serial.println(F("No updates"));
      WebMessage::info("No updates available");
      break;

    case HTTP_UPDATE_OK:

      Serial.println(F("2-step uploader installed"));
      WebMessage::success("2-step updater installed. Rebooting...");

      SuplaDevice.scheduleSoftRestart(5000);
      break;
  }
}

#endif

String HTTPUpdateServer::getUpdateBuilderUrl() {
#ifdef BUILDER_TEST
  return String(HOST_BUILDER) + "test.php?firmware=" + _optionsHash;
#else
  return String(HOST_BUILDER) + "?firmware=" + _optionsHash;
#endif
}
}  // namespace Html
}  // namespace Supla