// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/esp_web_server.h>

namespace Supla {
class CustomHtmlElement;
class CustomHtmlGenerator;
namespace Html { class SettingsPage; }
}  // namespace Supla

namespace Supla {

class EspWebServerAuth : public EspWebServer {
 public:
  EspWebServerAuth(CustomHtmlGenerator *generator = nullptr);

  void setAuth(const char *user, const char *pass);
  void start() override;
  void onLoadConfig(SuplaDeviceClass *sdc) override;
  void addPage(const char *url, CustomHtmlElement *element);
  bool checkAuth();

 private:
  bool saveSettings(Supla::Html::SettingsPage* page);
  CustomHtmlGenerator *customGenerator;

  static void getHandlerAuth();
  static void postHandlerAuth();
  static void getFaviconAuth();
  static void getLogoutHandlerAuth();
  static void postLogoutHandlerAuth();

  char username[32] = "admin";
  char password[64] = "supla";
  bool logoutRequested = false;

  static EspWebServerAuth *instance;
};

}  // namespace Supla
