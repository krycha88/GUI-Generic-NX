// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "custom_html_generator.h"
#include "../language/language.h"
#include "web_message.h"
#include "settings_pages.h"
#include "gpio_parameter.h"
#include "../sensor/i2c_sensor_parameter.h"
#ifdef SUPLA_SDM
#include "../sensor/sdm.h"
#endif
#ifdef SUPLA_IO_EXPANDER
#include "../io_expander/io_expander.h"
#endif
#include <SuplaDevice.h>
#include <supla/channels/channel.h>
#include <math.h>
#include <cstring>
#include <supla/network/esp_web_server.h>
#if defined(SUPLA_SDM) || defined(SUPLA_PZEM) || defined(SUPLA_HLW8012) || defined(SUPLA_CSE7766) || \
    defined(SUPLA_CSE7761) || defined(SUPLA_BL0939) || defined(SUPLA_BL0942) || defined(SUPLA_ADE7953) || defined(SUPLA_INA219) || defined(SUPLA_ZIGBEE)
#define SUPLA_CHANNEL_READINGS_METER
#endif

namespace Supla {

namespace {
void sendMenuLink(Supla::WebSender *sender, const char *url, const char *label) {
  for (uint8_t i = 0; i < CustomHtmlElement::count(); ++i) {
    if (strcmp(CustomHtmlElement::elements()[i]->getUrl(), url) == 0) {
      sender->tag("a").attr("href", url).attr("class", "wide-link").body(flashText(sender, label));
      return;
    }
  }
}

void sendSupportBanner(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<style>"
      "#project-support{padding:20px;border-radius:16px;box-shadow:none;overflow-wrap:anywhere}"
      "#project-support h3{margin:0 0 8px;font-size:21px;font-weight:600;line-height:1.3;color:#1f2937}"
      "#project-support p{margin:0 0 16px;font-size:16px;color:#4b5563}"
      ".support-actions{display:flex;flex-wrap:wrap;gap:12px}"
      "a.support-link{width:auto;margin:0;background:#c2410c;border:1px solid #c2410c;"
      "min-height:44px;font-size:1em;font-weight:600;text-transform:none;box-shadow:none}"
      "a.support-link:last-child{background:white;color:#c2410c}"
      "#project-support a:focus-visible{outline:2px solid #1f2937;outline-offset:3px}"
      "</style><section id='project-support' class='box' aria-labelledby='support-title'>"
      "<h3 id='support-title'>" S_SUPPORT_TITLE "</h3>"
      "<p>" S_SUPPORT_FUNDING "</p>"));
  Supla::sendFlash(sender, PSTR("<div class='support-actions'>"
      "<a class='wide-link support-link' href='https://buycoffee.to/gui-generic-and-builder' target='_blank' rel='noopener noreferrer'>"
      S_SUPPORT_BUTTON "</a>"
      "<a class='wide-link support-link' href='https://www.paypal.com/paypalme/GUIGenericIBuilder?country.x=PL&amp;locale.x=pl_PL' target='_blank' rel='noopener noreferrer'>"
      S_SUPPORT_PAYPAL "</a></div></section><script>"
      "(async()=>{try{"
      "const buttons=document.querySelectorAll('#project-support a');"
      "const r=await fetch('https://gui-generic-builder.supla.io/f.php?l',"
      "{credentials:'omit',referrerPolicy:'no-referrer'});if(!r.ok)return;"
      "const doc=new DOMParser().parseFromString(await r.text(),'text/html');"
      "[/^https:\\/\\/buycoffee\\.to\\//,/^https:\\/\\/(paypal\\.me|(?:www\\.)?paypal\\.com)\\//].forEach((url,i)=>{"
      "const a=[...doc.links].find(a=>url.test(a.href));if(!a)return;"
      "buttons[i].href=a.href;});"
      "}catch(e){}})();</script>"));
}
}

