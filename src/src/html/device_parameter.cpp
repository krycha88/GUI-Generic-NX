// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../device/gpio_board_profiles.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "../io_expander/io_expander.h"
#include "../network/flash_web.h"
#include "web_message.h"
#include "../language/language.h"
#include "device_parameter.h"
#include "../display/tm1621.h"
#include "../sensor/wts01.h"
#ifdef SUPLA_SDM
#include "../sensor/sdm.h"
#endif
#ifdef SUPLA_THERMOCOUPLE
#include "../sensor/Thermocouple.h"
#endif
#include "gpio_parameter.h"
#ifdef SUPLA_RF433
#include "../rf/rf433.h"
#endif
#ifdef SUPLA_TFT_ILI9341
#include "../display/tft_ili9341.h"
#endif
#ifdef SUPLA_ADC_INPUT
#include "../sensor/AdcPin.h"
#endif
#include "../sensor/i2c_sensor_parameter.h"
#ifdef SUPLA_ULTRASONIC
#include "../sensor/UltrasonicSensor.h"
#endif
#include "../network/lan_config.h"
#include <SuplaDevice.h>
#include <supla/log_wrapper.h>
#ifdef SUPLA_ACS758
#include "../sensor/ACS758.h"
#endif

#include <supla/device/register_device.h>

#if defined(SUPLA_BUTTON) && defined(SUPLA_ROLLERSHUTTER)
#define SUPLA_ROLLER_BUTTON_GPIO
#endif

namespace Supla {
namespace Html {

#ifdef SUPLA_GPIO_CONFIG_LINKS
static const char *gpioParameterPath(::ChannelType type) {
  switch (type) {
#ifdef SUPLA_SDM
    case CHANNEL_SDM_RX:
    case CHANNEL_SDM_TX: return "/sdm";
#endif
#ifdef SUPLA_RF433
    case CHANNEL_RF433_DATA:
    case CHANNEL_RF433_RX:
    case CHANNEL_RF433_TX: return "/rf-buttons";
#endif
#ifdef SUPLA_IO_PARAMETERS
    case CHANNEL_RELAY:
#ifdef SUPLA_BUTTON
    case CHANNEL_BUTTON:
    case CHANNEL_BUTTON_RESISTOR_LADDER:
#endif
#ifdef SUPLA_GPIO_PARAMETERS
    case CHANNEL_LED:
    case CHANNEL_STATUS_LED:
    case CHANNEL_BINARY_SENSOR:
#ifdef SUPLA_IMPULSE_COUNTER
    case CHANNEL_IMPULSE_COUNTER:
#endif
#ifdef SUPLA_ROLLERSHUTTER
    case CHANNEL_ROLLER_SHUTTER_MOTOR_UP:
    case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN:
#endif
#endif
#ifdef SUPLA_RGBW
    case CHANNEL_RGB_R:
    case CHANNEL_RGB_G:
    case CHANNEL_RGB_B:
    case CHANNEL_CCT_WARM:
    case CHANNEL_CCT_COLD:
#endif
      return "/io-parameters";
#endif
#ifdef SUPLA_ADC
    case CHANNEL_ADC: return "/adc";
#endif
#ifdef SUPLA_HVAC
    case CHANNEL_HVAC: return "/hvac";
#endif
#ifdef SUPLA_I2C_SENSOR_UI
    case CHANNEL_I2C_SCL:
    case CHANNEL_I2C_SDA: return "/i2c-sensors";
#endif
#ifdef SUPLA_ULTRASONIC
    case CHANNEL_ULTRASONIC_TRIG:
    case CHANNEL_ULTRASONIC_ECHO: return "/ultrasonic";
#endif
    default: return nullptr;
  }
}
#endif

static void saveGpioConfiguration(bool changed) {
#ifdef SUPLA_ADC
  if (changed && !Adc::syncAndSave()) return;
#endif
  saveChannels();
  if (changed) WebMessage::requireRestart();
}

static bool sameChannelFamily(::ChannelType first, ::ChannelType second) {
  const bool firstRelay = first == CHANNEL_RELAY;
  const bool secondRelay = second == CHANNEL_RELAY;
  if (firstRelay || secondRelay)
    return firstRelay && secondRelay;

  const bool firstButton = first == CHANNEL_BUTTON || first == CHANNEL_BUTTON_RESISTOR_LADDER;
  const bool secondButton = second == CHANNEL_BUTTON || second == CHANNEL_BUTTON_RESISTOR_LADDER;
  if (firstButton || secondButton)
    return firstButton && secondButton;

  return (first == CHANNEL_HVAC) == (second == CHANNEL_HVAC);
}

static bool hasChannelCapacity(::ChannelType type) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const ::ChannelType current = config.channels[i].type;
    if (sameChannelFamily(current, type))
      count++;
  }

