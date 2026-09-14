#include "../network/flash_web.h"
#include "HTTPUpdateServer.h"

#ifdef SUPLA_HTTP_UPDATE
#include "UpdateURL.h"
#include "UpdateBuilder.h"
#include "SuplaUpdateCommon.h"
#include "../html/web_message.h"
#include "../device/device_config.h"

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
    : Supla::CustomHtmlElement("/update", HTML_SECTION_BUTTON_AFTER), _server(server), _serial_output(serial_debug) {
  auto *nativeServer = _server->getServerPtr();

  nativeServer->on(
      "/update", HTTP_POST, [this]() { successUpdateManualRefresh(); }, [this]() { updateManual(); });

#ifdef OPTIONS_HASH
  strncpy(_optionsHash, OPTIONS_HASH, sizeof(_optionsHash) - 1);
  _optionsHash[sizeof(_optionsHash) - 1] = '\0';

  nativeServer->on("/ota/check", HTTP_POST, [this]() { handleOnlineUpdate(false); });

  nativeServer->on("/ota/update", HTTP_POST, [this]() { handleOnlineUpdate(true); });
#endif
}

/* ============================================================
 *  HTML – strona OTA
 * ============================================================ */
void HTTPUpdateServer::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type=\"button\" onclick=\"location.href='/update';\">"
      "UPDATE"
      "</button>"));
}

void HTTPUpdateServer::sendCustom(Supla::WebSender *sender) {
  if (!sender)
    return;

  Supla::sendFlash(sender, PSTR("<div class='box'>"));
  Supla::sendFlash(sender, PSTR("<h3>Firmware update</h3>"));

#ifdef ARDUINO_ARCH_ESP8266

  char buf[128];

  uint32_t flashSize = ESP.getFlashChipSize() / 1024;
  uint32_t sketchSize = ESP.getSketchSize() / 1024;
  uint32_t freeSketch = (ESP.getFreeSketchSpace() - 0x1000) / 1024;

  snprintf(buf, sizeof(buf), "<div class='info'>Flash: %u KB | Firmware: %u KB | Max OTA: %u KB</div>", flashSize, sketchSize, freeSketch);

  sender->send(buf);

#endif

#ifdef OPTIONS_HASH
  Supla::sendFlash(sender, PSTR("<h4>Online update</h4>"));

  Supla::sendFlash(sender, PSTR("<form method='POST'>"
      "<div class='update-buttons'>"
      "<button formaction='/ota/check' type='submit'>"
      "🔍 Check update"
      "</button>"
      "<button formaction='/ota/update' type='submit'>"
      "⬆ Update firmware"
      "</button>"
      "</div>"
      "</form>"));
#endif

  Supla::sendFlash(sender, PSTR("</br>"));

  Supla::sendFlash(sender, PSTR("<h4>Manual update</h4>"));
  Supla::sendFlash(sender, PSTR("<form class='update-file' "
      "method='POST' "
      "action='/update' "
      "enctype='multipart/form-data'>"
      "<input type='file' name='update' required><br>"
      "<button type='submit'>📤 Upload firmware</button>"
      "</form>"));

  Supla::sendFlash(sender, PSTR("</div>"));
}
/* ============================================================
 *  OTA przez URL
 * ============================================================ */
