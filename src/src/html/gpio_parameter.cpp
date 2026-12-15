// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gpio_parameter.h"
#include "../language/language.h"
#include "../network/flash_web.h"
#include <supla/network/esp_web_server.h>
#include <supla/storage/config.h>
#include <supla/storage/config_tags.h>
#include <supla/storage/storage.h>
#include <supla/tools.h>

#ifdef SUPLA_IO_PARAMETERS

#include "../device/device_config.h"
#include "../device/storage.h"
#include "../device/output_startup.h"
#include "../device/lighting_settings.h"
#if defined(SUPLA_VIRTUAL_RELAY) || defined(SUPLA_IMPULSE_COUNTER) || defined(SUPLA_BUTTON)
#include "web_message.h"
#endif
#ifdef SUPLA_VIRTUAL_RELAY
#include "../device/virtual_relays.h"
#endif
#ifdef SUPLA_OUTPUT_PROTECTION
#include "../device/output_protection.h"
#endif
#ifdef SUPLA_BUTTON
#include "button_parameter.h"
#endif
#endif

namespace Supla {
namespace Html {

#ifdef SUPLA_IO_PARAMETERS
static bool hasPullupSetting(::ChannelType type) {
#ifdef SUPLA_IMPULSE_COUNTER
  if (type == CHANNEL_IMPULSE_COUNTER) return true;
#endif
  return type == CHANNEL_BINARY_SENSOR;
}

#ifdef SUPLA_GPIO_PARAMETERS
static bool isElectricalGpio(::ChannelType type) {
#ifdef SUPLA_ROLLERSHUTTER
  if (type == CHANNEL_ROLLER_SHUTTER_MOTOR_UP || type == CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN)
    return true;
#endif
  return type == CHANNEL_RELAY || type == CHANNEL_LED ||
         type == CHANNEL_STATUS_LED || hasPullupSetting(type) ||
         type == CHANNEL_HVAC;
}

#endif

static const char *electricalTypeName(::ChannelType type) {
  switch (type) {
    case CHANNEL_RELAY: return PSTR(S_FN_RELAY);
    case CHANNEL_LED: return PSTR("LED");
    case CHANNEL_STATUS_LED: return PSTR(S_FN_STATUS_LED);
    case CHANNEL_BINARY_SENSOR: return PSTR(S_FN_BINARY_SENSOR);
#ifdef SUPLA_IMPULSE_COUNTER
    case CHANNEL_IMPULSE_COUNTER: return PSTR(S_FN_IMPULSE_COUNTER);
#endif
    case CHANNEL_HVAC: return PSTR(S_FN_HVAC_OUTPUT);
#ifdef SUPLA_ROLLERSHUTTER
    case CHANNEL_ROLLER_SHUTTER_MOTOR_UP: return PSTR(S_ROLLER_SHUTTER_UP);
    case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN: return PSTR(S_ROLLER_SHUTTER_DOWN);
#endif
    default: return PSTR("");
  }
}

#endif

IoParameter::IoParameter() : Supla::CustomHtmlElement("/io-parameters", HTML_SECTION_BUTTON_AFTER) {
}

void IoParameter::send(Supla::WebSender *sender) {
  sender->tag("button").attr("type", "button")
      .attr("onclick", "location.href='/io-parameters'").body(flashText(sender, PSTR(S_IO_PARAMETERS)));
}

#ifdef SUPLA_IO_PARAMETERS
static void sendElectricalSettings(Supla::WebSender *sender, ::ChannelType expectedType) {
  bool hasType = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    if (config.channels[i].gpio >= 0 && config.channels[i].type == expectedType) {
      hasType = true;
      break;
    }
  }
  if (!hasType)
    return;

  auto box = sender->tag("div");
  box.attr("class", "box io-group-source").close();
  char sectionTitle[64];
  char typeName[32];
  Supla::copyFlash(typeName, electricalTypeName(expectedType), sizeof(typeName));
  SUPLA_WEB_SNPRINTF(sectionTitle, sizeof(sectionTitle), S_PARAMETERS_FMT, typeName);
  sender->tag("h3").body(sectionTitle);