  if (type == CHANNEL_RELAY)
    return count < MAX_RELAY_CHANNELS;
  if (type == CHANNEL_BUTTON || type == CHANNEL_BUTTON_RESISTOR_LADDER)
    return count < MAX_BUTTON_CHANNELS;
  if (type == CHANNEL_HVAC)
#if defined(SUPLA_HVAC) && defined(SUPLA_IO_EXPANDER)
    return count + Supla::IoExpander::hvacCount() < MAX_HVAC_CHANNELS;
#else
    return count < MAX_HVAC_CHANNELS;
#endif
  return true;
}

DeviceParameter::DeviceParameter() : Supla::HtmlElement(HTML_SECTION_PROTOCOL) {
}

DeviceNameParameter::DeviceNameParameter() : Supla::HtmlElement(HTML_SECTION_NETWORK) {
}

void DeviceNameParameter::send(Supla::WebSender *sender) {
  char deviceName[SUPLA_DEVICE_NAME_MAXSIZE] = {};
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !cfg->getDeviceName(deviceName))
    strlcpy(deviceName, Supla::RegisterDevice::getName(), sizeof(deviceName));
  labeledFieldP(sender, "device_name", PSTR(S_DEVICE_NAME), [&]() {
    sender->textInput("device_name", "device_name", deviceName, SUPLA_DEVICE_NAME_MAXSIZE - 1);
  });
}

bool DeviceNameParameter::handleResponse(const char *key, const char *value) {
  if (strcmp(key, "device_name") != 0)
    return false;

  if (!value || strnlen(value, SUPLA_DEVICE_NAME_MAXSIZE) >= SUPLA_DEVICE_NAME_MAXSIZE)
    return true;
  char deviceName[SUPLA_DEVICE_NAME_MAXSIZE] = {};
  strlcpy(deviceName, value, sizeof(deviceName));
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg && cfg->setDeviceName(deviceName)) {
    SuplaDevice.setName(deviceName);
    cfg->saveWithDelay(1000);
  }
  return true;
}

void DeviceParameter::send(Supla::WebSender* sender) {
  Supla::sendFlash(sender, PSTR("<style>.box .form-field:first-of-type { border-top: 0; }"
      "@media(max-width:600px){"
      "#gpio-list>.form-field{flex-direction:row!important;flex-wrap:wrap;gap:8px;padding:10px!important;min-height:0!important}"
      "#gpio-list>.form-field>label{display:flex!important;flex:0 0 100%;width:auto!important;"
      "align-items:center;justify-content:space-between;text-align:left;margin:0;padding:0}"
      "#gpio-list>.form-field>label>a{display:inline-flex!important;align-items:center;padding:4px 0;font-size:inherit}"
      "#gpio-list>.form-field>select{flex:1;min-width:0;width:0!important;max-width:100%;"
      "min-height:40px;margin:0;box-sizing:border-box}"
      "#gpio-list>.form-field>input[type=number]{flex:0 0 64px;width:64px!important;"
      "min-height:40px;margin:0!important;box-sizing:border-box}"
      "}</style>"));
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<script>"
      "function updateUI(){"
      "document.querySelectorAll('select[id^=\"func\"]').forEach(function(s){"
      "var id=s.id.replace('func','');"
      "var n=document.getElementById('num'+id);"
      "if(n){n.style.display=s.options[s.selectedIndex].dataset.hasnum==='1'?'inline-block':'none';}"
      "});"
      "}"
      "function suggestGroup(s){"
#ifdef SUPLA_ROLLER_BUTTON_GPIO
      "if(s.value==='roller-up'||s.value==='roller-down')return;"
#endif
      "if(s.options[s.selectedIndex].dataset.hasnum!=='1')return;"
      "var n=document.getElementById('num'+s.id.replace('func',''));"
      "if(!n)return;"
      "var used={};"
      "document.querySelectorAll('select[id^=\"func\"]').forEach(function(other){"
      "if(other===s||other.value!==s.value)return;"
      "var field=document.getElementById('num'+other.id.replace('func',''));"
      "if(field)used[Number(field.value)]=true;"
      "});"
      "for(var group=1;group<=Number(n.max);group++){"
      "if(!used[group]){n.value=group;break;}"
      "}"
      "}"
      "function initUI(){"
      "updateUI();"
      "var list=document.getElementById('gpio-list');"
      "var rows=Array.from(list.children);"
      "var sort=document.getElementById('gpio-group-sort');"
      "function groupRows(){"
      "function group(row){"
      "var s=row.querySelector('select[id^=\"func\"]');"
      "var n=row.querySelector('input[type=number]');"
      "return s&&n&&s.options[s.selectedIndex].dataset.hasnum==='1'?Number(n.value):Infinity;"
      "}"
      "rows.slice().sort(function(a,b){"
      "return (sort.checked?(group(a)-group(b)):0)||rows.indexOf(a)-rows.indexOf(b);"
      "}).forEach(function(row){list.appendChild(row);});"
      "}"
      "sort.addEventListener('change',groupRows);"
      "list.addEventListener('change',function(e){if(e.target.type==='number')groupRows();});"
      "document.querySelectorAll('select[id^=\"func\"]').forEach(function(s){"
      "s.addEventListener('change',function(){suggestGroup(s);updateUI();groupRows();});"
      "});"
      "}"
      "if(document.readyState==='loading'){document.addEventListener('DOMContentLoaded',initUI);}else{initUI();}"
      "</script>"));
  Supla::sendFlash(sender, PSTR("<h3>" S_GPIO_FUNCTIONS "</h3>"));