void HTTPUpdateServer::handleOnlineUpdate(bool doUpdate) {
#ifdef OPTIONS_HASH

  if (!_server)
    return;

  auto *nativeServer = _server->getServerPtr();

  Serial.println(F("===== OTA ONLINE ====="));

  UpdateBuilder builder(getUpdateBuilderUrl());
  auto result = builder.check();

  Serial.print(F("Update status: "));
  Serial.println(result);

  switch (result) {
    case BUILDER_UPDATE_FAILED:
      WebMessage::error("Check failed");
      break;

    case BUILDER_UPDATE_NO_UPDATES:
      WebMessage::info("No updates available");
      break;

    case BUILDER_UPDATE_WAIT:
      WebMessage::info("Builder preparing firmware...");
      break;

    case BUILDER_UPDATE_READY: {
      WebMessage::success("New firmware available");

      if (!doUpdate)
        break;

      char finalUrl[160];
#ifdef ARDUINO_ARCH_ESP8266
      snprintf(finalUrl, sizeof(finalUrl), "%s&type=gz", getUpdateBuilderUrl());
#else
      snprintf(finalUrl, sizeof(finalUrl), "%s&type=bin", getUpdateBuilderUrl());
#endif

      UpdateURL update(finalUrl);

      WebMessage::info("Downloading firmware...");

      switch (update.update()) {
        case HTTP_UPDATE_FAILED:

#ifdef ARDUINO_ARCH_ESP8266
          if (ESPhttpUpdate.getLastError() == HTTP_UE_TOO_LESS_SPACE) {
            autoUpdate2Step();
            return;
          }
#endif

          WebMessage::error("Update failed");
          break;

        case HTTP_UPDATE_NO_UPDATES:
          WebMessage::info("No updates available");
          break;

        case HTTP_UPDATE_OK:
          WebMessage::success("Update successful. Rebooting...");
          SuplaDevice.scheduleSoftRestart(5000);
          nativeServer->sendHeader(F("Refresh"), F("6; url=/update"));
          break;
      }
    } break;

    default:
      Serial.println(F("UNKNOWN STATUS"));
      WebMessage::error("Unknown update status");
      break;
  }

  // zawsze redirect
  nativeServer->sendHeader("Location", "/update", true);
  nativeServer->send(303, "text/plain", "");

#endif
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
  nativeServer->sendHeader("Location", "/update", true);
  nativeServer->send(303, "text/plain", "");
  nativeServer->sendHeader(F("Refresh"), F("6; url=/update"));
}

#if defined(ARDUINO_ARCH_ESP8266) && defined(OPTIONS_HASH)

void HTTPUpdateServer::autoUpdate2Step() {
#define MAX_SSID     32
#define MAX_PASSWORD 64
#define MAX_HASH     33
#define MAX_URL      64

  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  struct __attribute__((packed)) Settings {
    char SSID[MAX_SSID];
    char PASS[MAX_PASSWORD];
    char HASH[MAX_HASH];
    char URL[MAX_URL];
    int8_t CFG_LED;
  } settings;

  memset(&settings, 0, sizeof(settings));

  char bufSSID[MAX_SSID] = {0};
  char bufPASS[MAX_PASSWORD] = {0};

  cfg->getWiFiSSID(bufSSID);
  cfg->getWiFiPassword(bufPASS);

  strncpy(settings.SSID, bufSSID, MAX_SSID - 1);
  strncpy(settings.PASS, bufPASS, MAX_PASSWORD - 1);
  strncpy(settings.HASH, _optionsHash, MAX_HASH - 1);

  snprintf(settings.URL, MAX_URL, "%s", HOST_BUILDER);

  settings.CFG_LED = getChannelGpio(CHANNEL_LED, 1);

  if (settings.CFG_LED < 0) {
    settings.CFG_LED = getChannelGpio(CHANNEL_LED_INVERTED, 1);
  }

  Serial.println(F("=== EEPROM DEBUG ==="));
  Serial.printf("SSID: %s\n", settings.SSID);
  Serial.printf("URL : %s\n", settings.URL);
  Serial.printf("SIZE: %d\n", sizeof(settings));

  const unsigned int address = 800;

  EEPROM.begin(1024);
  EEPROM.put(address, settings);

  if (!EEPROM.commit()) {
    Serial.println(F("EEPROM commit FAILED"));
    return;
  }

  Serial.println(F("EEPROM saved OK"));

  Serial.println(F("Starting 2-step OTA update"));

  char urlBuffer[128];
  snprintf(urlBuffer, sizeof(urlBuffer), "%sfiles/AutoUploader.bin", HOST_BUILDER);

  UpdateURL update(urlBuffer);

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

#ifdef OPTIONS_HASH
const char *HTTPUpdateServer::getUpdateBuilderUrl() {
#ifdef BUILDER_TEST
  snprintf(_urlBuffer, sizeof(_urlBuffer), "%stest.php?firmware=%s", HOST_BUILDER, _optionsHash);
#else
  snprintf(_urlBuffer, sizeof(_urlBuffer), "%s?firmware=%s", HOST_BUILDER, _optionsHash);
#endif
  return _urlBuffer;
}
#endif  // OPTIONS_HASH
}  // namespace Html
}  // namespace Supla
#endif  // SUPLA_HTTP_UPDATE
