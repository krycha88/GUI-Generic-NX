// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#if defined(SUPLA_HVAC)
#include "settings_fields.h"
#include "gpio_parameter.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "../network/flash_web.h"
#include <supla/channels/channel.h>
#include <supla/storage/storage.h>
#include <supla/storage/config.h>
#include <supla/storage/config_tags.h>
#include <supla/tools.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

bool applyTemperatureLimits(Supla::Control::HvacBase* hvac, const THVACTemperatureCfg* temperatures) {
  const int16_t roomMin = hvac->getTemperatureRoomMin(temperatures);
  const int16_t roomMax = hvac->getTemperatureRoomMax(temperatures);
  const int16_t auxMin = hvac->getTemperatureAuxMin(temperatures);
  const int16_t auxMax = hvac->getTemperatureAuxMax(temperatures);
  if (roomMin == INT16_MIN || roomMax == INT16_MIN ||
      auxMin == INT16_MIN || auxMax == INT16_MIN ||
      roomMin >= roomMax || auxMin >= auxMax) return false;
  hvac->setTemperatureRoomMin(roomMin);
  hvac->setTemperatureRoomMax(roomMax);
  hvac->setTemperatureAuxMin(auxMin);
  hvac->setTemperatureAuxMax(auxMax);
  return true;
}

template <typename Fn>
void emitSelectField(Supla::WebSender* sender,
                     const char* key,
                     const char* label,
                     Fn&& fill,
                     bool disabled = false,
                     bool hidden = false) {
  sender->labeledField(key, label, [&]() {
    auto select = sender->selectTag(key, key);
    select.attrIf("disabled", disabled);
    select.attrIf("hidden", hidden);
    select.body(fill);
  });
}

void emitSwitchField(Supla::WebSender* sender,
                     const char* key,
                     const char* label,
                     bool checked,
                     bool readonly,
                     const char* onchange) {
  sender->formField(
      [&]() {
        sender->labelFor(key, label);
        auto wrapper = sender->tag("label");
        wrapper.body([&]() {
          auto switchTag = sender->tag("span");
          switchTag.attr("class", "switch");
          switchTag.body([&]() {
            auto input = sender->voidTag("input");
            input.attr("type", "checkbox");
            input.attr("value", "on");
            input.attrIf("checked", checked);
            input.attrIf("readonly", readonly);
            input.attr("name", key);
            input.attr("id", key);
            if (onchange != nullptr) {
              input.attr("onchange", onchange);
            }
            input.finish();
            sender->tag("span").attr("class", "slider").body("");
          });
        });
      },
      "form-field right-checkbox");
}

template <typename ValueGetter>
void emitNumberField(Supla::WebSender* sender,
                     const char* key,
                     const char* label,
                     ValueGetter&& valueGetter,
                     bool readonly = false) {
  sender->labeledField(key, label, [&]() {
    auto input = sender->voidTag("input");
    input.attr("type", "number");
    input.attr("step", "0.1");
    input.attrIf("readonly", readonly);
    input.attr("name", key);
    input.attr("id", key);
    auto value = valueGetter();
    if (value != INT16_MIN) {
      char buf[32] = {};
      snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(value) / 100.0);
      input.attr("value", buf);
    }
    input.finish();
  });
}

template <typename ValueGetter>
void emitIntField(Supla::WebSender* sender,
                  const char* key,
                  const char* label,
                  ValueGetter&& valueGetter,
                  bool readonly = false) {
  sender->labeledField(key, label, [&]() {
    auto input = sender->voidTag("input");
    input.attr("type", "number");
    input.attrIf("readonly", readonly);
    input.attr("name", key);
    input.attr("id", key);
    input.attr("value", valueGetter());
    input.finish();
  });
}

}  // namespace