#ifdef SUPLA_PZEM
  Supla::sendFlash(sender, PSTR("<p>" S_PZEM_3F_HINT "</p>"));
#endif

  Supla::sendFlash(sender, PSTR("<label><input type=\"checkbox\" id=\"gpio-group-sort\"> " S_SORT_BY_DEVICE_GROUP "</label><div id=\"gpio-list\">"));
  for (size_t i = 0; i < gpioListSize; i++) {
    const auto g = getGpioInfo(i);

    const char* lanFunction = lanPinFunction(g.gpio);
    if (lanFunction) {
      Supla::sendFlash(sender, PSTR("<div class=\"form-field\"><label>"));
      Supla::sendFlash(sender, g.label);
      Supla::sendFlash(sender, PSTR("</label><select disabled aria-label=\"" S_LAN_PIN "\"><option selected>"));
      sender->send(lanFunction);
      Supla::sendFlash(sender, PSTR("</option></select>"));
      for (uint8_t j = 0; j < config.channelCount; j++) {
        if (config.channels[j].gpio == g.gpio && config.channels[j].type != CHANNEL_NONE) {
          Supla::sendFlash(sender, PSTR("<span>" S_LAN_PIN_CONFLICT "</span>"));
          break;
        }
      }
      Supla::sendFlash(sender, PSTR("</div>"));
      continue;
    }

    ::ChannelType selectedType = CHANNEL_NONE;
    uint8_t selectedNumber = 1;
    int16_t suplaCh = -1;

    // szukanie aktualnej konfiguracji
    for (uint8_t j = 0; j < config.channelCount; j++) {
      auto& ch = config.channels[j];
      if (ch.gpio == g.gpio) {
        selectedType = ch.type;
        selectedNumber = ch.group;
        suplaCh = ch.suplaChannelNumber;
        break;
      }
    }

#ifdef SUPLA_ROLLERSHUTTER
    const auto selectedButtonFunction = getButtonFunction(g.gpio);
#endif
    Supla::sendFlash(sender, PSTR("<div class=\"form-field\" style=\"display:flex;align-items:center;padding:4px 0 4px 10px;min-height:50px;\">"));
    Supla::sendFlash(sender, PSTR("<label for=\""));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" style=\"width:160px;display:inline-block;\">"));
