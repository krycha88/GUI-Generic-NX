#pragma once

#include <supla/network/esp_web_server.h>

namespace Supla {
class CustomHtmlElement;
class CustomHtmlGenerator;
#ifdef SUPLA_SETTINGS_PAGES
namespace Html { class SettingsPage; }
#endif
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
#ifdef SUPLA_SETTINGS_PAGES
  bool saveSettings(Supla::Html::SettingsPage* page);
#endif
  CustomHtmlGenerator *customGenerator;

  static void getHandlerAuth();
  static void getBetaHandlerAuth();
  static void postHandlerAuth();
  static void postBetaHandlerAuth();
  static void getFaviconAuth();
  static void getLogoutHandlerAuth();
  static void postLogoutHandlerAuth();

  char username[32] = "admin";
  char password[64] = "supla";

  static EspWebServerAuth *instance;
};

}  // namespace Supla