namespace Supla {
namespace Html {
SettingsHvacParameters* SettingsHvacParameters::first = nullptr;

SettingsHvacParameters::SettingsHvacParameters(Supla::Control::HvacBase* hvac)
    : HvacParameters(hvac), nextSettings(first) {
  first = this;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!hvac || !cfg) return;
  char key[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
  hvac->generateKey(key, Supla::ConfigTag::HvacCfgTag);
  TChannelConfig_HVAC stored = {};
  const int32_t function = cfg->getChannelFunction(hvac->getChannelNumber());
  if (hvac->isFunctionSupported(function) &&
      cfg->getBlob(key, reinterpret_cast<char*>(&stored), sizeof(stored)) &&
      applyTemperatureLimits(hvac, &stored.Temperatures)) {
    hvac->setDefaultTemperatureRoomMin(function, hvac->getTemperatureRoomMin());
    hvac->setDefaultTemperatureRoomMax(function, hvac->getTemperatureRoomMax());
  }
}

bool SettingsHvacParameters::handleResponse(const char* key, const char* value) {
#ifdef SUPLA_GPIO_PARAMETERS
  for (uint8_t i = 0; i < ::config.channelCount; ++i) {
    auto &channel = ::config.channels[i];
    if (channel.gpio < 0 || channelBase(channel.type) != CHANNEL_HVAC ||
        channel.suplaChannelNumber != hvac->getChannelNumber()) continue;
    char name[20];
    snprintf(name, sizeof(name), "gpioLevel%d", channel.gpio);
    if (strcmp(key, name) != 0) continue;
    uint8_t flags = static_cast<uint8_t>(channel.type) & ~CHANNEL_TYPE_MASK;
    if (atoi(value) != 0) flags |= CHANNEL_FLAG_INVERTED;
    else flags &= ~CHANNEL_FLAG_INVERTED;
    channel.type = makeChannelType(CHANNEL_HVAC, flags);
    saveChannels();
    return true;
  }
#endif
  if (HvacParameters::handleResponse(key, value)) return true;
  if (!hvacConfig) return false;
  const char* names[] = {"r_lo", "r_hi", "a_lo", "a_hi"};
  const int32_t indices[] = {TEMPERATURE_ROOM_MIN, TEMPERATURE_ROOM_MAX,
                            TEMPERATURE_AUX_MIN, TEMPERATURE_AUX_MAX};
  for (int i = 0; i < 4; ++i) {
    char match[16] = {};
    hvac->generateKey(match, names[i]);
    if (strcmp(key, match) != 0) continue;
    char* end = nullptr;
    const double temperature = strtod(value, &end);
    if (end == value || *end || !(temperature > -327.68 && temperature <= 327.67)) {
      Supla::Control::HvacBase::setTemperatureInStruct(&hvacConfig->Temperatures, indices[i], INT16_MIN);
      return true;
    }
    const int32_t scaled = static_cast<int32_t>(temperature * 100.0 + (temperature < 0 ? -0.5 : 0.5));
    if (scaled == INT16_MIN) {
      Supla::Control::HvacBase::setTemperatureInStruct(&hvacConfig->Temperatures, indices[i], INT16_MIN);
      return true;
    }
    Supla::Control::HvacBase::setTemperatureInStruct(&hvacConfig->Temperatures, indices[i], scaled);
    return true;
  }
  return false;
}

void SettingsHvacParameters::onProcessingEnd() {
  save();
}

bool SettingsHvacParameters::save() {
  bool saveValid = true;
  if (hvacConfig) {
    char antiFreeze[16] = {};
    char auxiliary[16] = {};
    char manual[16] = {};
    hvac->generateKey(antiFreeze, "anti_freeze");
    hvac->generateKey(auxiliary, "aux_ctrl");
    hvac->generateKey(manual, "t_chng_keeps");
    const char* names[] = {antiFreeze, auxiliary, manual};
    SettingsFields fields;
    fields.watch(names, 3);
    send(&fields);
    if (!(fields.present & 1))
      hvacConfig->AntiFreezeAndOverheatProtectionEnabled = hvac->isAntiFreezeAndHeatProtectionEnabled();
    if (!(fields.present & 2))
      hvacConfig->AuxMinMaxSetpointEnabled = hvac->isAuxMinMaxSetpointEnabled();
    if (!(fields.present & 4))
      hvacConfig->TemperatureSetpointChangeSwitchesToManualMode = hvac->isTemperatureSetpointChangeSwitchesToManualMode();
  }
  if (config) {
    const int16_t limits[] = {hvac->getTemperatureRoomMin(&hvacConfig->Temperatures),
                             hvac->getTemperatureRoomMax(&hvacConfig->Temperatures),
                             hvac->getTemperatureAuxMin(&hvacConfig->Temperatures),
                             hvac->getTemperatureAuxMax(&hvacConfig->Temperatures)};
    saveValid = limits[0] != INT16_MIN && limits[1] != INT16_MIN &&
                limits[2] != INT16_MIN && limits[3] != INT16_MIN &&
                limits[0] < limits[1] && limits[2] < limits[3];
    const int16_t previousLimits[] = {hvac->getTemperatureRoomMin(), hvac->getTemperatureRoomMax(),
                                     hvac->getTemperatureAuxMin(), hvac->getTemperatureAuxMax()};
    const bool sameFunction = static_cast<uint32_t>(config->Func) == hvac->getChannel()->getDefaultFunction();
    bool limitsApplied = false;
    bool limitsChanged = false;
    if (saveValid && sameFunction) {
      limitsApplied = applyTemperatureLimits(hvac, &hvacConfig->Temperatures);
      saveValid = limitsApplied && hvac->isConfigValid(hvacConfig);
      limitsChanged = hvac->getTemperatureRoomMin() != previousLimits[0] ||
                      hvac->getTemperatureRoomMax() != previousLimits[1] ||
                      hvac->getTemperatureAuxMin() != previousLimits[2] ||
                      hvac->getTemperatureAuxMax() != previousLimits[3];
      if (saveValid && limitsChanged) {
        auto cfg = Supla::Storage::ConfigInstance();
        const char* tags[] = {Supla::ConfigTag::HvacWeeklyCfgTag, Supla::ConfigTag::HvacAltWeeklyCfgTag};
        TChannelConfig_WeeklySchedule schedule = {};
        for (int i = 0; i < 2 && saveValid; ++i) {
          if (i == 1 && !hvac->isAltWeeklySchedulePossible()) continue;
          char key[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
          hvac->generateKey(key, tags[i]);
          if (cfg->getBlob(key, reinterpret_cast<char*>(&schedule), sizeof(schedule)))
            saveValid = hvac->isWeeklyScheduleValid(&schedule, i == 1);
        }
      }
    }
    if (saveValid) saveValid = hvac->handleChannelConfig(config, true) == SUPLA_CONFIG_RESULT_TRUE;
    if (!saveValid && limitsApplied) {
      hvac->setTemperatureRoomMin(previousLimits[0]);
      hvac->setTemperatureRoomMax(previousLimits[1]);
      hvac->setTemperatureAuxMin(previousLimits[2]);
      hvac->setTemperatureAuxMax(previousLimits[3]);
    }
    if (saveValid && limitsChanged) {
      hvac->setDefaultTemperatureRoomMin(config->Func, hvac->getTemperatureRoomMin());
      hvac->setDefaultTemperatureRoomMax(config->Func, hvac->getTemperatureRoomMax());
      config->ConfigSize = 0;
      hvac->handleChannelConfig(config, true);
      hvac->saveConfig();
    }
    delete config;
    config = nullptr;
    hvacConfig = nullptr;
  }
  if (!saveValid) {
    delete newValue;
    newValue = nullptr;
    hvacValue = nullptr;
  }
  HvacParameters::onProcessingEnd();
  return saveValid;
}

void SettingsHvacParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (hvac == nullptr || cfg == nullptr) {
    return;
  }

#ifdef SUPLA_GPIO_PARAMETERS
  for (uint8_t i = 0; i < ::config.channelCount; ++i) {
    const auto &channel = ::config.channels[i];
    if (channel.gpio < 0 || channelBase(channel.type) != CHANNEL_HVAC ||
        channel.suplaChannelNumber != hvac->getChannelNumber()) continue;
    auto box = sender->tag("div");
    box.attr("class", "box").close();
    sender->tag("h3").body("HVAC thermostat output Parameters");
    char name[20], title[40];
    snprintf(title, sizeof(title), "GPIO %d", channel.gpio);
    sender->tag("h4").body(title);
    snprintf(name, sizeof(name), "gpioLevel%d", channel.gpio);
    sender->labeledField(name, "Active state", [&]() {
      sender->selectInput(name, name, [&]() {
        sender->selectOption(0, "Active LOW", !channelIsInverted(channel.type));
        sender->selectOption(1, "Active HIGH", channelIsInverted(channel.type));
      });
    }, "form-field");
    box.end();
  }
#endif

  char key[16] = {};
  int32_t channelFunc = hvac->getChannel()->getDefaultFunction();

  char tmp[100] = {};
  snprintf(tmp, sizeof(tmp), "Thermostat #%d", hvac->getChannelNumber());
  char auxSettingsKey[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
  hvac->generateKey(auxSettingsKey, "aux_box");
  char antiFreezeSettingsKey[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
  hvac->generateKey(antiFreezeSettingsKey, "af_box");

  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  sender->tag("h3").body(tmp);

  hvac->generateKey(key, "fnc");
  emitSelectField(sender, key, "Channel function", [&]() {
    if (hvac->isFunctionSupported(SUPLA_CHANNELFNC_HVAC_THERMOSTAT)) {
      sender->selectOption(SUPLA_CHANNELFNC_HVAC_THERMOSTAT,
                           "Room thermostat",
                           channelFunc == SUPLA_CHANNELFNC_HVAC_THERMOSTAT);
    }
    if (hvac->isFunctionSupported(SUPLA_CHANNELFNC_HVAC_DOMESTIC_HOT_WATER)) {
      sender->selectOption(
          SUPLA_CHANNELFNC_HVAC_DOMESTIC_HOT_WATER,
          "Domestic hot water",
          channelFunc == SUPLA_CHANNELFNC_HVAC_DOMESTIC_HOT_WATER);
    }
    if (hvac->isFunctionSupported(SUPLA_CHANNELFNC_HVAC_THERMOSTAT_HEAT_COOL)) {
      sender->selectOption(
          SUPLA_CHANNELFNC_HVAC_THERMOSTAT_HEAT_COOL,
          "Heat + cool",
          channelFunc == SUPLA_CHANNELFNC_HVAC_THERMOSTAT_HEAT_COOL);
    }
    if (hvac->isFunctionSupported(
            SUPLA_CHANNELFNC_HVAC_THERMOSTAT_DIFFERENTIAL)) {
      sender->selectOption(
          SUPLA_CHANNELFNC_HVAC_THERMOSTAT_DIFFERENTIAL,
          "Differential",
          channelFunc == SUPLA_CHANNELFNC_HVAC_THERMOSTAT_DIFFERENTIAL);
    }
  });

  if (hvac->getChannelFunction() == SUPLA_CHANNELFNC_HVAC_THERMOSTAT &&
      !hvac->parameterFlags.SubfunctionHidden) {
    hvac->generateKey(key, "subfnc");
    emitSelectField(
        sender,
        key,
        "Room thermostat function",
        [&]() {
          sender->selectOption(SUPLA_HVAC_SUBFUNCTION_HEAT,
                               "Heat",
                               hvac->isHeatingSubfunction());
          sender->selectOption(SUPLA_HVAC_SUBFUNCTION_COOL,
                               "Cool",
                               hvac->isCoolingSubfunction());
        },
        hvac->parameterFlags.SubfunctionReadonly);
  }

  int hvacCount = 0;
  int pumpCount = 0;
  int hocsCount = 0;
  for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
       ch = ch->next()) {
    auto channelType = ch->getChannelType();
    if (channelType == SUPLA_CHANNELTYPE_HVAC) {
      hvacCount++;
    } else if (channelType == SUPLA_CHANNELTYPE_RELAY) {
      auto relayFunction = ch->getDefaultFunction();
      if (relayFunction == SUPLA_CHANNELFNC_PUMPSWITCH) {
        pumpCount++;
      } else if (relayFunction == SUPLA_CHANNELFNC_HEATORCOLDSOURCESWITCH) {
        hocsCount++;
      }
    }
  }

  if (hvacCount > 1 && !hvac->parameterFlags.MasterThermostatChannelNoHidden) {
    hvac->generateKey(key, "master");
    emitSelectField(
        sender,
        key,
        "Master thermostat",
        [&]() {
          sender->selectOption(-1, "Not set", !hvac->isMasterThermostatSet());
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_HVAC &&
                channelNumber != hvac->getChannelNumber()) {
              auto el =
                  Supla::Element::getElementByChannelNumber(channelNumber);
              auto otherHvac = reinterpret_cast<Supla::Control::HvacBase*>(el);
              if (!otherHvac->isMasterThermostatSet()) {
                char buf[100] = {};
                snprintf(buf, sizeof(buf), "Thermostat #%d", channelNumber);
                sender->selectOption(
                    channelNumber,
                    buf,
                    hvac->getMasterThermostatChannelNo() == channelNumber);
              }
            }
          }
        },
        hvac->parameterFlags.MasterThermostatChannelNoReadonly);
  }