void CustomHtmlGenerator::sendForm(Supla::WebSender *sender) {
  const bool configMode = SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE;
  if (configMode) Html::SettingsPage::sendGeneral(sender);
  sendSupportBanner(sender);
  WebMessage::sendRestartNotice(sender);
  Supla::sendFlash(sender, PSTR("<style>"
      "#cr{margin:12px 0 20px;border-radius:10px;overflow:hidden}"
      "#cr table{width:100%;table-layout:fixed;border-collapse:collapse;text-align:left;background:#f4f6f8;color:#17212b}"
      "#cr th,#cr td{padding:6px 8px;vertical-align:middle;"
      "text-align:left;border-bottom:1px solid #d6dde3;line-height:1.25;overflow-wrap:anywhere}"
      "#cr th{width:35%;font-weight:600}"
      "#cr th>div{display:block;font-size:.9em;font-weight:400}"
      "#cr th>div:first-child{font-weight:600;white-space:nowrap}"
      "#cr tr:nth-child(even){background:#e8edf1}"
      "#cr tr:last-child>*{border-bottom:0}"
      "</style><div id='cr' aria-live='polite'>"));
  sendChannelReadings(sender);
  Supla::sendFlash(sender, PSTR("</div><script>"
      "(()=>{async function u(){try{if(!document.hidden){"
      "let r=await fetch('/?channel_readings=1',{cache:'no-store'});"
      "if(r.ok){let t=await r.text();if(t.startsWith('<table'))"
      "document.getElementById('cr').innerHTML=t}}"
      "}catch(e){}setTimeout(u,2000)}setTimeout(u,2000)})();"
      "</script>"));
  if (!configMode) Html::SettingsPage::sendGeneral(sender);
  Supla::sendFlash(sender, PSTR("<style>"
      "#settings-menu .menu-group{margin:12px 0}"
      "#settings-menu .menu-group h3{overflow-wrap:anywhere}"
      "#settings-menu a:focus-visible,#settings-menu button:focus-visible{outline:2px solid currentColor;outline-offset:2px}"
      "#settings-menu .menu-items{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px;padding:12px}"
      "#settings-menu .menu-items>*{min-width:0;margin:0}"
      "#settings-menu button,#settings-menu .wide-link{width:100%;min-height:44px;"
      "box-sizing:border-box;margin:0;white-space:normal;overflow-wrap:anywhere}"
      "#settings-menu .wide-link{display:flex;align-items:center;justify-content:center;padding:12px}"
      "@media(max-width:600px){#settings-menu .menu-items{grid-template-columns:1fr}}"
      "</style><nav id='settings-menu' aria-label='" S_MENU_CONFIGURATION "'>"
      "<section class='box menu-group' aria-labelledby='heading-hardware'><h3 id='heading-hardware'>" S_MENU_HARDWARE "</h3><div class='menu-items'>"));
  sendMenuLink(sender, "/gpio", PSTR(S_GPIO_FUNCTIONS));
  sendMenuLink(sender, "/io-parameters", PSTR(S_IO_PARAMETERS));
#ifdef SUPLA_ADC
  sendMenuLink(sender, "/adc", PSTR("ADC Pin"));
#endif
#ifdef SUPLA_I2C_SENSOR_UI
  sendMenuLink(sender, "/i2c-sensors", PSTR(S_I2C_SENSORS));
#endif
#ifdef SUPLA_CALCULATED_SENSORS
  sendMenuLink(sender, "/calculated-sensors", PSTR(S_CALC_MENU));
#endif
#ifdef SUPLA_ULTRASONIC
  sendMenuLink(sender, "/ultrasonic", PSTR(S_ULTRASONIC));
#endif
#ifdef SUPLA_VL53L0X
  sendMenuLink(sender, "/vl53l0x", PSTR("VL53L0X"));
#endif
#ifdef SUPLA_HVAC
  sendMenuLink(sender, "/hvac", PSTR("HVAC"));
#endif
#ifdef SUPLA_DISPLAY
#ifdef SUPLA_OLED
  sendMenuLink(sender, "/oled", PSTR("OLED"));
#else
  sendMenuLink(sender, "/oled", PSTR("TFT"));
#endif
#endif
#ifdef SUPLA_IO_EXPANDER
  sendMenuLink(sender, "/expanders", PSTR(S_IO_EXPANDERS));
#endif
#ifdef SUPLA_METER_CALIBRATION
  sendMenuLink(sender, "/calibrate", PSTR(S_CALIBRATE_ENERGY));
#endif
  CustomHtmlElement::sendMenu(sender, CustomHtmlElement::MenuGroup::Hardware);
  Supla::sendFlash(sender, PSTR("</div></section>"));
#if defined(SUPLA_MQTT) || defined(SUPLA_DIRECT_LINKS) || defined(SUPLA_ZIGBEE) || \
    defined(SUPLA_SUPLAN_ENABLED) || (defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32))
  Supla::sendFlash(sender, PSTR(
      "<section class='box menu-group' aria-labelledby='heading-integrations'><h3 id='heading-integrations'>" S_MENU_INTEGRATIONS "</h3><div class='menu-items'>"));