#ifdef SUPLA_GPIO_CONFIG_LINKS
    char parameterHref[48] = {};
    const char *parameterPath = gpioParameterPath(selectedType);
    if (parameterPath) {
      if (strcmp(parameterPath, "/io-parameters") == 0) {
        const auto type = selectedType;
        if ((type >= CHANNEL_RGB_R && type <= CHANNEL_RGB_B) || type == CHANNEL_CCT_WARM || type == CHANNEL_CCT_COLD) {
          snprintf(parameterHref, sizeof(parameterHref), "%s?channel=%d", parameterPath, suplaCh);
        } else {
          snprintf(parameterHref, sizeof(parameterHref), "%s?gpio=%d", parameterPath, g.gpio);
#ifdef SUPLA_ROLLERSHUTTER
          int rollerChannel = -1;
          if (type == CHANNEL_ROLLER_SHUTTER_MOTOR_UP || type == CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN)
            rollerChannel = suplaCh;
          else if (type == CHANNEL_BUTTON &&
                   (selectedButtonFunction == BUTTON_FUNCTION_ROLLER_UP || selectedButtonFunction == BUTTON_FUNCTION_ROLLER_DOWN)) {
            for (uint8_t j = 0; j < config.channelCount; ++j) {
              const auto &motor = config.channels[j];
              const auto motorType = motor.type;
              if (motor.group == selectedNumber &&
                  (motorType == CHANNEL_ROLLER_SHUTTER_MOTOR_UP || motorType == CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN))
                rollerChannel = motor.suplaChannelNumber;
            }
          }
          if (rollerChannel >= 0 && rollerChannel != 0xFF) {
            const size_t length = strlen(parameterHref);
            snprintf(parameterHref + length, sizeof(parameterHref) - length, "&channel=%d", rollerChannel);
          }
#endif
        }
      }
#ifdef SUPLA_ADC
      else if (selectedType == CHANNEL_ADC) {
        snprintf(parameterHref, sizeof(parameterHref), "%s#gpio-%d", parameterPath, g.gpio);
      }
#endif
      else if (selectedType == CHANNEL_HVAC) {
        if (suplaCh >= 0 && suplaCh != 0xFF)
          snprintf(parameterHref, sizeof(parameterHref), "%s?channel=%d", parameterPath, suplaCh);
      } else
        snprintf(parameterHref, sizeof(parameterHref), "%s", parameterPath);
    }
    if (parameterHref[0]) {
      Supla::sendFlash(sender, PSTR("<a href=\""));
      sender->send(parameterHref);
      Supla::sendFlash(sender, PSTR("\">"));
    }
#endif
    Supla::sendFlash(sender, g.label);
    if (suplaCh >= 0 && suplaCh != 0xFF) {
      Supla::sendFlash(sender, PSTR(" ["));
      sender->send(suplaCh);
      Supla::sendFlash(sender, PSTR("]"));
    }
#ifdef SUPLA_GPIO_CONFIG_LINKS
    if (parameterHref[0]) Supla::sendFlash(sender, PSTR("</a>"));
#endif
    Supla::sendFlash(sender, PSTR("</label>"));

#ifdef SUPLA_ROLLER_BUTTON_GPIO
    const bool selectedRollerButton = selectedType == CHANNEL_BUTTON &&
        (selectedButtonFunction == BUTTON_FUNCTION_ROLLER_UP || selectedButtonFunction == BUTTON_FUNCTION_ROLLER_DOWN);
#endif
    bool selectedHasNumber = false;
    Supla::sendFlash(sender, PSTR("<select style=\"width:225px;\" name=\""));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" id=\"func"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" onchange=\"toggleGPIO('"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("')\">"));
    for (uint8_t k = 0; k < gpioFunctionsCount; k++) {
      const auto f = getGpioFunction(k);
#ifdef SUPLA_SDM
      if (f.type != selectedType && !Sdm::validAssignment(f.type, g.gpio)) continue;
#endif
#ifdef SUPLA_RF433
      if (!Rf433::validGpio(f.type, g.gpio)) continue;
#endif
#ifdef SUPLA_TM1621
      if (!Tm1621::validAssignment(f.type, g.gpio)) continue;
#endif
#ifdef SUPLA_WTS01
      if (!Supla::Sensor::Wts01::validAssignment(f.type, g.gpio)) continue;
#endif
#ifdef SUPLA_THERMOCOUPLE
      if (!Supla::Sensor::Thermocouple::validGpio(f.type, g.gpio)) continue;
#endif
#ifdef SUPLA_ADC_INPUT
      if (!Adc::validAssignment(f.type, g.gpio)) continue;
#endif
#ifdef SUPLA_TFT_ILI9341
      if (!TftIli9341::validGpio(f.type, g.gpio))
        continue;
#endif
#ifdef SUPLA_ACS758
      if ((f.type == CHANNEL_ACS758_DC || f.type == CHANNEL_ACS758_AC) &&
          !Supla::Sensor::ACS758::isAdcPin(g.gpio))
        continue;
#endif
#ifdef SUPLA_ULTRASONIC
      if ((f.type == CHANNEL_ULTRASONIC_TRIG && !Ultrasonic::validPin(g.gpio, true)) ||
          (f.type == CHANNEL_ULTRASONIC_ECHO && !Ultrasonic::validPin(g.gpio, false)))
        continue;
#endif
#ifdef SUPLA_IMPULSE_COUNTER
      if (f.type == CHANNEL_IMPULSE_COUNTER && !isImpulseCounterGpio(g.gpio))
        continue;
#endif
      if (f.type == selectedType)
        selectedHasNumber = f.hasNumber;

      char buf[4];
      snprintf(buf, sizeof(buf), "%u", f.type);  // używamy ChannelType jako value

      Supla::sendFlash(sender, PSTR("<option value=\""));
      sender->send(buf);
      Supla::sendFlash(sender, PSTR("\""));
      if (f.type == selectedType
#ifdef SUPLA_ROLLER_BUTTON_GPIO
          && !selectedRollerButton
#endif
      )
        Supla::sendFlash(sender, PSTR(" selected"));
      Supla::sendFlash(sender, PSTR(" data-hasnum=\""));
      sender->send(f.hasNumber ? "1" : "0");
      Supla::sendFlash(sender, PSTR("\">"));
      Supla::sendFlash(sender, f.name);
      Supla::sendFlash(sender, PSTR("</option>"));
#ifdef SUPLA_ROLLER_BUTTON_GPIO
      if (f.type == CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN) {
        sender->tag("option").attr("value", "roller-up").attr("data-hasnum", "1")
            .attrIf("selected", selectedRollerButton && selectedButtonFunction == BUTTON_FUNCTION_ROLLER_UP)
            .body(flashText(sender, PSTR(S_FN_ROLLER_BUTTON_UP)));
        sender->tag("option").attr("value", "roller-down").attr("data-hasnum", "1")
            .attrIf("selected", selectedRollerButton && selectedButtonFunction == BUTTON_FUNCTION_ROLLER_DOWN)
            .body(flashText(sender, PSTR(S_FN_ROLLER_BUTTON_DOWN)));
      }
#endif
    }

    Supla::sendFlash(sender, PSTR("</select>"));
    Supla::sendFlash(sender, PSTR("<input type=\"number\" min=\"1\" max=\""));
    sender->send(MAX_CONTROL_GROUPS);
    Supla::sendFlash(sender, PSTR("\" step=\"1\" name=\"num"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" id=\"num"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" style=\"width:60px;margin-left:10px;"));
    if (!selectedHasNumber)
      Supla::sendFlash(sender, PSTR("display:none;"));
    Supla::sendFlash(sender, PSTR("\" value=\""));
    sender->send(selectedNumber);
    Supla::sendFlash(sender, PSTR("\">"));
    Supla::sendFlash(sender, PSTR("</div>"));
  }

  Supla::sendFlash(sender, PSTR("</div></div>"));
  WebMessage::send(sender);
}

