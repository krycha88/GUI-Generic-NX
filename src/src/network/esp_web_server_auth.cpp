#include "esp_web_server_auth.h"
#include "custom_html_element.h"

#include "../html/custom_html_generator.h"
#ifdef SUPLA_SETTINGS_PAGES
#include "../html/settings_pages.h"
#include "../html/web_message.h"
#endif

#include <supla/log_wrapper.h>
#ifdef SUPLA_SETTINGS_PAGES
#include <supla/tools.h>
#endif
#include <supla/storage/storage.h>
#include <supla/storage/config.h>
#include <SuplaDevice.h>

using namespace Supla;

EspWebServerAuth *EspWebServerAuth::instance = nullptr;

EspWebServerAuth::EspWebServerAuth(CustomHtmlGenerator *generator) : EspWebServer(generator), customGenerator(generator) {
  instance = this;
}

void EspWebServerAuth::addPage(const char *url, Supla::CustomHtmlElement *element) {
  auto srv = getServerPtr();

  srv->on(url, HTTP_GET, [this, element]() {
    if (!checkAuth())
      return;
#ifdef SUPLA_SETTINGS_PAGES
    if (element->isSettingsPage()) notifyClientConnected();
#endif

    Supla::EspSender sender(getServerPtr());

    if (customGenerator) {
      customGenerator->sendPageBegin(&sender);
    }
    element->sendCustom(&sender);
    if (customGenerator) {
      customGenerator->sendPageEnd(&sender);
    }
  });

  srv->on(url, HTTP_POST, [this, element, url]() {
    if (!checkAuth())
      return;

    auto srvPtr = getServerPtr();
#ifdef SUPLA_SETTINGS_PAGES
    if (element->isSettingsPage()) {
      auto page = static_cast<Supla::Html::SettingsPage*>(element);
      if (!saveSettings(page)) return;
      char redirect[40] = {};
      page->redirectUrl(srvPtr, redirect, sizeof(redirect));
      srvPtr->sendHeader("Location", redirect);
      srvPtr->send(303);
      return;
    }
#endif
    for (int i = 0; i < srvPtr->args(); i++) {
      element->handleResponse(srvPtr->argName(i).c_str(), srvPtr->arg(i).c_str());
    }
    element->onProcessingEnd();

    srvPtr->sendHeader("Location", url);
    srvPtr->send(303);
  });
}

void EspWebServerAuth::setAuth(const char *user, const char *pass) {
  if (user && strlen(user) > 0) {
    strncpy(username, user, sizeof(username) - 1);
    username[sizeof(username) - 1] = 0;
  }

  if (pass && strlen(pass) > 0) {
    strncpy(password, pass, sizeof(password) - 1);
    password[sizeof(password) - 1] = 0;
  }
}

bool EspWebServerAuth::checkAuth() {
  if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE)
    return true;

  if (username[0] == '\0' || password[0] == '\0')
    return true;

  auto srv = getServerPtr();

  if (!srv->authenticate(username, password)) {
    srv->requestAuthentication();
    return false;
  }

  return true;
}

void EspWebServerAuth::getHandlerAuth() {
  if (!instance->checkAuth())
    return;

  if (instance && instance->htmlGenerator) {
    Supla::EspSender sender(instance->getServerPtr());
    instance->notifyClientConnected();
    instance->htmlGenerator->sendPage(&sender, instance->dataSaved, true);

    instance->dataSaved = false;
  }
}

#ifndef SUPLA_SETTINGS_PAGES
void EspWebServerAuth::getBetaHandlerAuth() {
  if (!instance->checkAuth())
    return;

  if (instance && instance->htmlGenerator) {
    Supla::EspSender sender(instance->getServerPtr());
    instance->notifyClientConnected();
    instance->htmlGenerator->sendBetaPage(&sender, instance->dataSaved);

    instance->dataSaved = false;
  }
}
#endif

