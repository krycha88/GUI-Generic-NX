// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "HTTPUpdateServer.h"

#ifdef SUPLA_HTTP_UPDATE
#include "UpdateURL.h"
#include "UpdateBuilder.h"
#include "SuplaUpdateCommon.h"
#include "../device/device_config.h"
#include "../html/web_message.h"
#include <supla/network/html_element.h>
#include <supla/log_wrapper.h>
#include <SuplaDevice.h>

#ifdef ARDUINO_ARCH_ESP8266
#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266httpUpdate.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#else
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <esp_ota_ops.h>
#endif

#include <supla/network/web_server.h>
#include "ota_contract.h"

#define OTA_STAGE2_URL OTA_BUILDER_URL "files/Stage2FirmwareUpdater.bin.gz"

// _urlBuffer: OTA_BUILDER_URL + "test.php?firmware=" + 32-char hash + NUL
static_assert(sizeof(OTA_BUILDER_URL) + 18 + 32 <= 128, "OTA_BUILDER_URL is too long");
// ParseURL::host[64]
static_assert(sizeof(OTA_BUILDER_HOST) <= 64, "OTA_BUILDER_HOST is too long");

namespace Supla {
namespace Html {
#ifdef ARDUINO_ARCH_ESP8266
static bool getStage2ActivityLedGpio(uint8_t *gpio) {
  if (!gpio) return false;

  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const ChannelConfig &channel = config.channels[i];
    if (channelBase(channel.type) == CHANNEL_STATUS_LED &&
        channel.gpio >= 0 && channel.gpio <= 16) {
      *gpio = static_cast<uint8_t>(channel.gpio);
      return true;
    }
  }

  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const ChannelConfig &channel = config.channels[i];
    if (channel.group == 1 && channelBase(channel.type) == CHANNEL_LED &&
        channel.gpio >= 0 && channel.gpio <= 16) {
      *gpio = static_cast<uint8_t>(channel.gpio);
      return true;
    }
  }

  return false;
}

static bool saveBuilderStage2Contract(const char *optionsHash) {
  SUPLA_LOG_DEBUG("Stage2 contract generation started");
  auto *config = Supla::Storage::ConfigInstance();
  if (!config || !optionsHash) return false;

  OtaStage2Settings settings = {};
  if (!config->getWiFiSSID(settings.ssid) || !settings.ssid[0] ||
      !config->getWiFiPassword(settings.password) ||
      !getStage2ActivityLedGpio(&settings.activity_led_gpio)) return false;
  snprintf(settings.options_hash, sizeof(settings.options_hash), "%s", optionsHash);
  snprintf(settings.builder_url, sizeof(settings.builder_url), "%s", OTA_BUILDER_URL);
  snprintf(settings.board_id, sizeof(settings.board_id), "%s", OTA_STAGE2_TARGET_BOARD_ID);
  snprintf(settings.profile_id, sizeof(settings.profile_id), "%s", OTA_STAGE2_TARGET_PROFILE_ID);
  settings.flags = OTA_STAGE2_FLAG_RECOVERY_ONLY;
  otaStage2Finalize(&settings);
  SUPLA_LOG_DEBUG("Stage2 contract fields and CRC prepared");

  const uint8_t *data = reinterpret_cast<const uint8_t *>(&settings);
  for (size_t i = 0; i < sizeof(settings); ++i) EEPROM.write(OTA_STAGE2_EEPROM_OFFSET + i, data[i]);
  if (!EEPROM.commit()) return false;
  SUPLA_LOG_DEBUG("Stage2 contract written to flash");

  OtaStage2Settings verified = {};
  uint8_t *verifiedData = reinterpret_cast<uint8_t *>(&verified);
  for (size_t i = 0; i < sizeof(verified); ++i) verifiedData[i] = EEPROM.read(OTA_STAGE2_EEPROM_OFFSET + i);
  if (!otaStage2RequiredFieldsAreValid(&verified) ||
      !(verified.flags & OTA_STAGE2_FLAG_RECOVERY_ONLY) ||
      strcmp(verified.options_hash, optionsHash) != 0 ||
      strcmp(verified.builder_url, OTA_BUILDER_URL) != 0 ||
      verified.activity_led_gpio != settings.activity_led_gpio) return false;
  SUPLA_LOG_DEBUG("Stage2 contract verification successful");
  return true;
}
#endif

