// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "../network/esp_web_server_auth.h"

#include <Arduino.h>
#include <supla/network/web_sender.h>
#ifndef OTA_BUILDER_HOST
#define OTA_BUILDER_HOST "gui-generic-builder-new.supla.io"
#endif
#ifdef ARDUINO_ARCH_ESP32
#define OTA_BUILDER_URL "https://" OTA_BUILDER_HOST "/"
#else
#define OTA_BUILDER_URL "http://" OTA_BUILDER_HOST "/"
#endif

namespace Supla {
namespace Html {

class HTTPUpdateServer {
 public:
  HTTPUpdateServer(Supla::EspWebServerAuth *server, bool serial_debug = false);

  void sendSection(Supla::WebSender *sender);
  void handleOnlineUpdate(bool doUpdate);

 protected:
  void successUpdateManualRefresh();

 private:
  Supla::EspWebServerAuth *_server;
  bool _serial_output = false;
  bool _uploadAuthorized = false;
  bool _uploadStarted = false;
  bool _manualUpdateSuccessful = false;

#ifdef OPTIONS_HASH
  const char *getUpdateBuilderUrl();
  char _urlBuffer[128];
  char _optionsHash[33];

#endif  // OPTIONS_HASH

  void updateManual();
};
}  // namespace Html
}  // namespace Supla