  for (uint8_t group = 0; group <= MAX_CONTROL_GROUPS; ++group) for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    auto channelGroup = channel.group;
#ifdef SUPLA_IMPULSE_COUNTER
    if (channel.type == CHANNEL_IMPULSE_COUNTER) channelGroup = 0;
#endif
    if (channel.gpio < 0 || channel.type != expectedType || channelGroup != group)
      continue;

    auto settings = sender->tag("div");
    settings.attr("class", "gpio-settings").attr("data-io-group", group)
        .attr("style", "margin:0 -10px;padding:0 10px");

    char title[40];
    snprintf(title, sizeof(title), "gpio-%d", channel.gpio);
    settings.attr("id", title);
    settings.close();
    snprintf(title, sizeof(title), "GPIO %d", channel.gpio);
    sender->tag("h5").body(title);

    char name[20];
    snprintf(name, sizeof(name), "gpioLevel%d", channel.gpio);
    labeledFieldP(sender,
        name, PSTR(S_ACTIVE_STATE),
        [&]() {
          sender->selectInput(name, name, [&]() {
            selectOptionP(sender, 0, PSTR(S_ACTIVE_LOW), !channel.isInverted());
            selectOptionP(sender, 1, PSTR(S_ACTIVE_HIGH), channel.isInverted());
          });
        },
        "form-field");

    if (expectedType == CHANNEL_RELAY)
      OutputStartup::send(sender, channel.suplaChannelNumber);

    if (hasPullupSetting(expectedType)) {
      snprintf(name, sizeof(name), "gpioPullup%d", channel.gpio);
      labeledFieldP(sender,
          name, PSTR(S_INTERNAL_PULLUP),
          [&]() {
            sender->selectInput(name, name, [&]() {
              selectOptionP(sender, 1, PSTR(S_ENABLED), channel.usesPullup());
              selectOptionP(sender, 0, PSTR(S_DISABLED), !channel.usesPullup());
            });
          },
          "form-field");
    }
    settings.end();
  }
  box.end();
}
#endif

