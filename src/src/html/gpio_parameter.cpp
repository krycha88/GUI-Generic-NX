// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gpio_parameter.h"
#include "../language/language.h"
#include "../network/flash_web.h"

#ifdef SUPLA_IO_PARAMETERS

#include "../device/device_config.h"
#include "../device/storage.h"
#ifdef SUPLA_ROLLERSHUTTER
#include "../device/channel_manager.h"
#include "../io_expander/io_expander.h"
#include <supla/channels/channel.h>
#include "web_message.h"
extern ChannelManager cm;
#endif
#ifdef SUPLA_ADC
#include "../sensor/AdcPin.h"
#include "web_message.h"
#endif
#include "../device/output_startup.h"
#ifdef SUPLA_VIRTUAL_RELAY
#include "../device/virtual_relays.h"
#include "web_message.h"
#endif
#ifdef SUPLA_OUTPUT_PROTECTION
#include "../device/output_protection.h"
#endif
#ifdef SUPLA_BUTTON
#include "button_parameter.h"
#endif

namespace Supla {
namespace Html {

#ifdef SUPLA_ROLLERSHUTTER
static int rollerGroup(int channel) {
  for (const auto &entry : cm.rollers)
    if (entry.second.ptr && entry.second.ptr->getChannelNumber() == channel)
      return entry.second.index;
#ifdef SUPLA_IO_EXPANDER
  for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
    const auto *pin = Supla::IoExpander::getPinConfig(i);
    if (!pin) break;
    if (pin->function == Supla::IoExpander::PIN_ROLLER_SHUTTER_UP && pin->suplaChannel == channel)
      return pin->group;
  }
#endif
  return -2;
}

static void sendRollerButtonParameters(Supla::WebSender *sender) {
  bool opened = false;
  for (auto roller = Supla::Channel::Begin(); roller; roller = roller->next()) {
    if (!roller->isRollerShutterRelayType()) continue;
    const int group = rollerGroup(roller->getChannelNumber());
    if (group == -2) continue;
    if (!opened) {
      sendFlash(sender, PSTR("<div class=\"box io-group-source\">"));
      sender->tag("h3").body(flashText(sender, PSTR(S_ROLLER_BUTTONS)));
      opened = true;
    }
    const int channel = roller->getChannelNumber();
    char title[40];
    snprintf(title, sizeof(title), "roller-%d", channel);
    auto settings = sender->tag("div");
    settings.attr("id", title).attr("data-io-group", group).close();
    SUPLA_WEB_SNPRINTF(title, sizeof(title), S_CHANNEL_FMT, channel);
    sender->tag("h4").body(title);
    Supla::Config::generateKey(title, channel, "rs_btn");
    const bool held = rollerButtonsHeld(channel);
    labeledFieldP(sender, title, PSTR(S_ROLLER_BUTTON_MODE), [&]() {
      sender->selectInput(title, title, [&]() {
        selectOptionP(sender, 0, PSTR(S_ROLLER_BUTTON_AUTO), !held);
        selectOptionP(sender, 1, PSTR(S_ROLLER_BUTTON_HELD), held);
      });
    });
    settings.end();
  }
  if (opened) sendFlash(sender, PSTR("</div>"));
}

static bool handleRollerButtonParameter(const char *key, const char *value) {
  for (auto roller = Supla::Channel::Begin(); roller; roller = roller->next()) {
    if (!roller->isRollerShutterRelayType()) continue;
    const int channel = roller->getChannelNumber();
    if (rollerGroup(channel) == -2) continue;
    char expected[16];
    Supla::Config::generateKey(expected, channel, "rs_btn");
    if (strcmp(key, expected) != 0) continue;
    if (!value || (value[0] != '0' && value[0] != '1') || value[1] != 0) return true;
    const bool held = value[0] == '1';
    if (held == rollerButtonsHeld(channel)) return true;
    auto cfg = Supla::Storage::ConfigInstance();
    if (cfg && (held ? cfg->setUInt8(key, 1) : cfg->eraseKey(key))) {
      cfg->saveWithDelay(1000);
      WebMessage::requireRestart();
    } else {
      WebMessage::error(PSTR(S_SAVE_FAILED));
    }
    return true;
  }
  return false;
}
#endif

#ifdef SUPLA_GPIO_PARAMETERS
static bool isElectricalGpio(::ChannelType type) {
  type = channelBase(type);
#ifdef SUPLA_ROLLERSHUTTER
  if (type == CHANNEL_ROLLER_SHUTTER_MOTOR_UP || type == CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN)
    return true;
#endif
  return type == CHANNEL_RELAY || type == CHANNEL_LED ||
         type == CHANNEL_STATUS_LED || type == CHANNEL_BINARY_SENSOR ||
         type == CHANNEL_HVAC;
}

#endif

static const char *electricalTypeName(::ChannelType type) {
  switch (channelBase(type)) {
    case CHANNEL_RELAY: return PSTR(S_FN_RELAY);
    case CHANNEL_LED: return PSTR("LED");
    case CHANNEL_STATUS_LED: return PSTR(S_FN_STATUS_LED);
    case CHANNEL_BINARY_SENSOR: return PSTR(S_FN_BINARY_SENSOR);
    case CHANNEL_HVAC: return PSTR(S_FN_HVAC_OUTPUT);
#ifdef SUPLA_ROLLERSHUTTER
    case CHANNEL_ROLLER_SHUTTER_MOTOR_UP: return PSTR(S_ROLLER_SHUTTER_UP);
    case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN: return PSTR(S_ROLLER_SHUTTER_DOWN);
#endif
    default: return PSTR("");
  }
}

IoParameter::IoParameter() : Supla::CustomHtmlElement("/io-parameters", HTML_SECTION_BUTTON_AFTER) {
}

void IoParameter::send(Supla::WebSender *sender) {
  sender->tag("button").attr("type", "button")
      .attr("onclick", "location.href='/io-parameters'").body(flashText(sender, PSTR(S_IO_PARAMETERS)));
}

static void sendElectricalSettings(Supla::WebSender *sender, ::ChannelType expectedType) {
  bool hasType = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    if (config.channels[i].gpio >= 0 && channelBase(config.channels[i].type) == expectedType) {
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
    if (channel.gpio < 0 || channelBase(channel.type) != expectedType || channel.group != group)
      continue;

    auto settings = sender->tag("div");
    settings.attr("class", "gpio-settings").attr("data-io-group", group)
        .attr("style", "margin:0 -10px;padding:0 10px");

    char title[40];
    snprintf(title, sizeof(title), "gpio-%d", channel.gpio);
    settings.attr("id", title);
    settings.close();
    snprintf(title, sizeof(title), "GPIO %d", channel.gpio);
    sender->tag("h4").body(title);

    char name[20];
    snprintf(name, sizeof(name), "gpioLevel%d", channel.gpio);
    labeledFieldP(sender,
        name, PSTR(S_ACTIVE_STATE),
        [&]() {
          sender->selectInput(name, name, [&]() {
            selectOptionP(sender, 0, PSTR(S_ACTIVE_LOW), !channelIsInverted(channel.type));
            selectOptionP(sender, 1, PSTR(S_ACTIVE_HIGH), channelIsInverted(channel.type));
          });
        },
        "form-field");

    if (expectedType == CHANNEL_RELAY)
      OutputStartup::send(sender, channel.suplaChannelNumber);

    if (expectedType == CHANNEL_BINARY_SENSOR) {
      snprintf(name, sizeof(name), "gpioPullup%d", channel.gpio);
      labeledFieldP(sender,
          name, PSTR(S_INTERNAL_PULLUP),
          [&]() {
            sender->selectInput(name, name, [&]() {
              selectOptionP(sender, 1, PSTR(S_ENABLED), channelUsesPullup(channel.type));
              selectOptionP(sender, 0, PSTR(S_DISABLED), !channelUsesPullup(channel.type));
            });
          },
          "form-field");
    }
    settings.end();
  }
  box.end();
}

void IoParameter::sendCustom(Supla::WebSender *sender) {
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/io-parameters").close();
  sendFlash(sender, PSTR(
      "<style>.button-settings h4+.form-field,.gpio-settings h4+.form-field{border-top:0}"
      ".io-groups{display:flex;flex-direction:column}"
      ".io-groups>.box{order:var(--io-group)}"
      "#io-group-0{order:999}</style>"));

#ifdef SUPLA_BUTTON
  ButtonParameter::send(sender);
#endif
  sendElectricalSettings(sender, CHANNEL_RELAY);
  OutputStartup::send(sender);
#ifdef SUPLA_VIRTUAL_RELAY
  VirtualRelays::send(sender);
  WebMessage::send(sender);
#endif
#ifdef SUPLA_GPIO_PARAMETERS
#ifdef SUPLA_ROLLERSHUTTER
  sendElectricalSettings(sender, CHANNEL_ROLLER_SHUTTER_MOTOR_UP);
  sendElectricalSettings(sender, CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN);
  sendRollerButtonParameters(sender);
#endif
  sendElectricalSettings(sender, CHANNEL_LED);
  sendElectricalSettings(sender, CHANNEL_STATUS_LED);
  sendElectricalSettings(sender, CHANNEL_BINARY_SENSOR);
#endif

#ifdef SUPLA_OUTPUT_PROTECTION
  OutputProtection::send(sender);
#endif

#ifdef SUPLA_ADC
  Adc::send(sender);
  WebMessage::send(sender);
#endif
  sender->tag("button").attr("type", "submit").body("Save");
  form.end();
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
      "if(d.lastTitle!==title){var h=document.createElement('h3');h.textContent=title;d.appendChild(h);d.lastTitle=title;}"
      "d.appendChild(n);});"
      "f.querySelectorAll('.io-group-source').forEach(function(n){n.remove();});"
      "for(var n=f.firstElementChild,next;n;n=next){next=n.nextElementSibling;"
      "if(n!==v&&!n.matches('style,script,button,input'))box(0).appendChild(n);}"
      "var b=t&&t.closest('[id^=io-group-]');"
      "if(b){var a=r&&r.closest('[id^=io-group-]');"
      "v.querySelectorAll(':scope>.box').forEach(function(n){"
      "if(n!==b&&n!==a)n.style.display='none';});"
      "b.scrollIntoView();}"
      "})();</script>"));
}