#ifdef SUPLA_DIRECT_LINKS
  sendMenuLink(sender, "/direct-links", PSTR(S_DIRECT_LINKS));
#endif
#ifdef SUPLA_ZIGBEE
  sendMenuLink(sender, "/zigbee", PSTR("Zigbee"));
#endif
  CustomHtmlElement::sendMenu(sender, CustomHtmlElement::MenuGroup::Integrations);
  Supla::sendFlash(sender, PSTR("</div></section>"));
#endif
  Supla::sendFlash(sender, PSTR(
      "<section class='box menu-group' aria-labelledby='heading-system'><h3 id='heading-system'>" S_MENU_SYSTEM "</h3><div class='menu-items'>"));
  sendMenuLink(sender, "/connectivity", PSTR(S_MENU_CONNECTIVITY));
  sendMenuLink(sender, "/tools", PSTR(S_TOOLS));
  sendMenuLink(sender, "/setup", PSTR(S_CHANGE_PASSWORD));
  CustomHtmlElement::sendMenu(sender, CustomHtmlElement::MenuGroup::System);
  auto form = sender->tag("form");
  form.attr("method", "post").attr("action", "/").close();
  sender->sendCsrfField();
  Supla::sendFlash(sender, PSTR("<button type=\"submit\" name=\"rbt\" value=\"1\">" S_RESTART "</button>"));
  form.end();
  auto logout = sender->tag("form");
  logout.attr("method", "post").attr("action", "/logout").close();
  sender->sendCsrfField();
  Supla::sendFlash(sender, PSTR("<button type=\"submit\">" S_LOGOUT "</button>"));
  logout.end();
  Supla::sendFlash(sender, PSTR("</div></section></nav>"));
}