void IoParameter::sendCustom(Supla::WebSender *sender) {
#ifdef SUPLA_IO_PARAMETERS
#ifdef SUPLA_RGBW
  const bool hasLighting = LightingSettings::available();
#endif
  Supla::sendPageTabs(sender, {
      {"groups", PSTR(S_TAB_GROUPS)},
#ifdef SUPLA_BUTTON
      {"buttons", PSTR(S_TAB_BUTTONS)},
#endif
#ifdef SUPLA_RGBW
      {"lighting", hasLighting ? PSTR(S_TAB_LIGHTING) : nullptr},
#endif
      {"additional", PSTR(S_ADDITIONAL)}});
#endif
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/io-parameters").close();
  sender->sendCsrfField();
#ifdef SUPLA_IO_PARAMETERS
  sendFlash(sender, PSTR(
      "<style>.io-groups{display:flex;flex-direction:column}"
      ".io-groups>.box{order:var(--io-group)}"
      ".io-groups h3{font-size:20px;font-weight:600;margin:0 0 5px}"
      ".io-groups h4{font-size:17px;font-weight:600;margin:0 0 3px}"
      ".io-groups h5{font-size:14px;font-weight:600;margin:0}"
      ".io-groups .form-field+h3,.io-groups [data-io-group]+h4{margin-top:12px}"
      ".io-groups h5+.form-field{border-top:0}"
      "#io-group-0{order:999}</style>"));

#ifdef SUPLA_BUTTON
  ButtonParameter::send(sender);
#endif
  sendElectricalSettings(sender, CHANNEL_RELAY);
#ifdef SUPLA_VIRTUAL_RELAY
  VirtualRelays::send(sender);
  WebMessage::send(sender);
#endif
#ifdef SUPLA_GPIO_PARAMETERS
#ifdef SUPLA_ROLLERSHUTTER
  sendElectricalSettings(sender, CHANNEL_ROLLER_SHUTTER_MOTOR_UP);
  sendElectricalSettings(sender, CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN);
#endif
  sendElectricalSettings(sender, CHANNEL_LED);
  sendElectricalSettings(sender, CHANNEL_STATUS_LED);
  sendElectricalSettings(sender, CHANNEL_BINARY_SENSOR);
#ifdef SUPLA_IMPULSE_COUNTER
  sendElectricalSettings(sender, CHANNEL_IMPULSE_COUNTER);
#endif
#endif

#ifdef SUPLA_OUTPUT_PROTECTION
  OutputProtection::send(sender);
#endif
#ifdef SUPLA_RGBW
  if (hasLighting) {
    sendFlash(sender, PSTR("<div class='box' data-nx-page='lighting' hidden>"));
    LightingSettings::send(sender);
    sendFlash(sender, PSTR("</div>"));
  }
#endif
#ifdef SUPLA_BUTTON
  sendFlash(sender, PSTR("<div class='box' data-nx-page='buttons'>"));
  multiclick.send(sender);
  holdTime.send(sender);
  gesture.send(sender);
  sendFlash(sender, PSTR("</div>"));
#endif
#endif
  sendFlash(sender, PSTR("<div class='box' data-nx-page='additional'>"));
  statusLed.send(sender);
  sendFlash(sender, PSTR("</div>"));
  sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
  form.end();
#ifdef SUPLA_IO_PARAMETERS
  sendFlash(sender, PSTR("<script>(function(){"
      "var p=new URLSearchParams(location.search),g=p.get('gpio'),c=p.get('channel');"
      "var f=document.querySelector('form[action=\"/io-parameters\"]');"
      "if(!f)return;"
      "var t=g&&/^\\d+$/.test(g)?document.getElementById('gpio-'+g):null;"
      "var r=c&&/^\\d+$/.test(c)?document.getElementById('roller-'+c):null;"
      "if(!t&&c&&/^\\d+$/.test(c))t=r||document.getElementById('startup'+c);"
      "var v=document.createElement('div');v.className='io-groups';f.insertBefore(v,f.querySelector('button[type=submit]'));"
      "function box(g){var id='io-group-'+g,d=document.getElementById(id);if(d)return d;"
      "d=document.createElement('div');d.id=id;d.className='box';d.style.setProperty('--io-group',g);"
      "var s=document.createElement('h3');s.textContent=g?'" S_DEVICE_GROUP " '+g:'" S_ADDITIONAL_SETTINGS "';"
      "d.appendChild(s);v.appendChild(d);return d;}"
      "f.querySelectorAll('[data-io-group]').forEach(function(n){var d=box(Number(n.dataset.ioGroup));"
      "var title=n.parentElement.querySelector('h3').textContent;"
      "if(d.lastTitle!==title){var h=document.createElement('h4');h.textContent=title;d.appendChild(h);d.lastTitle=title;}"
      "d.appendChild(n);});"
      "f.querySelectorAll('.io-group-source').forEach(function(n){n.remove();});"
      "for(var n=f.firstElementChild,next;n;n=next){next=n.nextElementSibling;"
      "if(n!==v&&!n.matches('style,script,button,input')){"
      "if(n.classList.contains('box')){n.style.setProperty('--io-group',999);v.appendChild(n);}"
      "else box(0).appendChild(n);}}"
      "var b=t&&t.closest('[id^=io-group-]');"
      "if(b){var a=r&&r.closest('[id^=io-group-]');"
      "v.querySelectorAll(':scope>.box').forEach(function(n){"
      "n.removeAttribute('data-nx-page');"
      "if(n!==b&&n!==a)n.style.display='none';});"
      "b.scrollIntoView();}"
      "else{for(const n of v.children)if(!n.dataset.nxPage)n.dataset.nxPage=n.id.startsWith('io-group-')&&n.id!=='io-group-0'?'groups':'additional';"
      "var page=t&&t.closest('[data-nx-page]');"
      "if(page)document.getElementById('nx-tabs').dataset.initial=page.dataset.nxPage.split(' ')[0];}"
      "})();</script>"));
#endif
}