bool DeviceParameter::handleResponse(const char* key, const char* value) {
  // ==========================================================
  // GRUPY (key zaczyna się od "num")
  // ==========================================================
  if (strncmp(key, "num", 3) == 0) {
    int16_t gpio = strcmp(key + 3, "A0") == 0 ? 17 : atoi(key + 3);
    if (lanPinFunction(gpio)) {
      WebMessage::error(PSTR(S_ERR_GPIO_RESERVED_LAN));
      return true;
    }
    int16_t number = atoi(value);
    if (number < 1)
      number = 1;
    if (number > MAX_CONTROL_GROUPS)
      number = MAX_CONTROL_GROUPS;

    for (uint8_t i = 0; i < config.channelCount; i++) {
      auto& ch = config.channels[i];
      if (ch.gpio == gpio) {
        if ((ch.type == CHANNEL_I2C_SDA || ch.type == CHANNEL_I2C_SCL) && number > 2) {
          WebMessage::error(PSTR(S_ERR_I2C_GROUP));
          return true;
        }
        const uint8_t oldGroup = ch.group;
#ifdef SUPLA_NTC10K
        if (ch.type == CHANNEL_NTC10K && number > Adc::ntcGroups) {
          WebMessage::error(PSTR("NTC 10K: 1-8"));
          return true;
        }
#endif
#ifdef SUPLA_ADC
        if (ch.type == CHANNEL_ADC) return true;
#endif
#ifdef SUPLA_IMPULSE_COUNTER
        if (ch.type == CHANNEL_IMPULSE_COUNTER) return true;
#endif
        const uint8_t oldChannel = ch.suplaChannelNumber;
        ch.group = number;

        auto f = getFunctionByType(ch.type);
        if (f.name && f.grouped && f.sharedChannel == CHANNEL_NONE) {
          if (f.base == BASE_ROLLER_SHUTTER && oldGroup != number)
            ch.suplaChannelNumber = 0xFF;
          ch.suplaChannelNumber = assignGroupedSuplaChannel(number, f.base, CHANNEL_NONE, nullptr, nullptr, &ch);
          if (ch.suplaChannelNumber == 0xFF) {
            ch.group = oldGroup;
            ch.suplaChannelNumber = oldChannel;
            WebMessage::error(PSTR(S_ERR_NO_FREE_CHANNEL));
            return true;
          }
        }

        saveGpioConfiguration(oldGroup != ch.group || oldChannel != ch.suplaChannelNumber);
        SUPLA_LOG_DEBUG("[GROUP] GPIO=%d group=%d supla=%d", gpio, number, ch.suplaChannelNumber);
        return true;
      }
    }
    return true;
  }

  // ==========================================================
  // WALIDACJA GPIO (musi zaczynać się od cyfry)
  // ==========================================================
  if (!isdigit(key[0]) && strcmp(key, "A0") != 0) {
    return false;
  }

  int16_t gpio = strcmp(key, "A0") == 0 ? 17 : atoi(key);
  ::ChannelType funcType = static_cast<::ChannelType>(atoi(value));
#ifdef SUPLA_SDM
  if (!Sdm::validAssignment(funcType, gpio)) {
    WebMessage::error(PSTR(S_SDM_PORT));
    return true;
  }
#endif
#ifdef SUPLA_IMPULSE_COUNTER
  if (funcType == CHANNEL_IMPULSE_COUNTER && !isImpulseCounterGpio(gpio)) {
    WebMessage::error(PSTR("Invalid impulse counter GPIO"));
    return true;
  }
#endif
#ifdef SUPLA_RF433
  if (!Rf433::validGpio(funcType, gpio)) {
    WebMessage::error(PSTR(S_RF_GPIO_CONFIG));
    return true;
  }
#endif
#ifdef SUPLA_TM1621
  if (!Tm1621::validAssignment(funcType, gpio)) {
    WebMessage::error(PSTR("Invalid TM1621 GPIO"));
    return true;
  }
#endif
#ifdef SUPLA_WTS01
  if (!Supla::Sensor::Wts01::validAssignment(funcType, gpio)) {
    WebMessage::error(PSTR("Invalid WTS01 GPIO"));
    return true;
  }
#endif
#ifdef SUPLA_ROLLER_BUTTON_GPIO
  int buttonFunction = -1;
  const auto oldButtonFunction = getButtonFunction(gpio);
  if (strcmp(value, "roller-up") == 0 || strcmp(value, "roller-down") == 0) {
    funcType = CHANNEL_BUTTON;
    buttonFunction = strcmp(value, "roller-up") == 0 ? BUTTON_FUNCTION_ROLLER_UP : BUTTON_FUNCTION_ROLLER_DOWN;
  } else if (funcType == CHANNEL_BUTTON &&
             (oldButtonFunction == BUTTON_FUNCTION_ROLLER_UP || oldButtonFunction == BUTTON_FUNCTION_ROLLER_DOWN)) {
    buttonFunction = BUTTON_FUNCTION_LEGACY;
  }
  const bool buttonFunctionChanged = buttonFunction >= 0 && oldButtonFunction != buttonFunction;
#endif
#ifdef SUPLA_THERMOCOUPLE
  if (!Supla::Sensor::Thermocouple::validGpio(funcType, gpio)) {
    WebMessage::error(PSTR("Invalid thermocouple/SPI GPIO"));
    return true;
  }
#endif
#ifdef SUPLA_TFT_ILI9341
  if (!TftIli9341::validGpio(funcType, gpio)) {
    WebMessage::error(PSTR(S_ERR_INVALID_TFT_GPIO));
    return true;
  }
  if (!TftIli9341::gpioRoleAvailable(funcType, gpio)) {
    WebMessage::error(PSTR(S_ERR_TFT_ASSIGNED));
    return true;
  }
#endif
#ifdef SUPLA_ADC_INPUT
  if (!Adc::validAssignment(funcType, gpio)) {
    WebMessage::error(PSTR(S_ERR_ADC_PIN));
    return true;
  }
#endif
#ifdef SUPLA_ULTRASONIC
  if ((funcType == CHANNEL_ULTRASONIC_TRIG && !Ultrasonic::validPin(gpio, true)) ||
      (funcType == CHANNEL_ULTRASONIC_ECHO && !Ultrasonic::validPin(gpio, false))) {
    WebMessage::error(PSTR(S_ERR_INVALID_ULTRASONIC_GPIO));
    return true;
  }
#endif
#ifdef SUPLA_ACS758
  if ((funcType == CHANNEL_ACS758_DC || funcType == CHANNEL_ACS758_AC) &&
      !Supla::Sensor::ACS758::isAdcPin(gpio)) {
    WebMessage::error(PSTR(S_ERR_ACS758_ADC));
    return true;
  }
#endif
  if (lanPinFunction(gpio) && funcType != CHANNEL_NONE) {
    WebMessage::error(PSTR(S_ERR_GPIO_RESERVED_LAN));
    return true;
  }

  // ==========================================================
  // USUWANIE KANAŁU (CHANNEL_NONE)
  // ==========================================================
  if (funcType == CHANNEL_NONE) {
    for (uint8_t i = 0; i < config.channelCount; i++) {
      auto& ch = config.channels[i];
      if (ch.gpio == gpio) {
        for (uint8_t j = i; j < config.channelCount - 1; j++) {
          config.channels[j] = config.channels[j + 1];
        }

        auto& last = config.channels[config.channelCount - 1];
        last.gpio = -1;
        last.suplaChannelNumber = 0xFF;

        config.channelCount--;
        saveGpioConfiguration(true);
        SUPLA_LOG_DEBUG("[REMOVE] GPIO=%d removed", gpio);
        return true;
      }
    }
    return true;
  }

  // ==========================================================
  // ZNAJDŹ FUNKCJĘ
  // ==========================================================
  GpioFunction newFunc = getFunctionByType(funcType);
  if (!newFunc.name) {
    SUPLA_LOG_ERROR("Function %d not found", funcType);
    return false;
  }

  // ==========================================================
  // AKTUALIZACJA ISTNIEJĄCEGO GPIO
  // ==========================================================
  for (uint8_t i = 0; i < config.channelCount; i++) {
    auto& ch = config.channels[i];
    if (ch.gpio == gpio) {
      const ::ChannelType oldType = ch.type;
      const uint8_t oldChannel = ch.suplaChannelNumber;
      auto oldFunc = getFunctionByType(ch.type);

      if (!sameChannelFamily(ch.type, newFunc.type) &&
          !hasChannelCapacity(newFunc.type)) {
        return false;
      }

      ch.type = newFunc.type;
      bool sharedChannelChanged = false;

      if (newFunc.grouped) {
#ifdef SUPLA_RGBW
        if (newFunc.base == BASE_RGBW && oldFunc.base != BASE_RGBW)
          ch.suplaChannelNumber = 0xFF;
#endif
        if (newFunc.sharedChannel != oldFunc.sharedChannel)
          ch.suplaChannelNumber = 0xFF;
        if (newFunc.base == BASE_ROLLER_SHUTTER &&
            oldType != CHANNEL_ROLLER_SHUTTER_MOTOR_UP && oldType != CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN)
          ch.suplaChannelNumber = 0xFF;
        ch.suplaChannelNumber =
            assignGroupedSuplaChannel(ch.group, newFunc.base, newFunc.sharedChannel,
                                      nullptr, &sharedChannelChanged, &ch);
      }
      else {
        if (!oldFunc.name || oldFunc.base != newFunc.base || ch.suplaChannelNumber == 0xFF ||
            oldFunc.sharedChannel != CHANNEL_NONE
#ifdef SUPLA_SDM
            || ((oldType == CHANNEL_SDM_RX || newFunc.type == CHANNEL_SDM_RX) &&
                getReservedChannelSpan(oldType) != getReservedChannelSpan(newFunc.type))
#endif
#ifdef SUPLA_CSE7761
            || ((oldType == CHANNEL_CSE7761_RX ||
                 oldType == CHANNEL_CSE7761_RX_DUAL_R3 ||
                 newFunc.type == CHANNEL_CSE7761_RX ||
                 newFunc.type == CHANNEL_CSE7761_RX_DUAL_R3) &&
                newFunc.type != CHANNEL_CSE7761_RX_POWCT &&
                getReservedChannelSpan(oldType) != getReservedChannelSpan(newFunc.type))
#endif
#ifdef SUPLA_ADE7953
            || ((oldType == CHANNEL_ADE7953_IRQ ||
                 newFunc.type == CHANNEL_ADE7953_IRQ) &&
                getReservedChannelSpan(oldType) != getReservedChannelSpan(newFunc.type))
#endif
        ) {
          ch.suplaChannelNumber = getReservedChannelSpan(newFunc.type) > 1 ?
              findFreeSensorChannel(newFunc.base, getReservedChannelSpan(newFunc.type)) :
              findLowestFreeSuplaChannel(newFunc.base);
        }
      }

      if (newFunc.base != BASE_NONE && ch.suplaChannelNumber == 0xFF) {
        ch.type = oldType;
        ch.suplaChannelNumber = oldChannel;
        WebMessage::error(PSTR(S_ERR_NO_FREE_CHANNEL));
        return true;
      }

      if (oldType != newFunc.type) {
        ch.flags = 0;
        ch.buttonType &= ~CHANNEL_STARTUP_MASK;
      }
#ifdef SUPLA_ADC
      if (newFunc.type == CHANNEL_ADC && oldType != CHANNEL_ADC) ch.group = 0;
#endif
#ifdef SUPLA_NTC10K
      if (newFunc.type == CHANNEL_NTC10K && oldType != CHANNEL_NTC10K) ch.group = 1;
#endif
      const bool changed = oldType != ch.type || oldChannel != ch.suplaChannelNumber ||
                           sharedChannelChanged;
#ifdef SUPLA_ROLLER_BUTTON_GPIO
      if (buttonFunction >= 0) setButtonFunction(gpio, buttonFunction);
      saveGpioConfiguration(changed || buttonFunctionChanged);
#else
      saveGpioConfiguration(changed);
#endif
      SUPLA_LOG_DEBUG("[UPDATE] GPIO=%d type=%d group=%d supla=%d", gpio, ch.type, ch.group, ch.suplaChannelNumber);
      return true;
    }
  }

  // ==========================================================
  // DODANIE NOWEGO GPIO
  // ==========================================================
  if (config.channelCount >= MAX_CHANNELS) {
    return false;
  }

  if (!hasChannelCapacity(newFunc.type)) {
    return false;
  }

  auto& newCh = config.channels[config.channelCount];
  newCh.gpio = gpio;
  newCh.type = newFunc.type;
  newCh.group = 1;
#ifdef SUPLA_ADC
  if (newFunc.type == CHANNEL_ADC) newCh.group = 0;
#endif
  newCh.buttonType = 0;
  newCh.flags = 0;

  if (newFunc.grouped) {
    newCh.suplaChannelNumber = 0xFF;
    newCh.suplaChannelNumber = assignGroupedSuplaChannel(1, newFunc.base, newFunc.sharedChannel,
                                                        nullptr, nullptr, &newCh);
  }
  else {
    newCh.suplaChannelNumber = getReservedChannelSpan(newFunc.type) > 1 ?
        findFreeSensorChannel(newFunc.base, getReservedChannelSpan(newFunc.type)) :
        findLowestFreeSuplaChannel(newFunc.base);
  }

  if (newFunc.base != BASE_NONE && newCh.suplaChannelNumber == 0xFF) {
    WebMessage::error(PSTR(S_ERR_NO_FREE_CHANNEL));
    return true;
  }

  config.channelCount++;
#ifdef SUPLA_ROLLER_BUTTON_GPIO
  if (buttonFunction >= 0) setButtonFunction(gpio, buttonFunction);
#endif
  saveGpioConfiguration(true);
  SUPLA_LOG_DEBUG("[NEW] GPIO=%d type=%d group=%d supla=%d", gpio, newCh.type, newCh.group, newCh.suplaChannelNumber);

  return true;
}

