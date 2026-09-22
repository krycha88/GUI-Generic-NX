#pragma once

#include "../network/custom_html_element.h"
#include "../network/esp_web_server_auth.h"

namespace Supla {
namespace Html {

class BackupRestore : public Supla::CustomHtmlElement {
 public:
  explicit BackupRestore(Supla::EspWebServerAuth *server);

  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;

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