namespace {
void sendReadingText(Supla::WebSender *sender, const char *text) {
  sender->tag("div").body([&]() { sender->sendStatic(text, static_cast<size_t>(-1), true); });
}

inline void sendReadingValue(Supla::WebSender *sender, const char *name, const char *value, const char *unit) {
  sender->tag("div").body([&]() {
    sender->sendStatic(name, static_cast<size_t>(-1), true);
    sender->sendStatic(PSTR(": "));
    if (!value) {
      sender->sendStatic(PSTR(S_VALUE_UNAVAILABLE));
      return;
    }
    sender->sendSafe(value);
    sender->sendStatic(PSTR(" "));
    sender->sendStatic(unit, static_cast<size_t>(-1), true);
  });
}

inline void sendReading(Supla::WebSender *sender, const char *name, double value, const char *unit) {
  char text[96];
  if (isfinite(value)) {
    int size = SUPLA_WEB_SNPRINTF(text, sizeof(text), "%.3f", value);
    if (size <= 0 || size >= static_cast<int>(sizeof(text))) {
      sendReadingValue(sender, name, nullptr, unit);
      return;
    }
    for (int i = 0; i < 3 && text[size - 1] == '0'; ++i) text[--size] = '\0';
    if (text[size - 1] == '.') text[--size] = '\0';
    sendReadingValue(sender, name, text, unit);
  } else sendReadingValue(sender, name, nullptr, unit);
}

inline void sendIntegerReading(Supla::WebSender *sender, const char *name, int value, const char *unit) {
  char text[12];
  SUPLA_WEB_SNPRINTF(text, sizeof(text), "%d", value);
  sendReadingValue(sender, name, text, unit);
}

#ifdef SUPLA_CHANNEL_READINGS_METER
void sendMeterReadings(Supla::WebSender *sender, Supla::Channel *channel) {
  TElectricityMeter_ExtendedValue_V3 meter = {};
  if (!channel->getExtValueAsElectricityMeter(&meter)) {
    sendReadingText(sender, PSTR(S_READINGS_UNAVAILABLE));
    return;
  }
  auto flags = meter.measured_values;
#ifdef SUPLA_SDM
  const auto *sdm = Sdm::findByChannel(channel->getChannelNumber());
  if (sdm) {
    if (flags & EM_VAR_CURRENT_OVER_65A) flags |= EM_VAR_CURRENT;
    if (flags & EM_VAR_POWER_ACTIVE_KW) flags |= EM_VAR_POWER_ACTIVE;
    if (flags & EM_VAR_POWER_REACTIVE_KVAR) flags |= EM_VAR_POWER_REACTIVE;
    if (flags & EM_VAR_POWER_APPARENT_KVA) flags |= EM_VAR_POWER_APPARENT;
    if (sdm->meter.separateTotals()) {
      sender->tag("strong").body(S_SDM_TOTAL);
      if (flags & EM_VAR_FORWARD_ACTIVE_ENERGY)
        sendReading(sender, PSTR(S_IMPORTED_ENERGY), meter.total_forward_active_energy[0] / 100000.0, PSTR("kWh"));
      if (flags & EM_VAR_REVERSE_ACTIVE_ENERGY)
        sendReading(sender, PSTR(S_EXPORTED_ENERGY), meter.total_reverse_active_energy[0] / 100000.0, PSTR("kWh"));
      flags &= ~(EM_VAR_FORWARD_ACTIVE_ENERGY | EM_VAR_REVERSE_ACTIVE_ENERGY);
      if (!sdm->meter.hasPhaseReadings()) {
        if (meter.m_count && (flags & EM_VAR_POWER_ACTIVE))
          sendReading(sender, PSTR(S_ACTIVE_POWER), meter.m[0].power_active[0] / 100000.0, (flags & EM_VAR_POWER_ACTIVE_KW) ? PSTR("kW") : PSTR("W"));
        return;
      }
    }
  }
#endif
  if (meter.m_count > 0 && (flags & EM_VAR_FREQ))
    sendReading(sender, PSTR(S_FREQUENCY), meter.m[0].freq / 100.0, PSTR("Hz"));
  for (int phase = 0; phase < 3; ++phase) {
    if ((phase == 1 && (channel->getFlags() & SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED)) ||
        (phase == 2 && (channel->getFlags() & SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED)))
      continue;
    char name[24];
    SUPLA_WEB_SNPRINTF(name, sizeof(name), S_PHASE_FMT, phase + 1);
    sender->tag("strong").body(name);
    if (meter.m_count > 0) {
      const auto &m = meter.m[0];
      if (flags & EM_VAR_VOLTAGE) sendReading(sender, PSTR(S_VOLTAGE), m.voltage[phase] / 100.0, PSTR("V"));
      if (flags & EM_VAR_CURRENT) sendReading(sender, PSTR(S_CURRENT), m.current[phase] / ((flags & EM_VAR_CURRENT_OVER_65A) ? 100.0 : 1000.0), PSTR("A"));
      if (flags & EM_VAR_POWER_ACTIVE) sendReading(sender, PSTR(S_ACTIVE_POWER), m.power_active[phase] / 100000.0, (flags & EM_VAR_POWER_ACTIVE_KW) ? PSTR("kW") : PSTR("W"));
      if (flags & EM_VAR_POWER_REACTIVE) sendReading(sender, PSTR(S_REACTIVE_POWER), m.power_reactive[phase] / 100000.0, (flags & EM_VAR_POWER_REACTIVE_KVAR) ? PSTR("kvar") : PSTR("var"));
      if (flags & EM_VAR_POWER_APPARENT) sendReading(sender, PSTR(S_APPARENT_POWER), m.power_apparent[phase] / 100000.0, (flags & EM_VAR_POWER_APPARENT_KVA) ? PSTR("kVA") : PSTR("VA"));
      if (flags & EM_VAR_POWER_FACTOR) sendReading(sender, PSTR(S_POWER_FACTOR), m.power_factor[phase] / 1000.0, PSTR(""));
      if (flags & EM_VAR_PHASE_ANGLE) sendReading(sender, PSTR(S_PHASE_ANGLE), m.phase_angle[phase] / 10.0, PSTR("deg"));
    }
    if (flags & EM_VAR_FORWARD_ACTIVE_ENERGY) sendReading(sender, PSTR(S_IMPORTED_ENERGY), meter.total_forward_active_energy[phase] / 100000.0, PSTR("kWh"));
    if (flags & EM_VAR_REVERSE_ACTIVE_ENERGY) sendReading(sender, PSTR(S_EXPORTED_ENERGY), meter.total_reverse_active_energy[phase] / 100000.0, PSTR("kWh"));
    if (flags & EM_VAR_FORWARD_REACTIVE_ENERGY) sendReading(sender, PSTR(S_IMPORTED_REACTIVE_ENERGY), meter.total_forward_reactive_energy[phase] / 100000.0, PSTR("kvarh"));
    if (flags & EM_VAR_REVERSE_REACTIVE_ENERGY) sendReading(sender, PSTR(S_EXPORTED_REACTIVE_ENERGY), meter.total_reverse_reactive_energy[phase] / 100000.0, PSTR("kvarh"));
  }
  if (flags & EM_VAR_FORWARD_ACTIVE_ENERGY_BALANCED) sendReading(sender, PSTR(S_BALANCED_IMPORTED_ENERGY), meter.total_forward_active_energy_balanced / 100000.0, PSTR("kWh"));
  if (flags & EM_VAR_REVERSE_ACTIVE_ENERGY_BALANCED) sendReading(sender, PSTR(S_BALANCED_EXPORTED_ENERGY), meter.total_reverse_active_energy_balanced / 100000.0, PSTR("kWh"));
  if (flags & EM_VAR_VOLTAGE_PHASE_ANGLE_12) sendReading(sender, PSTR(S_VOLTAGE_ANGLE " L1-L2"), meter.voltage_phase_angle_12 / 10.0, PSTR("deg"));
  if (flags & EM_VAR_VOLTAGE_PHASE_ANGLE_13) sendReading(sender, PSTR(S_VOLTAGE_ANGLE " L1-L3"), meter.voltage_phase_angle_13 / 10.0, PSTR("deg"));
  if (flags & EM_VAR_VOLTAGE_PHASE_SEQUENCE) sendReadingText(sender, (meter.phase_sequence & EM_PHASE_SEQUENCE_VOLTAGE) ? PSTR(S_VOLTAGE_SEQUENCE ": 132") : PSTR(S_VOLTAGE_SEQUENCE ": 123"));
  if (flags & EM_VAR_CURRENT_PHASE_SEQUENCE) sendReadingText(sender, (meter.phase_sequence & EM_PHASE_SEQUENCE_CURRENT) ? PSTR(S_CURRENT_SEQUENCE ": 132") : PSTR(S_CURRENT_SEQUENCE ": 123"));
}
#endif
}