#ifdef SUPLA_TFT_ILI9341
bool DeviceParameter::setPinRole(::ChannelType type, int pin) {
  if (type != CHANNEL_SPI_MISO && type != CHANNEL_TOUCH_CS && type != CHANNEL_TOUCH_IRQ)
    return false;
  if (pin < -1 || (pin >= 0 && !TftIli9341::validGpio(type, pin))) {
    WebMessage::error(PSTR(S_ERR_INVALID_TFT_GPIO));
    return false;
  }
  int existing = -1;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channel.type == type) {
      if (existing >= 0) {
        WebMessage::error(PSTR(S_ERR_TFT_ASSIGNED));
        return false;
      }
      existing = i;
    } else if (pin >= 0 && channel.gpio == pin && channel.type != CHANNEL_NONE) {
      WebMessage::error(PSTR(S_ERR_GPIO_IN_USE));
      return false;
    }
  }
  if (pin >= 0 && !TftIli9341::gpioRoleAvailable(type,
      existing >= 0 ? config.channels[existing].gpio : pin)) {
    WebMessage::error(PSTR(S_ERR_TFT_ASSIGNED));
    return false;
  }
  if (existing >= 0) {
    if (config.channels[existing].gpio == pin) return true;
    if (pin >= 0) {
      config.channels[existing].gpio = pin;
    } else {
      for (uint8_t i = existing; i + 1 < config.channelCount; ++i)
        config.channels[i] = config.channels[i + 1];
      config.channels[--config.channelCount] = {-1, CHANNEL_NONE, 0, 0, 0xFF, 0};
    }
  } else {
    if (pin < 0) return true;
    if (config.channelCount >= MAX_CHANNELS) return false;
    config.channels[config.channelCount++] = {static_cast<int8_t>(pin), type, 1, 0, 0xFF, 0};
  }
  saveGpioConfiguration(true);
  return true;
}
#endif

void DeviceParameter::onProcessingEnd() {
}

}  // namespace Html
}  // namespace Supla
