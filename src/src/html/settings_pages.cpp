// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings_pages.h"
#include "device_parameter.h"
#include "mqtt_settings_page.h"
#include "settings_views.h"
#include "settings_fields.h"
#include "web_message.h"
#include "../device/wake_on_lan.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include <SuplaDevice.h>
#include <supla/storage/storage.h>
#include <memory>
#include <new>
#include <stdlib.h>

namespace Supla {
namespace Html {
namespace {
Supla::HtmlElement* wifi = nullptr;
Supla::HtmlElement* protocol = nullptr;
Supla::HtmlElement* deviceName = nullptr;
Supla::HtmlElement* localWebServer = nullptr;
Supla::HtmlElement* gpio = nullptr;
#ifdef SUPLA_ETHERNET_SETTINGS
Supla::HtmlElement* ethernet = nullptr;
#endif

#ifdef SUPLA_HVAC
SettingsHvacParameters* selectedHvac(::ESPWebServer* request, bool post) {
  if (!request->hasArg("channel")) return post ? nullptr : SettingsHvacParameters::first;
  char number[4] = {};
  if (request->arg("channel").length() == 0 || request->arg("channel").length() >= sizeof(number)) return nullptr;
  request->arg("channel").toCharArray(number, sizeof(number));
  for (const char* p = number; *p; ++p) {
    if (*p < '0' || *p > '9') return nullptr;
  }
  const int channel = atoi(number);
  for (auto hvac = SettingsHvacParameters::first; hvac; hvac = hvac->nextSettings) {
    if (hvac->channelNumber() == channel) return hvac;
  }
  return nullptr;
}
#endif

bool includes(SettingsPageKind kind, Supla::HtmlElement* element, Supla::HtmlElement* selected) {
  switch (kind) {
    case SettingsPageKind::Connectivity:
#ifdef SUPLA_ETHERNET_SETTINGS
      if (element == ethernet) return true;
#endif
#ifdef SUPLA_WAKE_ON_LAN
      if (element == WakeOnLan::settingsElement()) return true;
#endif
      return element == wifi || element == deviceName || element == protocol || element == localWebServer;
    case SettingsPageKind::Gpio: return element == gpio;
#ifdef SUPLA_MQTT
    case SettingsPageKind::Mqtt: return element == protocol;
#endif
    case SettingsPageKind::Hvac: return selected && element == selected;
    case SettingsPageKind::General:
#ifdef SUPLA_ETHERNET_SETTINGS
      if (element == ethernet) return false;
#endif
      if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE &&
          (element == wifi || element == deviceName || element == protocol)) return true;
      return (element->section == HTML_SECTION_NETWORK && element != wifi && element != deviceName) ||
             (element->section == HTML_SECTION_PROTOCOL && element != protocol && element != gpio);
  }
  return false;
}

void renderElement(SettingsPageKind kind, Supla::HtmlElement* element, Supla::WebSender* sender, bool collectOnly = false) {
  if (element == protocol && (kind == SettingsPageKind::Connectivity || kind == SettingsPageKind::General))
    sendSuplaSettings(sender, collectOnly);
#ifdef SUPLA_MQTT
  else if (kind == SettingsPageKind::Mqtt) MqttSettingsPage::sendSettings(sender, collectOnly);
#endif
  else element->send(sender);
}

void markerName(char* name, size_t size, size_t index) {
  snprintf(name, size, "_settings_%u", static_cast<unsigned>(index));
}

void sendForm(SettingsPageKind kind, const char* url, Supla::WebSender* sender) {
  Supla::HtmlElement* selected = nullptr;
#ifdef SUPLA_HVAC
  if (kind == SettingsPageKind::Hvac) {
    auto server = static_cast<Supla::EspWebServer*>(Supla::WebServer::Instance());
    selected = selectedHvac(server->getServerPtr(), false);
    for (auto hvac = SettingsHvacParameters::first; hvac; hvac = hvac->nextSettings) {
      char href[32] = {};
      char label[32] = {};
      snprintf(href, sizeof(href), "/hvac?channel=%d", hvac->channelNumber());
      SUPLA_WEB_SNPRINTF(label, sizeof(label), S_THERMOSTAT_FMT, hvac->channelNumber());
      sender->tag("a").attr("href", href).attr("class", "wide-link").body(label);
    }
    if (!selected) {
      Supla::sendFlash(sender, PSTR("<p>" S_NO_THERMOSTAT_SELECTED "</p>"));
      return;
    }
  }
#endif
  const bool connectivity = kind == SettingsPageKind::Connectivity;
  if (connectivity) {
    Supla::sendPageTabs(sender, {
        {"wifi", PSTR("Wi-Fi")}, {"supla", PSTR("SUPLA")},
#ifdef SUPLA_ETHERNET_SETTINGS
        {"ethernet", PSTR("Ethernet")},
#endif
        {"services", PSTR(S_TAB_NETWORK_SERVICES)},
    });
  }
  auto form = sender->tag("form");
  form.attr("id", "cfgform").attr("method", "post").attr("action", url).close();
  sender->sendCsrfField();
  sender->voidTag("input").attr("type", "hidden").attr("name", "rbt").attr("value", "0").finish();
#ifdef SUPLA_HVAC
  if (selected) {
    sender->voidTag("input").attr("type", "hidden").attr("name", "channel")
        .attr("value", static_cast<SettingsHvacParameters*>(selected)->channelNumber()).finish();
  }
#endif
  const bool wrapInBox = kind == SettingsPageKind::General;
  if (wrapInBox) Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  auto separateElement = kind == SettingsPageKind::General && includes(kind, protocol, nullptr) ? protocol : nullptr;
#ifdef SUPLA_WAKE_ON_LAN
  if (connectivity) separateElement = WakeOnLan::settingsElement();
#endif
  for (int group = 0; group < (separateElement ? 2 : 1); ++group) {
    size_t index = 0;
    for (auto element = Supla::HtmlElement::begin(); element; element = element->next(), ++index) {
      if (!includes(kind, element, selected)) continue;
      if (separateElement && ((element == separateElement) != (group == 1))) continue;
      if (connectivity) {
        if (element == protocol)
          Supla::sendFlash(sender, PSTR("<div data-nx-page='supla'>"));
#ifdef SUPLA_ETHERNET_SETTINGS
        else if (element == ethernet)
          Supla::sendFlash(sender, PSTR("<div data-nx-page='ethernet'>"));
#endif
        else if (element == localWebServer)
          Supla::sendFlash(sender, PSTR("<div class='box' data-nx-page='services'>"));
#ifdef SUPLA_WAKE_ON_LAN
        else if (element == separateElement)
          Supla::sendFlash(sender, PSTR("<div data-nx-page='services'>"));
#endif
        else
          Supla::sendFlash(sender, PSTR("<div class='box' data-nx-page='wifi'>"));
      }
      SettingsFields fields(sender);
      renderElement(kind, element, &fields);
      if (connectivity) Supla::sendFlash(sender, PSTR("</div>"));
      if (fields.controls) {
        char marker[24] = {};
        markerName(marker, sizeof(marker), index);
        sender->voidTag("input").attr("type", "hidden").attr("name", marker).attr("value", "1").finish();
      }
    }
    if (wrapInBox && group == 0) Supla::sendFlash(sender, PSTR("</div>"));
  }
  Supla::sendFlash(sender, PSTR("<button type=\"submit\">" S_SAVE_BUTTON "</button>"));
  form.end();
}

SettingsSaveResult saveForm(SettingsPageKind kind, ::ESPWebServer* request) {
  if (!Supla::Storage::ConfigInstance() || request->args() < 2 || request->argName(0) != "csrf") return SettingsSaveResult::InvalidForm;
  for (int i = 0; i < request->args(); ++i) {
    for (int j = 0; j < i; ++j) {
      if (request->argName(i) == request->argName(j)) return SettingsSaveResult::InvalidForm;
    }
  }
  Supla::HtmlElement* selected = nullptr;
#ifdef SUPLA_HVAC
  if (kind == SettingsPageKind::Hvac) {
    selected = selectedHvac(request, true);
    if (!selected) return SettingsSaveResult::InvalidForm;
  }
#endif
  const size_t size = (request->args() + 7) / 8;
  std::unique_ptr<uint8_t[]> covered(new (std::nothrow) uint8_t[size]());
  std::unique_ptr<uint8_t[]> matched(new (std::nothrow) uint8_t[size]());
  if (!covered || !matched) return SettingsSaveResult::InvalidForm;
  covered[0] = 1;
  for (int i = 1; i < request->args(); ++i) {
    if (request->argName(i) == "rbt" || (selected && request->argName(i) == "channel"))
      covered[i / 8] |= 1u << (i % 8);
  }

  bool any = false;
  size_t index = 0;
  for (auto element = Supla::HtmlElement::begin(); element; element = element->next(), ++index) {
    if (!includes(kind, element, selected)) continue;
    char marker[24] = {};
    markerName(marker, sizeof(marker), index);
    if (!request->hasArg(marker)) continue;
    if (request->arg(marker) != "1") return SettingsSaveResult::InvalidForm;
    SettingsFields fields(nullptr, request, covered.get());
    renderElement(kind, element, &fields, true);
    if (!fields.valid || !fields.controls) return SettingsSaveResult::InvalidForm;
    any = true;
    for (int i = 1; i < request->args(); ++i) {
      if (request->argName(i) == marker) covered[i / 8] |= 1u << (i % 8);
    }
  }
  if (!any) return SettingsSaveResult::InvalidForm;
  for (int i = 0; i < request->args(); ++i) {
    if (!(covered[i / 8] & (1u << (i % 8)))) return SettingsSaveResult::InvalidForm;
  }

  // Validate the entire request before calling any configuration handler.
  index = 0;
  for (auto element = Supla::HtmlElement::begin(); element; element = element->next(), ++index) {
    if (!includes(kind, element, selected)) continue;
    char marker[24] = {};
    markerName(marker, sizeof(marker), index);
    if (!request->hasArg(marker)) continue;
    memset(matched.get(), 0, size);
    SettingsFields fields(nullptr, request, matched.get());
    renderElement(kind, element, &fields, true);
    for (int i = 1; i < request->args(); ++i) {
      if (request->argName(i) != "rbt" && (matched[i / 8] & (1u << (i % 8)))) {
        element->handleResponse(request->argName(i).c_str(), request->arg(i).c_str());
      }
    }
#ifdef SUPLA_HVAC
    if (selected) return static_cast<SettingsHvacParameters*>(selected)->save()
        ? SettingsSaveResult::Saved : SettingsSaveResult::Rejected;
#endif
    if (kind == SettingsPageKind::General && element == protocol &&
        !request->hasArg("custom_ca") && request->hasArg("pro")) {
      element->handleResponse("pro", request->arg("pro").c_str());
    }
    element->onProcessingEnd();
  }
  return SettingsSaveResult::Saved;
}
}

SettingsPage::SettingsPage(const char* url, SettingsPageKind kind, Supla::HtmlElement* element,
                           Supla::HtmlElement* secondary)
    : CustomHtmlElement(url, HTML_SECTION_BUTTON_AFTER), kind(kind) {
  if (kind == SettingsPageKind::Connectivity) {
    wifi = element;
    protocol = secondary;
    deviceName = new DeviceNameParameter;
    localWebServer = new SettingsLocalWebServerParameter;
#ifdef SUPLA_ETHERNET_SETTINGS
    ethernet = new SettingsEthernetParameters;
#endif
#ifdef SUPLA_MQTT
  } else if (kind == SettingsPageKind::Mqtt) {
    protocol = element;
#endif
  } else if (kind == SettingsPageKind::Gpio) {
    gpio = element;
  }
}

void SettingsPage::send(Supla::WebSender* sender) {
  auto link = sender->tag("a");
  link.attr("href", getUrl()).attr("class", "wide-link");
  link.body([&]() {
    switch (kind) {
      case SettingsPageKind::Connectivity: Supla::sendFlash(sender, PSTR(S_MENU_CONNECTIVITY)); break;
#ifdef SUPLA_MQTT
      case SettingsPageKind::Mqtt: break;
#endif
      case SettingsPageKind::Hvac: Supla::sendFlash(sender, PSTR("HVAC")); break;
      case SettingsPageKind::Gpio: Supla::sendFlash(sender, PSTR(S_GPIO_FUNCTIONS)); break;
      case SettingsPageKind::General: break;
    }
  });
}

void SettingsPage::sendCustom(Supla::WebSender* sender) { sendForm(kind, getUrl(), sender); }
SettingsSaveResult SettingsPage::save(::ESPWebServer* request) {
  const auto result = saveForm(kind, request);
  if (result == SettingsSaveResult::Saved && kind != SettingsPageKind::Hvac && kind != SettingsPageKind::Gpio)
    WebMessage::requireRestart();
  return result;
}
void SettingsPage::redirectUrl(::ESPWebServer* request, char* url, size_t size) const {
#ifdef SUPLA_HVAC
  if (kind == SettingsPageKind::Hvac) {
    auto hvac = selectedHvac(request, true);
    if (hvac) {
      snprintf(url, size, "%s?channel=%d", getUrl(), hvac->channelNumber());
      return;
    }
  }
#else
  (void)request;
#endif
  snprintf(url, size, "%s", getUrl());
}
void SettingsPage::sendGeneral(Supla::WebSender* sender) {
  for (auto element = Supla::HtmlElement::begin(); element; element = element->next()) {
    if (includes(SettingsPageKind::General, element, nullptr)) {
      sendForm(SettingsPageKind::General, "/", sender);
      return;
    }
  }
}
SettingsSaveResult SettingsPage::saveGeneral(::ESPWebServer* request) {
  if (Supla::Storage::ConfigInstance() && request->args() == 2 &&
      request->argName(0) == "csrf" && request->argName(1) == "rbt" && request->arg(1) == "1") return SettingsSaveResult::Saved;
  const auto result = saveForm(SettingsPageKind::General, request);
  if (result == SettingsSaveResult::Saved) WebMessage::requireRestart();
  return result;
}

}
}