void CustomHtmlGenerator::sendChannelReadings(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<table><tbody>"));
  const auto sendChannel = [sender](Channel *channel) {
    auto row = sender->tag("tr");
    row.close();
    char label[40];
    SUPLA_WEB_SNPRINTF(label, sizeof(label), S_CHANNEL_FMT, channel->getChannelNumber());
    sender->tag("th").attr("scope", "row").body([&]() {
      sender->tag("div").body(label);
      if (channel->getInitialCaption()) sender->tag("div").body(channel->getInitialCaption());
    });
    sender->tag("td").body([&]() {
      if (!channel->isStateOnline() || channel->isStateOnlineAndNotAvailable()) {
        sendReadingText(sender, PSTR(S_UNAVAILABLE));
        return;
      }
#ifdef SUPLA_ROLLERSHUTTER
      const auto function = channel->getDefaultFunction();
      if (function == SUPLA_CHANNELFNC_CONTROLLINGTHEROLLERSHUTTER ||
          function == SUPLA_CHANNELFNC_CONTROLLINGTHEFACADEBLIND ||
          function == SUPLA_CHANNELFNC_ROLLER_GARAGE_DOOR) {
        if (channel->getValueIsCalibrating()) sendReadingText(sender, PSTR(S_CALIBRATING));
        else sendIntegerReading(sender, PSTR(S_CLOSED), channel->getValueClosingPercentage(), PSTR("%"));
        if (function == SUPLA_CHANNELFNC_CONTROLLINGTHEFACADEBLIND)
          sendIntegerReading(sender, PSTR(S_TILT), channel->getValueTilt(), PSTR("%"));
        return;
      }
#endif
      switch (channel->getChannelType()) {
#ifdef SUPLA_IMPULSE_COUNTER
        case SUPLA_CHANNELTYPE_IMPULSE_COUNTER: {
          char text[21];
          SUPLA_WEB_SNPRINTF(text, sizeof(text), "%llu",
                             static_cast<unsigned long long>(channel->getValueInt64()));
          sendReadingValue(sender, PSTR(S_FN_IMPULSE_COUNTER), text, PSTR(""));
          break;
        }
#endif
#if defined(SUPLA_THERMOMETER) || defined(SUPLA_DIRECT_LINKS)
        case SUPLA_CHANNELTYPE_THERMOMETER:
          sendReading(sender, PSTR(S_TEMPERATURE), channel->getValueDouble() <= -273 ? NAN : channel->getValueDouble(), PSTR("\xC2\xB0" "C")); break;
#endif
#if defined(SUPLA_THERM_HYGRO) || defined(SUPLA_DIRECT_LINKS)
        case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR:
          sendReading(sender, PSTR(S_TEMPERATURE), channel->getValueDoubleFirst() <= -273 ? NAN : channel->getValueDoubleFirst(), PSTR("\xC2\xB0" "C"));
          sendReading(sender, PSTR(S_HUMIDITY), channel->getValueDoubleSecond() < 0 ? NAN : channel->getValueDoubleSecond(), PSTR("%")); break;
        case SUPLA_CHANNELTYPE_HUMIDITYSENSOR: sendReading(sender, PSTR(S_HUMIDITY), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), PSTR("%")); break;
#endif
#ifdef SUPLA_PRESSURE_SENSOR
        case SUPLA_CHANNELTYPE_PRESSURESENSOR: sendReading(sender, PSTR(S_PRESSURE), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), PSTR("hPa")); break;
#endif
#if defined(SUPLA_BH1750) || defined(SUPLA_ACS758) || defined(SUPLA_ZIGBEE) || defined(SUPLA_DISTANCE_SENSOR) || defined(SUPLA_ADC) || defined(SUPLA_SDM)
        case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT:
#ifdef SUPLA_SDM
          if (Sdm::findByChannel(channel->getChannelNumber())) {
            sendReading(sender, PSTR(S_ACTIVE_POWER), channel->getValueDouble(), PSTR("W"));
            break;
          }
#endif
          sendReading(sender, PSTR(S_VALUE), channel->getValueDouble(), PSTR("")); break;
#endif
#if defined(SUPLA_LIMIT_SWITCH) || defined(SUPLA_ZIGBEE)
        case SUPLA_CHANNELTYPE_BINARYSENSOR: sendReadingText(sender, channel->getValueBool() ? PSTR(S_SENSOR_ACTIVE) : PSTR(S_SENSOR_INACTIVE)); break;
#endif
#if defined(SUPLA_RELAY) || defined(SUPLA_ROLLERSHUTTER) || defined(SUPLA_ZIGBEE)
        case SUPLA_CHANNELTYPE_RELAY: sendReadingText(sender, channel->getValueBool() ? PSTR(S_RELAY_ON) : PSTR(S_RELAY_OFF)); break;
#endif
#if defined(SUPLA_RGBW) || defined(SUPLA_ZIGBEE)
        case SUPLA_CHANNELTYPE_DIMMER:
        case SUPLA_CHANNELTYPE_RGBLEDCONTROLLER:
        case SUPLA_CHANNELTYPE_DIMMERANDRGBLED:
          if (channel->getChannelType() != SUPLA_CHANNELTYPE_RGBLEDCONTROLLER)
            sendIntegerReading(sender, PSTR(S_BRIGHTNESS), channel->getValueBrightness(), PSTR("%"));
          if (channel->getChannelType() != SUPLA_CHANNELTYPE_DIMMER) {
            SUPLA_WEB_SNPRINTF(label, sizeof(label), "RGB: %u, %u, %u", channel->getValueRed(), channel->getValueGreen(), channel->getValueBlue());
            sender->tag("div").body(label);
            sendIntegerReading(sender, PSTR(S_COLOR_BRIGHTNESS), channel->getValueColorBrightness(), PSTR("%"));
          }
          sendIntegerReading(sender, PSTR(S_WHITE_TEMPERATURE_RAW), channel->getValueWhiteTemperature(), PSTR("")); break;
#endif
#ifdef SUPLA_CHANNEL_READINGS_METER
        case SUPLA_CHANNELTYPE_ELECTRICITY_METER: sendMeterReadings(sender, channel); break;
#endif
#ifdef SUPLA_SDM
        case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_METER:
          if (Sdm::findByChannel(channel->getChannelNumber()))
            sendReading(sender, PSTR(S_VALUE), channel->getValueDouble(), PSTR("kWh"));
          else
            sendReadingText(sender, PSTR(S_UNSUPPORTED_CHANNEL_TYPE));
          break;
#endif
#ifdef SUPLA_HVAC
        case SUPLA_CHANNELTYPE_HVAC:
          sender->tag("div").body(channel->getHvacModeCstr());
          if (channel->getHvacIsOnRaw() > 2) sendIntegerReading(sender, PSTR(S_OUTPUT), channel->getHvacIsOnPercent(), PSTR("%"));
          else sendReadingText(sender, channel->getHvacIsOnBool() ? PSTR(S_OUTPUT_ON) : PSTR(S_OUTPUT_OFF));
          if (channel->isHvacFlagSetpointTemperatureHeatSet()) sendReading(sender, PSTR(S_HEATING_SETPOINT), channel->getHvacSetpointTemperatureHeat() / 100.0, PSTR("\xC2\xB0" "C"));
          if (channel->isHvacFlagSetpointTemperatureCoolSet()) sendReading(sender, PSTR(S_COOLING_SETPOINT), channel->getHvacSetpointTemperatureCool() / 100.0, PSTR("\xC2\xB0" "C"));
          if (channel->isHvacFlagThermometerError()) sendReadingText(sender, PSTR(S_THERMOMETER_ERROR));
          break;
#endif
#if defined(SUPLA_BUTTON) || defined(SUPLA_ZIGBEE)
        case SUPLA_CHANNELTYPE_ACTIONTRIGGER: sendReadingText(sender, PSTR(S_ACTION_TRIGGER_NO_READING)); break;
#endif
        default: sendReadingText(sender, PSTR(S_UNSUPPORTED_CHANNEL_TYPE)); break;
      }
    });
  };