bool IoParameter::handleResponse(const char *key, const char *value) {
#ifdef SUPLA_ROLLERSHUTTER
  if (handleRollerButtonParameter(key, value)) return true;
#endif
#ifdef SUPLA_ADC
  if (Adc::handle(key, value)) return true;
#endif
#ifdef SUPLA_VIRTUAL_RELAY
  if (VirtualRelays::handle(key, value)) return true;
#endif
  if (OutputStartup::handle(key, value)) return true;
#ifdef SUPLA_OUTPUT_PROTECTION
  if (OutputProtection::handle(key, value)) return true;
#endif
#ifdef SUPLA_BUTTON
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
    const ::ChannelType type = channelBase(channel.type);
    if (channel.gpio != gpio || !isElectricalGpio(channel.type) || (isPullup && type != CHANNEL_BINARY_SENSOR))
      continue;

    uint8_t flags = static_cast<uint8_t>(channel.type) & ~CHANNEL_TYPE_MASK;
    if ((isLevel && atoi(value) != 0) || (isPullup && atoi(value) == 0))
      flags |= isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP;
    else
      flags &= ~(isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP);
    channel.type = makeChannelType(type, flags);
    saveChannels();
    return true;
  }
  return true;
#else
  return false;
#endif
}

void IoParameter::onProcessingEnd() {
#ifdef SUPLA_ADC
  Adc::finish();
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
}

}  // namespace Html
}  // namespace Supla

#endif  // SUPLA_IO_PARAMETERS