bool IoParameter::handlePost(Supla::EspWebServer *server) {
  auto *request = server->getServerPtr();
  if (server->isCsrfTokenValid(request->arg("csrf").c_str())) return false;
  request->send(403, "text/plain", "Invalid CSRF token");
  return true;
}

bool IoParameter::handleResponse(const char *key, const char *value) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  if (!strcmp(key, "led")) {
    if (value[0] < '0' || value[0] > '2' || value[1]) return false;
    int8_t previous = 0;
    cfg->getInt8(Supla::ConfigTag::StatusLedCfgTag, &previous);
    if (previous != value[0] - '0' && statusLed.handleResponse(key, value))
      cfg->saveWithDelay(500);
    return true;
  }
#ifdef SUPLA_IO_PARAMETERS
#ifdef SUPLA_VIRTUAL_RELAY
  if (VirtualRelays::handle(key, value)) return true;
#endif
  if (OutputStartup::handle(key, value)) return true;
#ifdef SUPLA_RGBW
  if (LightingSettings::handle(key, value)) return true;
#endif
#ifdef SUPLA_OUTPUT_PROTECTION
  if (OutputProtection::handle(key, value)) return true;
#endif
#ifdef SUPLA_BUTTON
  if (gesture.handleResponse(key, value)) return true;
  const bool click = !strcmp(key, Supla::ConfigTag::BtnMulticlickTag);
  if (click || !strcmp(key, Supla::ConfigTag::BtnHoldTag)) {
    uint32_t previous = click ? 300 : 700;
    cfg->getUInt32(key, &previous);
    const int32_t requested = floatStringToInt(value, 3);
    if (requested < 200 || requested > 10000 || static_cast<uint32_t>(requested) == previous) return true;
    if (click) multiclick.handleResponse(key, value);
    else holdTime.handleResponse(key, value);
    uint32_t current;
    if (cfg->getUInt32(key, &current) && current != previous) {
      cfg->saveWithDelay(500);
      WebMessage::requireRestart();
    }
    return true;
  }
  if (ButtonParameter::handleResponse(key, value))
    return true;
#endif
#ifdef SUPLA_GPIO_PARAMETERS
  const bool isLevel = strncmp(key, "gpioLevel", 9) == 0;
  const bool isPullup = strncmp(key, "gpioPullup", 10) == 0;
  if (!isLevel && !isPullup)
    return false;

  const int gpio = atoi(key + (isLevel ? 9 : 10));
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    auto &channel = config.channels[i];
    const ::ChannelType type = channel.type;
    if (channel.gpio != gpio || !isElectricalGpio(type) || (isPullup && !hasPullupSetting(type)))
      continue;

#ifdef SUPLA_IMPULSE_COUNTER
    const auto previousFlags = channel.flags;
#endif
    if ((isLevel && atoi(value) != 0) || (isPullup && atoi(value) == 0))
      channel.flags |= isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP;
    else
      channel.flags &= ~(isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP);
    saveChannels();
#ifdef SUPLA_IMPULSE_COUNTER
    if (type == CHANNEL_IMPULSE_COUNTER && channel.flags != previousFlags)
      WebMessage::requireRestart();
#endif
    return true;
  }
  return true;
#endif
#endif
  return false;
}

void IoParameter::onProcessingEnd() {
#ifdef SUPLA_IO_PARAMETERS
#ifdef SUPLA_RGBW
  LightingSettings::save();
#endif
#ifdef SUPLA_VIRTUAL_RELAY
  VirtualRelays::save();
#endif
#ifdef SUPLA_OUTPUT_PROTECTION
  OutputProtection::save();
#endif
#ifdef SUPLA_BUTTON
  ButtonParameter::onProcessingEnd();
#endif
#endif
}

}  // namespace Html
}  // namespace Supla