#ifdef SUPLA_IO_EXPANDER
  if (IoExpander::hasDevices()) {
    Channel *channels[SUPLA_CHANNELMAXCOUNT] = {};
    for (auto channel = Channel::Begin(); channel; channel = channel->next()) {
      const auto number = channel->getChannelNumber();
      if (number >= 0 && number < SUPLA_CHANNELMAXCOUNT)
        channels[number] = channel;
    }
    for (uint8_t order = 0; order < 7; ++order) {
      for (auto channel : channels) {
        if (!channel) continue;
        uint8_t channelOrder = 6;
        const auto function = channel->getDefaultFunction();
        if (function == SUPLA_CHANNELFNC_CONTROLLINGTHEROLLERSHUTTER ||
            function == SUPLA_CHANNELFNC_CONTROLLINGTHEFACADEBLIND ||
            function == SUPLA_CHANNELFNC_ROLLER_GARAGE_DOOR) channelOrder = 1;
        else {
          switch (channel->getChannelType()) {
            case SUPLA_CHANNELTYPE_RELAY: channelOrder = 0; break;
            case SUPLA_CHANNELTYPE_DIMMER:
            case SUPLA_CHANNELTYPE_RGBLEDCONTROLLER:
            case SUPLA_CHANNELTYPE_DIMMERANDRGBLED: channelOrder = 2; break;
            case SUPLA_CHANNELTYPE_HVAC: channelOrder = 3; break;
            case SUPLA_CHANNELTYPE_ACTIONTRIGGER: channelOrder = 4; break;
            case SUPLA_CHANNELTYPE_BINARYSENSOR: channelOrder = 5; break;
            default: break;
          }
        }
        if (channelOrder == order) sendChannel(channel);
      }
    }
  } else
