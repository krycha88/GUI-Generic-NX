// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../network/custom_html_element.h"
#ifdef SUPLA_BACKUP
#include "../backup/backup_restore.h"
#endif
#ifdef SUPLA_HTTP_UPDATE
#include "../update/HTTPUpdateServer.h"
#endif

namespace Supla {
class EspWebServerAuth;

namespace Html {

class ToolsParameter : public Supla::CustomHtmlElement {
 public:
  explicit ToolsParameter(Supla::EspWebServerAuth *server);

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;

 private:
#ifdef SUPLA_BACKUP
  BackupRestore backupRestore;
#endif
#ifdef SUPLA_HTTP_UPDATE
  HTTPUpdateServer updateServer;
#endif
};

}  // namespace Html
}  // namespace Supla