void EspWebServerAuth::postHandlerAuth() {
  if (!instance->checkAuth())
    return;

#ifdef SUPLA_SETTINGS_PAGES
  if (instance->saveSettings(nullptr)) {
#else
  if (instance->handlePost()) {
#endif
    instance->getServerPtr()->sendHeader("Location", "/", true);
    instance->getServerPtr()->send(303, "text/plain", "Redirecting...");
  }
}

#ifdef SUPLA_SETTINGS_PAGES
bool EspWebServerAuth::saveSettings(Supla::Html::SettingsPage* page) {
  auto srv = getServerPtr();
  if (srv->args() < 1 || srv->argName(0) != "csrf" ||
      !isCsrfTokenValid(srv->arg(0).c_str())) {
    srv->send(400, "text/plain", "Invalid CSRF token");
    return false;
  }
  notifyClientConnected(true);
  if (!(page ? page->save(srv) : Supla::Html::SettingsPage::saveGeneral(srv))) {
    srv->send(400, "text/plain", "Invalid settings form");
    return false;
  }
  Supla::Storage::ConfigInstance()->commit();
  SuplaDevice.disableLocalActionsIfNeeded();
  if (srv->hasArg("rbt")) {
    const int reboot = ::stringToUInt(srv->arg("rbt").c_str());
    if (reboot == 2) SuplaDevice.scheduleSoftRestart(2500);
    else if (reboot) SuplaDevice.scheduleSoftRestart(1000);
  }
  if (page) WebMessage::success("Settings saved");
  else dataSaved = true;
  return true;
}
#endif

#ifndef SUPLA_SETTINGS_PAGES
void EspWebServerAuth::postBetaHandlerAuth() {
  if (!instance->checkAuth())
    return;

  if (instance->handlePost(true)) {
    instance->getServerPtr()->sendHeader("Location", "/beta", true);
    instance->getServerPtr()->send(303, "text/plain", "Redirecting...");
  }
}
#endif

void EspWebServerAuth::getLogoutHandlerAuth() {
  if (!instance->checkAuth())
    return;

  auto nativeServer = instance->getServerPtr();

  nativeServer->sendHeader("WWW-Authenticate", "Basic realm=\"Login Required\"");

  nativeServer->send(401, "text/plain", "Logged out");
}

void EspWebServerAuth::postLogoutHandlerAuth() {
  if (!instance->checkAuth())
    return;

  auto nativeServer = instance->getServerPtr();
  if (nativeServer->args() != 1 ||
      nativeServer->argName(0) != "csrf" ||
      !instance->isCsrfTokenValid(nativeServer->arg(0).c_str())) {
    nativeServer->send(400, "text/plain", "Invalid POST request");
    return;
  }

  instance->notifyClientConnected(true);
  nativeServer->sendHeader("WWW-Authenticate", "Basic realm=\"Login Required\"");

  nativeServer->send(401, "text/plain", "Logged out");
}

void EspWebServerAuth::getFaviconAuth() {
  if (!instance->checkAuth())
    return;

  instance->notifyClientConnected();

  auto svr = instance->getServerPtr();

  svr->setContentLength(CONTENT_LENGTH_UNKNOWN);
  svr->send(200, "image/x-icon", "");
  svr->sendContent((const char *)(Supla::favico), sizeof(Supla::favico));
}

void EspWebServerAuth::start() {
  if (started)
    return;

  started = true;

  SUPLA_LOG_INFO("Starting local web server (auth)");

  for (size_t i = 0; i < Supla::CustomHtmlElement::count(); ++i) {
    auto *el = Supla::CustomHtmlElement::elements()[i];
    addPage(el->getUrl(), el);
  }

  auto srv = getServerPtr();
  srv->on("/", HTTP_GET, getHandlerAuth);
#ifndef SUPLA_SETTINGS_PAGES
  srv->on("/beta", HTTP_GET, getBetaHandlerAuth);
#endif
  srv->on("/favicon.ico", HTTP_GET, getFaviconAuth);
  srv->on("/", HTTP_POST, postHandlerAuth);
#ifndef SUPLA_SETTINGS_PAGES
  srv->on("/beta", HTTP_POST, postBetaHandlerAuth);
#endif
  srv->on("/logout", HTTP_GET, getLogoutHandlerAuth);
  srv->on("/logout", HTTP_POST, postLogoutHandlerAuth);
  srv->on("/favicon.ico", HTTP_GET, getFaviconAuth);

  srv->onNotFound([this]() {
    if (!checkAuth())
      return;

    getServerPtr()->send(404, "text/plain", "Page not found");
  });

  srv->begin();
}

void EspWebServerAuth::onLoadConfig(SuplaDeviceClass *sdc) {
  SUPLA_LOG_INFO("Loading auth config");

  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  char user[32] = {};
  char pass[64] = {};

  cfg->getString("auth_user", user, sizeof(user));
  cfg->getString("auth_pass", pass, sizeof(pass));

  setAuth(user, pass);

  SUPLA_LOG_INFO("Auth user: %s", username);
};
