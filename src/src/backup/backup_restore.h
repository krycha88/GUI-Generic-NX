// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../network/esp_web_server_auth.h"

#include <supla/network/web_sender.h>

namespace Supla {
namespace Html {

class BackupRestore {
 public:
  explicit BackupRestore(Supla::EspWebServerAuth *server);

  void sendSection(Supla::WebSender *sender);

 private:
  void download();
  void upload();
  bool restoreArchive(const char *path);

  Supla::EspWebServerAuth *server = nullptr;
  bool uploadAuthorized = false;
  bool uploadStarted = false;
  bool uploadFailed = false;
};

}  // namespace Html
}  // namespace Supla