  auto hvacMode = hvac->getChannel()->getHvacMode();
  hvac->generateKey(key, "hvac_mode");
  emitSelectField(sender, key, "Mode", [&]() {
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_OFF)) {
      sender->selectOption(SUPLA_HVAC_MODE_OFF,
                           "Off",
                           hvacMode == SUPLA_HVAC_MODE_OFF &&
                               !hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_HEAT)) {
      sender->selectOption(SUPLA_HVAC_MODE_HEAT,
                           "Heat",
                           hvacMode == SUPLA_HVAC_MODE_HEAT &&
                               !hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_COOL)) {
      sender->selectOption(
          SUPLA_HVAC_MODE_COOL, "Cool", hvacMode == SUPLA_HVAC_MODE_COOL);
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_HEAT_COOL)) {
      sender->selectOption(SUPLA_HVAC_MODE_HEAT_COOL,
                           "Heat + cool",
                           hvacMode == SUPLA_HVAC_MODE_HEAT_COOL &&
                               !hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_CMD_TURN_ON)) {
      sender->selectOption(SUPLA_HVAC_MODE_CMD_TURN_ON, "Turn on", false);
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_CMD_WEEKLY_SCHEDULE)) {
      sender->selectOption(SUPLA_HVAC_MODE_CMD_WEEKLY_SCHEDULE,
                           "Weekly schedule",
                           hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
  });

  if (hvac->isModeSupported(SUPLA_HVAC_MODE_HEAT)) {
    hvac->generateKey(key, "t_min");
    emitNumberField(sender, key, "Heating temperature setpoint [°C]", [&]() {
      return hvac->getTemperatureSetpointHeat();
    });
  }

  if (hvac->isModeSupported(SUPLA_HVAC_MODE_COOL)) {
    hvac->generateKey(key, "t_max");
    emitNumberField(sender, key, "Cooling temperature setpoint [°C]", [&]() {
      return hvac->getTemperatureSetpointCool();
    });
  }

  sender->tag("h2").body("Thermometers configuration");

  if (!hvac->parameterFlags.MainThermometerChannelNoHidden) {
    hvac->generateKey(key, "t_main");
    emitSelectField(
        sender,
        key,
        "Main thermometer channel number",
        [&]() {
          sender->selectOption(
              hvac->getChannelNumber(),
              "Not set",
              hvac->getMainThermometerChannelNo() == hvac->getChannelNumber());
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_THERMOMETER ||
                channelType == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR) {
              char buf[100] = {};
              snprintf(buf, sizeof(buf), "Thermometer #%d", channelNumber);
              sender->selectOption(
                  channelNumber,
                  buf,
                  hvac->getMainThermometerChannelNo() == channelNumber);
            }
          }
        },
        hvac->parameterFlags.MainThermometerChannelNoReadonly,
        hvac->parameterFlags.MainThermometerChannelNoHidden);
  }

  if (!hvac->parameterFlags.AuxThermometerChannelNoHidden) {
    hvac->generateKey(key, "t_aux");
    emitSelectField(
        sender,
        key,
        "Auxiliary thermometer channel number",
        [&]() {
          sender->selectOption(
              hvac->getChannelNumber(),
              "Not set",
              hvac->getAuxThermometerChannelNo() == hvac->getChannelNumber());
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_THERMOMETER ||
                channelType == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR) {
              char buf[100] = {};
              snprintf(buf, sizeof(buf), "Thermometer #%d", channelNumber);
              sender->selectOption(
                  channelNumber,
                  buf,
                  hvac->getAuxThermometerChannelNo() == channelNumber);
            }
          }
        },
        hvac->parameterFlags.AuxThermometerChannelNoReadonly,
        hvac->parameterFlags.AuxThermometerChannelNoHidden);
  }

  if (!hvac->parameterFlags.AuxThermometerTypeHidden) {
    hvac->generateKey(key, "t_aux_type");
    auto tSecType = hvac->getAuxThermometerType();
    emitSelectField(
        sender,
        key,
        "Auxiliary thermometer type",
        [&]() {
          sender->selectOption(
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_NOT_SET,
              "Not set",
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_NOT_SET);
          sender->selectOption(
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_DISABLED,
              "Disabled",
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_DISABLED);
          sender->selectOption(
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_FLOOR,
              "Floor",
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_FLOOR);
          sender->selectOption(
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_WATER,
              "Water",
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_WATER);
          sender->selectOption(
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_GENERIC_COOLER,
              "Generic cooler",
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_GENERIC_COOLER);
          sender->selectOption(
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_GENERIC_HEATER,
              "Generic heater",
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_GENERIC_HEATER);
        },
        hvac->parameterFlags.AuxThermometerTypeReadonly,
        hvac->parameterFlags.AuxThermometerTypeHidden);
  }

  if (!hvac->parameterFlags.AuxMinMaxSetpointEnabledHidden) {
    hvac->generateKey(key, "aux_ctrl");
    char auxChangeFn[48] = {};
    char auxOnChange[52] = {};
    snprintf(auxChangeFn,
             sizeof(auxChangeFn),
             "auxSetpointEnabledChange_%d",
             hvac->getChannelNumber());
    snprintf(auxOnChange, sizeof(auxOnChange), "%s()", auxChangeFn);
    emitSwitchField(sender,
                    key,
                    "Enable auxiliary min. and max. setpoints",
                    hvac->isAuxMinMaxSetpointEnabled(),
                    hvac->parameterFlags.AuxMinMaxSetpointEnabledReadonly,
                    auxOnChange);

    Supla::sendFlash(sender, PSTR("<script>"
        "function "));
    sender->send(auxChangeFn);
    Supla::sendFlash(sender, PSTR("(){"
        "var e=document.getElementById(\""));
    sender->send(key);
    Supla::sendFlash(sender, PSTR("\"),"
        "c=document.getElementById(\""));
    sender->send(auxSettingsKey);
    Supla::sendFlash(sender, PSTR("\"),"
        "l=e.checked?\"block\":\"none\";"
        "c.style.display=l;}"
        "</script>"));
  }

  if (!hvac->parameterFlags.TemperaturesAuxMinSetpointHidden ||
      !hvac->parameterFlags.TemperaturesAuxMaxSetpointHidden) {
    sender->toggleBox(
        auxSettingsKey, hvac->isAuxMinMaxSetpointEnabled(), [&]() {
          if (!hvac->parameterFlags.TemperaturesAuxMinSetpointHidden) {
            hvac->generateKey(key, "t_aux_min");
            emitNumberField(
                sender,
                key,
                "Aux min. temperature setpoint [°C]",
                [&]() { return hvac->getTemperatureAuxMinSetpoint(); },
                hvac->parameterFlags.TemperaturesAuxMinSetpointReadonly);
          }

          if (!hvac->parameterFlags.TemperaturesAuxMaxSetpointHidden) {
            hvac->generateKey(key, "t_aux_max");
            emitNumberField(
                sender,
                key,
                "Aux max. temperature setpoint [°C]",
                [&]() { return hvac->getTemperatureAuxMaxSetpoint(); },
                hvac->parameterFlags.TemperaturesAuxMaxSetpointReadonly);
          }
        });
  }

  sender->tag("h2").body("Absolute temperature limits");
  hvac->generateKey(key, "r_lo");
  emitNumberField(sender, key, "Room min. temperature [°C]", [&]() { return hvac->getTemperatureRoomMin(); });
  hvac->generateKey(key, "r_hi");
  emitNumberField(sender, key, "Room max. temperature [°C]", [&]() { return hvac->getTemperatureRoomMax(); });
  hvac->generateKey(key, "a_lo");
  emitNumberField(sender, key, "Aux min. temperature [°C]", [&]() { return hvac->getTemperatureAuxMin(); });
  hvac->generateKey(key, "a_hi");
  emitNumberField(sender, key, "Aux max. temperature [°C]", [&]() { return hvac->getTemperatureAuxMax(); });

  if (!hvac->parameterFlags.AntiFreezeAndOverheatProtectionEnabledHidden) {
    sender->tag("h2").body("Anti freeze and overheat protection");
    hvac->generateKey(key, "anti_freeze");
    char antiFreezeChangeFn[48] = {};
    char antiFreezeOnChange[52] = {};
    snprintf(antiFreezeChangeFn,
             sizeof(antiFreezeChangeFn),
             "antiFreezeAndHeatProtectionChange_%d",
             hvac->getChannelNumber());
    snprintf(antiFreezeOnChange,
             sizeof(antiFreezeOnChange),
             "%s()",
             antiFreezeChangeFn);
    emitSwitchField(
        sender,
        key,
        "Enable anti-freeze and overheat protection",
        hvac->isAntiFreezeAndHeatProtectionEnabled(),
        hvac->parameterFlags.AntiFreezeAndOverheatProtectionEnabledReadonly,
        antiFreezeOnChange);

    Supla::sendFlash(sender, PSTR("<script>"
        "function "));
    sender->send(antiFreezeChangeFn);
    Supla::sendFlash(sender, PSTR("(){"
        "var e=document.getElementById(\""));
    sender->send(key);
    Supla::sendFlash(sender, PSTR("\"),"
        "c=document.getElementById(\""));
    sender->send(antiFreezeSettingsKey);
    Supla::sendFlash(sender, PSTR("\"),"
        "l=e.checked?\"block\":\"none\";"
        "c.style.display=l;}"
        "</script>"));
  }

  if (!hvac->parameterFlags.TemperaturesFreezeProtectionHidden ||
      !hvac->parameterFlags.TemperaturesHeatProtectionHidden) {
    sender->toggleBox(
        antiFreezeSettingsKey,
        hvac->isAntiFreezeAndHeatProtectionEnabled(),
        [&]() {
          if (!hvac->parameterFlags.TemperaturesFreezeProtectionHidden) {
            hvac->generateKey(key, "t_freeze");
            emitNumberField(
                sender,
                key,
                "Freeze protection [°C]",
                [&]() { return hvac->getTemperatureFreezeProtection(); },
                hvac->parameterFlags.TemperaturesFreezeProtectionReadonly);
          }

          if (!hvac->parameterFlags.TemperaturesHeatProtectionHidden) {
            hvac->generateKey(key, "t_heat");
            emitNumberField(
                sender,
                key,
                "Overheat protection [°C]",
                [&]() { return hvac->getTemperatureHeatProtection(); },
                hvac->parameterFlags.TemperaturesHeatProtectionReadonly);
          }
        });
  }

  sender->tag("h2").body("Behavior settings");

  int countSensors = 0;
  int sensorId = 0;
  for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
       ch = ch->next()) {
    auto channelType = ch->getChannelType();
    if (channelType == SUPLA_CHANNELTYPE_BINARYSENSOR) {
      countSensors++;
      sensorId = ch->getChannelNumber();
    }
  }
  if (countSensors > 0 && !hvac->parameterFlags.BinarySensorChannelNoHidden) {
    hvac->generateKey(key, "sensor");
    emitSelectField(
        sender,
        key,
        "Turn off based on sensor state",
        [&]() {
          sender->selectOption(
              hvac->getChannelNumber(),
              "Disabled",
              hvac->getBinarySensorChannelNo() == hvac->getChannelNumber());
          if (countSensors == 1) {
            sender->selectOption(sensorId,
                                 "Enabled",
                                 hvac->getBinarySensorChannelNo() == sensorId);
          } else {
            for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
                 ch = ch->next()) {
              auto channelType = ch->getChannelType();
              if (channelType == SUPLA_CHANNELTYPE_BINARYSENSOR) {
                char buf[100] = {};
                auto channelNumber = ch->getChannelNumber();
                snprintf(buf, sizeof(buf), "Use sensor #%d", channelNumber);
                sender->selectOption(
                    channelNumber,
                    buf,
                    hvac->getBinarySensorChannelNo() == channelNumber);
              }
            }
          }
        },
        hvac->parameterFlags.BinarySensorChannelNoReadonly);
  }

  if (pumpCount > 0 && !hvac->parameterFlags.PumpSwitchHidden) {
    hvac->generateKey(key, "pump");
    emitSelectField(
        sender,
        key,
        "Pump switch",
        [&]() {
          sender->selectOption(-1, "Not set", !hvac->isPumpSwitchSet());
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_RELAY) {
              auto relayFunction = ch->getDefaultFunction();
              if (relayFunction == SUPLA_CHANNELFNC_PUMPSWITCH) {
                char buf[100] = {};
                snprintf(buf, sizeof(buf), "Pump switch #%d", channelNumber);
                sender->selectOption(
                    channelNumber,
                    buf,
                    hvac->getPumpSwitchChannelNo() == channelNumber);
              }
            }
          }
        },
        hvac->parameterFlags.PumpSwitchReadonly);
  }

  if (hocsCount > 0 && !hvac->parameterFlags.HeatOrColdSourceSwitchHidden) {
    hvac->generateKey(key, "hocs");
    emitSelectField(
        sender,
        key,
        "Heat or cold source switch",
        [&]() {
          sender->selectOption(
              -1, "Not set", !hvac->isHeatOrColdSourceSwitchSet());
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_RELAY) {
              auto relayFunction = ch->getDefaultFunction();
              if (relayFunction == SUPLA_CHANNELFNC_HEATORCOLDSOURCESWITCH) {
                char buf[100] = {};
                snprintf(buf,
                         sizeof(buf),
                         "Heat or cold source switch #%d",
                         channelNumber);
                sender->selectOption(
                    channelNumber,
                    buf,
                    hvac->getHeatOrColdSourceSwitchChannelNo() ==
                        channelNumber);
              }
            }
          }
        },
        hvac->parameterFlags.HeatOrColdSourceSwitchReadonly);
  }

  if (!hvac->parameterFlags.UsedAlgorithmHidden) {
    hvac->generateKey(key, "algorithm");
    emitSelectField(
        sender,
        key,
        "Algorithm",
        [&]() {
          if (hvac->isAlgorithmValid(
                  SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_MIDDLE)) {
            sender->selectOption(
                SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_MIDDLE,
                "On/Off middle",
                hvac->getUsedAlgorithm() ==
                    SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_MIDDLE);
          }
          if (hvac->isAlgorithmValid(
                  SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_AT_MOST)) {
            sender->selectOption(
                SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_AT_MOST,
                "On/Off at most",
                hvac->getUsedAlgorithm() ==
                    SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_AT_MOST);
          }
          if (hvac->isAlgorithmValid(SUPLA_HVAC_ALGORITHM_PID)) {
            sender->selectOption(
                SUPLA_HVAC_ALGORITHM_PID,
                "PID",
                hvac->getUsedAlgorithm() == SUPLA_HVAC_ALGORITHM_PID);
          }
        },
        hvac->parameterFlags.UsedAlgorithmReadonly);
  }

  if (!hvac->parameterFlags.TemperaturesHisteresisHidden) {
    hvac->generateKey(key, "t_hister");
    emitNumberField(
        sender,
        key,
        "Histeresis [°C]",
        [&]() { return hvac->getTemperatureHisteresis(); },
        hvac->parameterFlags.TemperaturesHisteresisReadonly);
  }

  if (!hvac->parameterFlags.MinOnTimeSHidden) {
    hvac->generateKey(key, "min_on_s");
    emitIntField(
        sender,
        key,
        "Minimum ON time before output can be turned off [s]",
        [&]() { return hvac->getMinOnTimeS(); },
        hvac->parameterFlags.MinOnTimeSReadonly);
  }

  if (!hvac->parameterFlags.MinOffTimeSHidden) {
    hvac->generateKey(key, "min_off_s");
    emitIntField(
        sender,
        key,
        "Minimum OFF time before output can be turned on [s]",
        [&]() { return hvac->getMinOffTimeS(); },
        hvac->parameterFlags.MinOffTimeSReadonly);
  }

  if (!hvac->parameterFlags.OutputValueOnErrorHidden &&
      hvac->isOutputControlledInternally()) {
    hvac->generateKey(key, "error_val");
    emitSelectField(
        sender,
        key,
        "Output value on error",
        [&]() {
          sender->selectOption(0, "Off", hvac->getOutputValueOnError() == 0);
          sender->selectOption(
              100, "Heat", hvac->getOutputValueOnError() == 100);
          sender->selectOption(
              -100, "Cool", hvac->getOutputValueOnError() == -100);
        },
        hvac->parameterFlags.OutputValueOnErrorReadonly);
  }

  if (!hvac->parameterFlags
           .TemperatureSetpointChangeSwitchesToManualModeHidden) {
    hvac->generateKey(key, "t_chng_keeps");
    emitSwitchField(sender,
                    key,
                    "Temperature setpoint change switches to manual mode",
                    hvac->isTemperatureSetpointChangeSwitchesToManualMode(),
                    hvac->parameterFlags
                        .TemperatureSetpointChangeSwitchesToManualModeReadonly,
                    nullptr);
  }

  Supla::sendFlash(sender, PSTR("</div>"));
}

}
}
#endif
