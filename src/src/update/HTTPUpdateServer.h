#pragma once
#include "../network/esp_web_server_auth.h"

#include <Arduino.h>
#include <supla/network/web_sender.h>
#ifndef OTA_BUILDER_URL
#define OTA_BUILDER_URL "http://gui-generic-builder-dev.supla.io/"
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