#endif
  {
    for (auto channel = Channel::Begin(); channel; channel = channel->next())
      sendChannel(channel);
  }
  Supla::sendFlash(sender, PSTR("</tbody></table>"));
}


const char wrapperBegin[] PROGMEM =
    "<div class=\"wrapper\">"
    "<div class=\"content\">";

void CustomHtmlGenerator::sendPage(Supla::WebSender *sender, bool dataSaved, bool includeSessionLinks) {
  sendHeaderBegin(sender);
  sendHeader(sender);
  sendHeaderEnd(sender);
  sendBodyBegin(sender);
  if (dataSaved) sendDataSaved(sender);
  Supla::sendFlash(sender, wrapperBegin);
  sendLogo(sender);
  Supla::sendFlash(sender, PSTR("<div id='loader'>" S_LOADING "</div>"));
  Supla::sendFlash(sender, PSTR("<div class='form' id='form_content'>"));
  sendDeviceInfo(sender);
  sendForm(sender);
  if (includeSessionLinks) sendSessionLinks(sender);
  Supla::sendFlash(sender, PSTR("</div></div></div>"));
  sendBodyEnd(sender);
}

void CustomHtmlGenerator::sendDataSaved(Supla::WebSender *sender) {
  if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE) {
    HtmlGenerator::sendDataSaved(sender);
    return;
  }
  Supla::sendFlash(sender, PSTR("<div id=\"msg\">" S_DATA_SAVED "</div>"));
}