HTTPUpdateServer::HTTPUpdateServer(Supla::EspWebServerAuth *server, bool serial_debug)
    : _server(server), _serial_output(serial_debug) {
  auto *nativeServer = _server->getServerPtr();

  nativeServer->on(
      "/update", HTTP_POST, [this]() { successUpdateManualRefresh(); }, [this]() { updateManual(); });

#ifdef OPTIONS_HASH
  strncpy(_optionsHash, OPTIONS_HASH, sizeof(_optionsHash) - 1);
  _optionsHash[sizeof(_optionsHash) - 1] = '\0';

  nativeServer->on("/ota/check", HTTP_POST, [this]() {
    if (_server->checkAuth())
      handleOnlineUpdate(false);
  });

  nativeServer->on("/ota/update", HTTP_POST, [this]() {
    if (_server->checkAuth())
      handleOnlineUpdate(true);
  });
#endif
}

/* ============================================================
 *  HTML – strona OTA
 * ============================================================ */
void HTTPUpdateServer::sendSection(Supla::WebSender *sender) {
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

#elif defined(ARDUINO_ARCH_ESP32)
  const esp_partition_t *otaPartition = esp_ota_get_next_update_partition(nullptr);
  if (otaPartition) {
    char buf[128];
    snprintf(buf, sizeof(buf),
             "<div class='info'>Flash: %u KB | Firmware: %u KB | Max OTA: %u KB</div>",
             static_cast<unsigned>(ESP.getFlashChipSize() / 1024),
             static_cast<unsigned>(ESP.getSketchSize() / 1024),
             static_cast<unsigned>(otaPartition->size / 1024));
    sender->send(buf);
  } else {
    Supla::sendFlash(sender, PSTR("<div class='info'>OTA unavailable: no update partition</div>"));
  }
#endif

#ifdef OPTIONS_HASH
  Supla::sendFlash(sender, PSTR("<h4>Online update</h4>"));
  Supla::sendFlash(sender, PSTR("<div class='info'>OPTIONS_HASH: "));
  sender->send(_optionsHash);
  Supla::sendFlash(sender, PSTR("</div>"));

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

  if (!_server || !_server->checkAuth())
    return;

  auto *nativeServer = _server->getServerPtr();

  SUPLA_LOG_INFO("===== OTA ONLINE =====");

  UpdateBuilder builder(getUpdateBuilderUrl());
  auto result = builder.check();

  SUPLA_LOG_INFO("Update status: %d", result);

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
            WebMessage::info("Not enough OTA space. Installing Stage2 recovery...");
            UpdateURL stage2Update(OTA_STAGE2_URL);
            if (stage2Update.update() == HTTP_UPDATE_OK &&
                saveBuilderStage2Contract(_optionsHash)) {
              WebMessage::success("Stage2 installed. Rebooting into recovery updater...", true, "/tools");
              nativeServer->sendHeader(F("Location"), F("/tools"), true);
              nativeServer->send(303, F("text/plain"), "");
              SUPLA_LOG_INFO("Rebooting into Stage2");
              SuplaDevice.scheduleSoftRestart(5000);
            } else {
              WebMessage::error("Stage2 installation or contract save failed");
            }
            break;
          }
