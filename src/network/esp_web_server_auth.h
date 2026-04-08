#pragma once

#include <supla/network/esp_web_server.h>
#include "../html/custom_html_generator.h"
#include "network/custom_html_element.h"

namespace Supla {

class EspWebServerAuth : public EspWebServer {
 public:
  EspWebServerAuth(CustomHtmlGenerator *generator = nullptr);

  void setAuth(const char *user, const char *pass);
  void start() override;
  void onLoadConfig(SuplaDeviceClass *sdc) override;
  void addPage(const char *url, Supla::CustomHtmlElement *element);

 private:
  CustomHtmlGenerator *customGenerator;

  bool checkAuth();

  static void getHandlerAuth();
  static void getBetaHandlerAuth();
  static void postHandlerAuth();
  static void postBetaHandlerAuth();
  static void logoutHandler();
  static void getFaviconAuth();
  static void getLogoutHandlerAuth();
  static void postLogoutHandlerAuth();

  char username[32] = "admin";
  char password[64] = "supla";

  static EspWebServerAuth *instance;
};

}  // namespace Supla