void CustomHtmlGenerator::sendPageBegin(Supla::WebSender *sender) {
  sendHeaderBegin(sender);
  sendHeader(sender);
  sendHeaderEnd(sender);
  sendBodyBegin(sender);

  Supla::sendFlash(sender, wrapperBegin);
  sendLogo(sender);
  Supla::sendFlash(sender, PSTR("<div id='loader'>" S_LOADING "</div>"));

  Supla::sendFlash(sender, PSTR("<div class='form' id='form_content'>"));
  sendDeviceInfo(sender);
  sendSupportBanner(sender);

  WebMessage::sendRestartNotice(sender);
  WebMessage::send(sender);
}

void CustomHtmlGenerator::sendPageEnd(Supla::WebSender *sender) {
#ifdef SUPLA_GPIO_CONFIG_LINKS
  auto request = static_cast<Supla::EspWebServer*>(Supla::WebServer::Instance())->getServerPtr();
  const auto &uri = request->uri();
  if (uri == "/io-parameters" || uri == "/hvac" ||
#ifdef SUPLA_SDM
      uri == "/sdm" ||
#endif
      uri == "/i2c-sensors" || uri == "/ultrasonic" || uri == "/adc")
    sender->tag("a").attr("href", "/gpio").attr("class", "wide-link")
        .body(flashText(sender, PSTR(S_GPIO_FUNCTIONS)));
#endif
  Supla::sendFlash(sender, PSTR("<button type=\"button\" onclick=\"location.href='/';\">"
      S_HOME
      "</button>"));
  Supla::sendFlash(sender, PSTR("</div></div></div>"));
  sendBodyEnd(sender);
}

}  // namespace Supla