#endif

          WebMessage::error("Update failed");
          break;

        case HTTP_UPDATE_NO_UPDATES:
          WebMessage::info("No updates available");
          break;

        case HTTP_UPDATE_OK:
          WebMessage::success("Update successful. Rebooting...", true, "/tools");
          nativeServer->sendHeader(F("Location"), F("/tools"), true);
          nativeServer->send(303, F("text/plain"), "");
          SuplaDevice.scheduleSoftRestart(5000);
          break;
      }
    } break;

    default:
      SUPLA_LOG_ERROR("UNKNOWN STATUS");
      WebMessage::error("Unknown update status");
      break;
  }

  // zawsze redirect
  nativeServer->sendHeader("Location", "/tools", true);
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
      _manualUpdateSuccessful = false;
      _uploadStarted = false;
      _uploadAuthorized = _server->checkAuth();
      if (!_uploadAuthorized)
        return;

      WebMessage::info("Uploading firmware...");

      if (_serial_output)
        Serial.setDebugOutput(true);

      uint32_t freeSpace = ESP.getFreeSketchSpace();
      if (freeSpace <= 0x1000) {
        WebMessage::error("Not enough OTA space");
        break;
      }

      uint32_t maxSpace = (freeSpace - 0x1000) & 0xFFFFF000;

      if (!Update.begin(maxSpace)) {
        WebMessage::error("Cannot begin update");
        Update.printError(Serial);
      }
      else {
        _uploadStarted = true;
      }

      break;
    }

    case UPLOAD_FILE_WRITE:

      if (!_uploadAuthorized || !_uploadStarted)
        return;

      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
        WebMessage::error("Write error");
        Update.end();
        _uploadStarted = false;
      }

      break;

    case UPLOAD_FILE_END:

      if (_uploadAuthorized && _uploadStarted && Update.end(true)) {
#if defined(ARDUINO_ARCH_ESP8266) && defined(OPTIONS_HASH)
        if ((strcmp(upload.filename.c_str(), "Stage2FirmwareUpdater.bin") == 0 ||
             strcmp(upload.filename.c_str(), "Stage2FirmwareUpdater.bin.gz") == 0) &&
            !saveBuilderStage2Contract(_optionsHash)) {
          WebMessage::error("Stage2 contract save failed");
          _uploadStarted = false;
          break;
        }
#endif
        _manualUpdateSuccessful = true;
        _uploadStarted = false;
        WebMessage::success("Update complete. Rebooting...");
      }
      else {
        WebMessage::error("Update failed");
        Update.printError(Serial);
        _uploadStarted = false;
      }

      if (_serial_output)
        Serial.setDebugOutput(false);

      break;

    case UPLOAD_FILE_ABORTED:

      if (_uploadStarted)
        Update.end();
      _uploadStarted = false;
      WebMessage::error("Update aborted");
      break;
  }
}

/* ============================================================
 *  Po poprawnym uploadzie
 * ============================================================ */
void HTTPUpdateServer::successUpdateManualRefresh() {
  auto *nativeServer = _server->getServerPtr();

  if (!_server->checkAuth())
    return;

  if (!_uploadAuthorized || !_manualUpdateSuccessful) {
    nativeServer->sendHeader("Location", "/tools", true);
    nativeServer->send(303, "text/plain", "");
    return;
  }

  WebMessage::success("Firmware uploaded. Rebooting...");
  SuplaDevice.scheduleSoftRestart(5000);
  nativeServer->sendHeader("Location", "/tools", true);
  nativeServer->send(303, "text/plain", "");
}

#ifdef OPTIONS_HASH
const char *HTTPUpdateServer::getUpdateBuilderUrl() {
#ifdef BUILDER_TEST
  snprintf(_urlBuffer, sizeof(_urlBuffer), "%stest.php?firmware=%s", OTA_BUILDER_URL, _optionsHash);
#else
  snprintf(_urlBuffer, sizeof(_urlBuffer), "%s?firmware=%s", OTA_BUILDER_URL, _optionsHash);
#endif
  return _urlBuffer;
}
#endif  // OPTIONS_HASH
}  // namespace Html
}  // namespace Supla
#endif  // SUPLA_HTTP_UPDATE
