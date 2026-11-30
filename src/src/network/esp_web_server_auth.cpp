// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "esp_web_server_auth.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include "custom_html_element.h"

#include "../html/custom_html_generator.h"
#include "../html/settings_pages.h"
#include "../html/web_message.h"

#include <supla/log_wrapper.h>
#include <supla/tools.h>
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
    if (element->isSettingsPage()) notifyClientConnected();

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
    if (element->handlePost(this)) return;
    if (element->isSettingsPage()) {
      auto page = static_cast<Supla::Html::SettingsPage*>(element);
      if (!saveSettings(page)) return;
      char redirect[40] = {};
      page->redirectUrl(srvPtr, redirect, sizeof(redirect));
      srvPtr->sendHeader("Location", redirect);
      srvPtr->send(303);
      return;
    }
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

  if (instance->customGenerator && instance->getServerPtr()->hasArg("channel_readings")) {
    Supla::EspSender sender(instance->getServerPtr());
    instance->customGenerator->sendChannelReadings(&sender);
    return;
  }

  if (instance && instance->htmlGenerator) {
    Supla::EspSender sender(instance->getServerPtr());
    instance->notifyClientConnected();
    instance->htmlGenerator->sendPage(&sender, instance->dataSaved, false);

    instance->dataSaved = false;
  }
}


void EspWebServerAuth::postHandlerAuth() {
  if (!instance->checkAuth())
    return;

  if (instance->saveSettings(nullptr)) {
    auto srv = instance->getServerPtr();
    if (srv->hasArg("rbt") && ::stringToUInt(srv->arg("rbt").c_str()) != 0 &&
        srv->hasArg("sid") && srv->hasArg("wpw") &&
        srv->hasArg("svr") && srv->hasArg("eml")) {
      srv->send(200, "text/html", SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE
                                   ? "<div id=\"msg\">Data saved</div>"
                                   : "<div id=\"msg\">" S_DATA_SAVED "</div>");
      return;
    }
    instance->getServerPtr()->sendHeader("Location", "/", true);
    instance->getServerPtr()->send(303, "text/plain", "Redirecting...");
  }
}

bool EspWebServerAuth::saveSettings(Supla::Html::SettingsPage* page) {
  auto srv = getServerPtr();
  if (srv->args() < 1 || srv->argName(0) != "csrf" ||
      !isCsrfTokenValid(srv->arg(0).c_str())) {
    srv->send(400, "text/plain", "Invalid CSRF token");
    return false;
  }
  notifyClientConnected(true);
  const auto result = page ? page->save(srv) : Supla::Html::SettingsPage::saveGeneral(srv);
  if (result == Supla::Html::SettingsSaveResult::InvalidForm) {
    srv->send(400, "text/plain", "Invalid settings form");
    return false;
  }
  if (result == Supla::Html::SettingsSaveResult::Rejected) {
    char redirect[40] = "/";
    if (page) page->redirectUrl(srv, redirect, sizeof(redirect));
    srv->sendHeader("Location", redirect);
    srv->send(303);
    return false;
  }
  Supla::Storage::ConfigInstance()->commit();
  SuplaDevice.disableLocalActionsIfNeeded();
  if (srv->hasArg("rbt")) {
    const int reboot = ::stringToUInt(srv->arg("rbt").c_str());
    if (reboot == 2) SuplaDevice.scheduleSoftRestart(2500);
    else if (reboot) SuplaDevice.scheduleSoftRestart(1000);
  }
  if (page) WebMessage::success(PSTR(S_SETTINGS_SAVED));
  else dataSaved = true;
  return true;
}


void EspWebServerAuth::getLogoutHandlerAuth() {
  auto nativeServer = instance->getServerPtr();
  if (instance->logoutRequested) {
    instance->logoutRequested = false;
    nativeServer->requestAuthentication(BASIC_AUTH, "Login after logout", "Logged out");
    return;
  }
  if (!instance->checkAuth())
    return;
  nativeServer->sendHeader("Location", "/", true);
  nativeServer->send(303, "text/plain", "Redirecting...");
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
  instance->logoutRequested = true;
  nativeServer->sendHeader("Location", "/logout", true);
  nativeServer->send(303, "text/plain", "Redirecting...");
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
  srv->on("/favicon.ico", HTTP_GET, getFaviconAuth);
  srv->on("/", HTTP_POST, postHandlerAuth);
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
