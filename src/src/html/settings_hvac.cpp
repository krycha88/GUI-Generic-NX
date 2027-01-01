// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#if defined(SUPLA_HVAC)
#include "settings_fields.h"
#include "web_message.h"
#include "gpio_parameter.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include <supla/channels/channel.h>
#ifdef ARDUINO_ARCH_ESP32
#include <supla/control/hvac_config.h>
#endif
#include <supla/storage/storage.h>
#include <supla/storage/config.h>
#include <supla/storage/config_tags.h>
#include <supla/tools.h>
#ifdef SUPLA_SUPLAN_ENABLED
#include <supla/channels/channel_reference.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

bool clampProgramTemperatures(TWeeklyScheduleProgram& program, int16_t minimum, int16_t maximum) {
  bool changed = false;
  auto clamp = [&](int16_t temperature) {
    const int16_t bounded = temperature < minimum ? minimum : temperature > maximum ? maximum : temperature;
    changed |= bounded != temperature;
    return bounded;
  };
  if (program.Mode == SUPLA_HVAC_MODE_HEAT || program.Mode == SUPLA_HVAC_MODE_HEAT_COOL)
    program.SetpointTemperatureHeat = clamp(program.SetpointTemperatureHeat);
  if (program.Mode == SUPLA_HVAC_MODE_COOL || program.Mode == SUPLA_HVAC_MODE_HEAT_COOL)
    program.SetpointTemperatureCool = clamp(program.SetpointTemperatureCool);
  return changed;
}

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

#ifdef SUPLA_SUPLAN_ENABLED
using ReferenceField = Supla::Control::HvacBase::ReferenceField;

// Kanał zdalny (SupLAN) wybrany w Cloud nie ma lokalnego numeru, opcja "keep" zachowuje przypisanie.
bool isRemoteReference(Supla::Control::HvacBase* hvac, ReferenceField field) {
  const auto ref = hvac->channelReference(field);
  return ref.kind == Supla::ChannelReferenceKind::SERVER_CHANNEL && Supla::localReferenceNumber(ref) < 0;
}

void remoteReferenceOption(Supla::WebSender* sender, Supla::Control::HvacBase* hvac, ReferenceField field) {
  if (!isRemoteReference(hvac, field)) return;
  char buf[64] = {};
  SUPLA_WEB_SNPRINTF(buf, sizeof(buf), S_HVAC_REMOTE_KEEP_FMT,
                     static_cast<unsigned long>(hvac->channelReference(field).id));
  sender->selectOption("keep", buf, true);
}
#else
#define isRemoteReference(...) false
#define remoteReferenceOption(...) ((void)0)
#endif

template <typename Fn>
void emitSelectField(Supla::WebSender* sender,
                     const char* key,
                     const char* label,
                     Fn&& fill,
                     bool disabled = false,
                     bool hidden = false) {
  labeledFieldP(sender, key, label, [&]() {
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
        labelForP(sender, key, label);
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
  labeledFieldP(sender, key, label, [&]() {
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
  labeledFieldP(sender, key, label, [&]() {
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
  const int32_t function = cfg->getChannelFunction(hvac->getChannelNumber());
  if (!hvac->isFunctionSupported(function)) return;
  char key[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
#ifdef ARDUINO_ARCH_ESP32
  using Supla::Control::HvacStoredConfigV2;
  hvac->generateKey(key, "hvac_cfg2");
  const int size = cfg->getBlobSize(key);
  if (size >= 0) {
    HvacStoredConfigV2 record = {};
    Supla::Control::HvacConfiguration stored;
    if ((size != sizeof(record) && size != offsetof(HvacStoredConfigV2, serverNone)) ||
        !cfg->getBlob(key, reinterpret_cast<char*>(&record), size) ||
        record.function != static_cast<uint32_t>(function) ||
        !Supla::Control::restoreHvacConfig(record, &stored) ||
        !applyTemperatureLimits(hvac, &stored.Temperatures)) return;
  } else
#endif
  {
    hvac->generateKey(key, Supla::ConfigTag::HvacCfgTag);
    TChannelConfig_HVAC stored = {};
#ifdef ARDUINO_ARCH_ESP32
    if (cfg->getBlobSize(key) != sizeof(stored)) return;
#endif
    if (!cfg->getBlob(key, reinterpret_cast<char*>(&stored), sizeof(stored)) ||
        !applyTemperatureLimits(hvac, &stored.Temperatures)) return;
  }
  hvac->setDefaultTemperatureRoomMin(function, hvac->getTemperatureRoomMin());
  hvac->setDefaultTemperatureRoomMax(function, hvac->getTemperatureRoomMax());
}

bool SettingsHvacParameters::handleResponse(const char* key, const char* value) {
#ifdef SUPLA_GPIO_PARAMETERS
  for (uint8_t i = 0; i < ::config.channelCount; ++i) {
    auto &channel = ::config.channels[i];
    if (channel.gpio < 0 || channel.type != CHANNEL_HVAC ||
        channel.suplaChannelNumber != hvac->getChannelNumber()) continue;
    char name[20];
    snprintf(name, sizeof(name), "gpioLevel%d", channel.gpio);
    if (strcmp(key, name) != 0) continue;
    if (atoi(value) != 0) channel.flags |= CHANNEL_FLAG_INVERTED;
    else channel.flags &= ~CHANNEL_FLAG_INVERTED;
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
  const char* errorMessage = PSTR(S_HVAC_INVALID_LIMITS);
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
      if (limitsApplied) errorMessage = PSTR(S_HVAC_INVALID_CONFIG);
      limitsChanged = hvac->getTemperatureRoomMin() != previousLimits[0] ||
                      hvac->getTemperatureRoomMax() != previousLimits[1] ||
                      hvac->getTemperatureAuxMin() != previousLimits[2] ||
                      hvac->getTemperatureAuxMax() != previousLimits[3];
      if (saveValid && limitsChanged) {
        for (int i = 0; i < 2 && saveValid; ++i) {
          if (i == 1 && !hvac->isAltWeeklySchedulePossible()) continue;
          for (int p = 0; p < SUPLA_WEEKLY_SCHEDULE_PROGRAMS_MAX_SIZE && saveValid; ++p) {
            auto program = hvac->getProgramById(p + 1, i == 1);
            clampProgramTemperatures(program, hvac->getTemperatureMainMin(), hvac->getTemperatureMainMax());
            saveValid = hvac->isProgramValid(program, i == 1);
            if (!saveValid) errorMessage = PSTR(S_HVAC_INVALID_SCHEDULE);
          }
        }
      }
    }
    if (saveValid) {
      errorMessage = PSTR(S_HVAC_INVALID_CONFIG);
#ifdef SUPLA_SUPLAN_ENABLED
      saveValid = hvac->handleLocalChannelConfig(config, referenceChanges) == SUPLA_CONFIG_RESULT_TRUE;
#else
      saveValid = hvac->handleChannelConfig(config, true) == SUPLA_CONFIG_RESULT_TRUE;
#endif
    }
#ifdef SUPLA_SUPLAN_ENABLED
    referenceChanges = 0;
#endif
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
      for (int i = 0; i < 2; ++i) {
        if (i == 1 && !hvac->isAltWeeklySchedulePossible()) continue;
        for (int p = 0; p < SUPLA_WEEKLY_SCHEDULE_PROGRAMS_MAX_SIZE; ++p) {
          auto program = hvac->getProgramById(p + 1, i == 1);
          if (!clampProgramTemperatures(program, hvac->getTemperatureMainMin(), hvac->getTemperatureMainMax())) continue;
          hvac->setProgram(p + 1, program.Mode, program.SetpointTemperatureHeat,
                           program.SetpointTemperatureCool, i == 1);
        }
      }
    }
    delete config;
    config = nullptr;
    hvacConfig = nullptr;
  }
  if (!saveValid) {
    WebMessage::error(errorMessage);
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
    if (channel.gpio < 0 || channel.type != CHANNEL_HVAC ||
        channel.suplaChannelNumber != hvac->getChannelNumber()) continue;
    auto box = sender->tag("div");
    box.attr("class", "box").close();
    char name[20], title[64], typeName[32];
    Supla::copyFlash(typeName, PSTR(S_FN_HVAC_OUTPUT), sizeof(typeName));
    SUPLA_WEB_SNPRINTF(title, sizeof(title), S_PARAMETERS_FMT, typeName);
    sender->tag("h3").body(title);
    snprintf(title, sizeof(title), "GPIO %d", channel.gpio);
    sender->tag("h4").body(title);
    snprintf(name, sizeof(name), "gpioLevel%d", channel.gpio);
    labeledFieldP(sender, name, PSTR(S_ACTIVE_STATE), [&]() {
      sender->selectInput(name, name, [&]() {
        selectOptionP(sender, 0, PSTR(S_ACTIVE_LOW), !channel.isInverted());
        selectOptionP(sender, 1, PSTR(S_ACTIVE_HIGH), channel.isInverted());
      });
    }, "form-field");
    box.end();
  }
#endif

  char key[16] = {};
  int32_t channelFunc = hvac->getChannel()->getDefaultFunction();

  char tmp[100] = {};
  SUPLA_WEB_SNPRINTF(tmp, sizeof(tmp), S_THERMOSTAT_FMT, hvac->getChannelNumber());
  char auxSettingsKey[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
  hvac->generateKey(auxSettingsKey, "aux_box");
  char antiFreezeSettingsKey[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
  hvac->generateKey(antiFreezeSettingsKey, "af_box");

  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  sender->tag("h3").body(tmp);

  hvac->generateKey(key, "fnc");
  emitSelectField(sender, key, PSTR(S_HVAC_CHANNEL_FUNCTION), [&]() {
    if (hvac->isFunctionSupported(SUPLA_CHANNELFNC_HVAC_THERMOSTAT)) {
      selectOptionP(sender,SUPLA_CHANNELFNC_HVAC_THERMOSTAT,
                           PSTR(S_HVAC_ROOM_THERMOSTAT),
                           channelFunc == SUPLA_CHANNELFNC_HVAC_THERMOSTAT);
    }
    if (hvac->isFunctionSupported(SUPLA_CHANNELFNC_HVAC_DOMESTIC_HOT_WATER)) {
      selectOptionP(sender,
          SUPLA_CHANNELFNC_HVAC_DOMESTIC_HOT_WATER,
          PSTR(S_HVAC_DHW),
          channelFunc == SUPLA_CHANNELFNC_HVAC_DOMESTIC_HOT_WATER);
    }
    if (hvac->isFunctionSupported(SUPLA_CHANNELFNC_HVAC_THERMOSTAT_HEAT_COOL)) {
      selectOptionP(sender,
          SUPLA_CHANNELFNC_HVAC_THERMOSTAT_HEAT_COOL,
          PSTR(S_HVAC_HEAT_COOL),
          channelFunc == SUPLA_CHANNELFNC_HVAC_THERMOSTAT_HEAT_COOL);
    }
    if (hvac->isFunctionSupported(
            SUPLA_CHANNELFNC_HVAC_THERMOSTAT_DIFFERENTIAL)) {
      selectOptionP(sender,
          SUPLA_CHANNELFNC_HVAC_THERMOSTAT_DIFFERENTIAL,
          PSTR(S_HVAC_DIFFERENTIAL),
          channelFunc == SUPLA_CHANNELFNC_HVAC_THERMOSTAT_DIFFERENTIAL);
    }
  });

  if (hvac->getChannelFunction() == SUPLA_CHANNELFNC_HVAC_THERMOSTAT &&
      !hvac->parameterFlags.SubfunctionHidden) {
    hvac->generateKey(key, "subfnc");
    emitSelectField(
        sender,
        key,
        PSTR(S_HVAC_ROOM_THERMOSTAT_FUNCTION),
        [&]() {
          selectOptionP(sender,SUPLA_HVAC_SUBFUNCTION_HEAT,
                               PSTR(S_HVAC_HEAT),
                               hvac->isHeatingSubfunction());
          selectOptionP(sender,SUPLA_HVAC_SUBFUNCTION_COOL,
                               PSTR(S_HVAC_COOL),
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

  if ((hvacCount > 1 || isRemoteReference(hvac, ReferenceField::MasterThermostat)) &&
      !hvac->parameterFlags.MasterThermostatChannelNoHidden) {
    hvac->generateKey(key, "master");
    emitSelectField(
        sender,
        key,
        PSTR(S_HVAC_MASTER),
        [&]() {
          remoteReferenceOption(sender, hvac, ReferenceField::MasterThermostat);
          selectOptionP(sender,-1, PSTR(S_NOT_SET),
                        !hvac->isMasterThermostatSet() && !isRemoteReference(hvac, ReferenceField::MasterThermostat));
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
                SUPLA_WEB_SNPRINTF(buf, sizeof(buf), S_THERMOSTAT_FMT, channelNumber);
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
  emitSelectField(sender, key, PSTR(S_HVAC_MODE), [&]() {
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_OFF)) {
      selectOptionP(sender,SUPLA_HVAC_MODE_OFF,
                           PSTR(S_HVAC_OFF),
                           hvacMode == SUPLA_HVAC_MODE_OFF &&
                               !hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_HEAT)) {
      selectOptionP(sender,SUPLA_HVAC_MODE_HEAT,
                           PSTR(S_HVAC_HEAT),
                           hvacMode == SUPLA_HVAC_MODE_HEAT &&
                               !hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_COOL)) {
      selectOptionP(sender,
          SUPLA_HVAC_MODE_COOL, PSTR(S_HVAC_COOL), hvacMode == SUPLA_HVAC_MODE_COOL);
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_HEAT_COOL)) {
      selectOptionP(sender,SUPLA_HVAC_MODE_HEAT_COOL,
                           PSTR(S_HVAC_HEAT_COOL),
                           hvacMode == SUPLA_HVAC_MODE_HEAT_COOL &&
                               !hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_CMD_TURN_ON)) {
      selectOptionP(sender,SUPLA_HVAC_MODE_CMD_TURN_ON, PSTR(S_HVAC_TURN_ON), false);
    }
    if (hvac->isModeSupported(SUPLA_HVAC_MODE_CMD_WEEKLY_SCHEDULE)) {
      selectOptionP(sender,SUPLA_HVAC_MODE_CMD_WEEKLY_SCHEDULE,
                           PSTR(S_HVAC_WEEKLY),
                           hvac->getChannel()->isHvacFlagWeeklySchedule());
    }
  });

  if (hvac->isModeSupported(SUPLA_HVAC_MODE_HEAT)) {
    hvac->generateKey(key, "t_min");
    emitNumberField(sender, key, PSTR(S_HVAC_HEAT_SETPOINT), [&]() {
      return hvac->getTemperatureSetpointHeat();
    });
  }

  if (hvac->isModeSupported(SUPLA_HVAC_MODE_COOL)) {
    hvac->generateKey(key, "t_max");
    emitNumberField(sender, key, PSTR(S_HVAC_COOL_SETPOINT), [&]() {
      return hvac->getTemperatureSetpointCool();
    });
  }

  sender->tag("h2").body(flashText(sender, PSTR(S_HVAC_THERMOMETERS)));

  if (!hvac->parameterFlags.MainThermometerChannelNoHidden) {
    hvac->generateKey(key, "t_main");
    emitSelectField(
        sender,
        key,
        PSTR(S_HVAC_MAIN_THERMOMETER),
        [&]() {
          remoteReferenceOption(sender, hvac, ReferenceField::MainThermometer);
          selectOptionP(sender,
              hvac->getChannelNumber(),
              PSTR(S_NOT_SET),
              hvac->getMainThermometerChannelNo() == hvac->getChannelNumber() &&
                  !isRemoteReference(hvac, ReferenceField::MainThermometer));
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_THERMOMETER ||
                channelType == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR) {
              char buf[100] = {};
              SUPLA_WEB_SNPRINTF(buf, sizeof(buf), S_THERMOMETER_FMT, channelNumber);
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
        PSTR(S_HVAC_AUX_THERMOMETER),
        [&]() {
          remoteReferenceOption(sender, hvac, ReferenceField::AuxThermometer);
          selectOptionP(sender,
              hvac->getChannelNumber(),
              PSTR(S_NOT_SET),
              hvac->getAuxThermometerChannelNo() == hvac->getChannelNumber() &&
                  !isRemoteReference(hvac, ReferenceField::AuxThermometer));
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_THERMOMETER ||
                channelType == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR) {
              char buf[100] = {};
              SUPLA_WEB_SNPRINTF(buf, sizeof(buf), S_THERMOMETER_FMT, channelNumber);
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
        PSTR(S_HVAC_AUX_TYPE),
        [&]() {
          selectOptionP(sender,
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_NOT_SET,
              PSTR(S_NOT_SET),
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_NOT_SET);
          selectOptionP(sender,
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_DISABLED,
              PSTR(S_DISABLED),
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_DISABLED);
          selectOptionP(sender,
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_FLOOR,
              PSTR(S_HVAC_FLOOR),
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_FLOOR);
          selectOptionP(sender,
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_WATER,
              PSTR(S_HVAC_WATER),
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_WATER);
          selectOptionP(sender,
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_GENERIC_COOLER,
              PSTR(S_HVAC_GENERIC_COOLER),
              tSecType == SUPLA_HVAC_AUX_THERMOMETER_TYPE_GENERIC_COOLER);
          selectOptionP(sender,
              SUPLA_HVAC_AUX_THERMOMETER_TYPE_GENERIC_HEATER,
              PSTR(S_HVAC_GENERIC_HEATER),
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
                    PSTR(S_HVAC_AUX_MINMAX_ENABLE),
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
                PSTR(S_HVAC_AUX_MIN_SETPOINT),
                [&]() { return hvac->getTemperatureAuxMinSetpoint(); },
                hvac->parameterFlags.TemperaturesAuxMinSetpointReadonly);
          }

          if (!hvac->parameterFlags.TemperaturesAuxMaxSetpointHidden) {
            hvac->generateKey(key, "t_aux_max");
            emitNumberField(
                sender,
                key,
                PSTR(S_HVAC_AUX_MAX_SETPOINT),
                [&]() { return hvac->getTemperatureAuxMaxSetpoint(); },
                hvac->parameterFlags.TemperaturesAuxMaxSetpointReadonly);
          }
        });
  }

  sender->tag("h2").body(flashText(sender, PSTR(S_HVAC_ABS_LIMITS)));
  hvac->generateKey(key, "r_lo");
  emitNumberField(sender, key, PSTR(S_HVAC_ROOM_MIN), [&]() { return hvac->getTemperatureRoomMin(); });
  hvac->generateKey(key, "r_hi");
  emitNumberField(sender, key, PSTR(S_HVAC_ROOM_MAX), [&]() { return hvac->getTemperatureRoomMax(); });
  hvac->generateKey(key, "a_lo");
  emitNumberField(sender, key, PSTR(S_HVAC_AUX_MIN), [&]() { return hvac->getTemperatureAuxMin(); });
  hvac->generateKey(key, "a_hi");
  emitNumberField(sender, key, PSTR(S_HVAC_AUX_MAX), [&]() { return hvac->getTemperatureAuxMax(); });

  if (!hvac->parameterFlags.AntiFreezeAndOverheatProtectionEnabledHidden) {
    sender->tag("h2").body(flashText(sender, PSTR(S_HVAC_ANTIFREEZE_SECTION)));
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
        PSTR(S_HVAC_ANTIFREEZE_ENABLE),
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
                PSTR(S_HVAC_FREEZE_PROTECTION),
                [&]() { return hvac->getTemperatureFreezeProtection(); },
                hvac->parameterFlags.TemperaturesFreezeProtectionReadonly);
          }

          if (!hvac->parameterFlags.TemperaturesHeatProtectionHidden) {
            hvac->generateKey(key, "t_heat");
            emitNumberField(
                sender,
                key,
                PSTR(S_HVAC_OVERHEAT_PROTECTION),
                [&]() { return hvac->getTemperatureHeatProtection(); },
                hvac->parameterFlags.TemperaturesHeatProtectionReadonly);
          }
        });
  }

  sender->tag("h2").body(flashText(sender, PSTR(S_HVAC_BEHAVIOR)));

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
  if ((countSensors > 0 || isRemoteReference(hvac, ReferenceField::BinarySensor)) &&
      !hvac->parameterFlags.BinarySensorChannelNoHidden) {
    hvac->generateKey(key, "sensor");
    emitSelectField(
        sender,
        key,
        PSTR(S_HVAC_SENSOR_OFF),
        [&]() {
          remoteReferenceOption(sender, hvac, ReferenceField::BinarySensor);
          selectOptionP(sender,
              hvac->getChannelNumber(),
              PSTR(S_DISABLED),
              hvac->getBinarySensorChannelNo() == hvac->getChannelNumber() &&
                  !isRemoteReference(hvac, ReferenceField::BinarySensor));
          if (countSensors == 1) {
            selectOptionP(sender,sensorId,
                                 PSTR(S_ENABLED),
                                 hvac->getBinarySensorChannelNo() == sensorId);
          } else {
            for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
                 ch = ch->next()) {
              auto channelType = ch->getChannelType();
              if (channelType == SUPLA_CHANNELTYPE_BINARYSENSOR) {
                char buf[100] = {};
                auto channelNumber = ch->getChannelNumber();
                SUPLA_WEB_SNPRINTF(buf, sizeof(buf), S_HVAC_USE_SENSOR_FMT, channelNumber);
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

  if ((pumpCount > 0 || isRemoteReference(hvac, ReferenceField::PumpSwitch)) &&
      !hvac->parameterFlags.PumpSwitchHidden) {
    hvac->generateKey(key, "pump");
    emitSelectField(
        sender,
        key,
        PSTR(S_HVAC_PUMP),
        [&]() {
          remoteReferenceOption(sender, hvac, ReferenceField::PumpSwitch);
          selectOptionP(sender,-1, PSTR(S_NOT_SET),
                        !hvac->isPumpSwitchSet() && !isRemoteReference(hvac, ReferenceField::PumpSwitch));
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_RELAY) {
              auto relayFunction = ch->getDefaultFunction();
              if (relayFunction == SUPLA_CHANNELFNC_PUMPSWITCH) {
                char buf[100] = {};
                SUPLA_WEB_SNPRINTF(buf, sizeof(buf), S_HVAC_PUMP_FMT, channelNumber);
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

  if ((hocsCount > 0 || isRemoteReference(hvac, ReferenceField::HeatOrColdSourceSwitch)) &&
      !hvac->parameterFlags.HeatOrColdSourceSwitchHidden) {
    hvac->generateKey(key, "hocs");
    emitSelectField(
        sender,
        key,
        PSTR(S_HVAC_HOCS),
        [&]() {
          remoteReferenceOption(sender, hvac, ReferenceField::HeatOrColdSourceSwitch);
          selectOptionP(sender,
              -1, PSTR(S_NOT_SET),
              !hvac->isHeatOrColdSourceSwitchSet() &&
                  !isRemoteReference(hvac, ReferenceField::HeatOrColdSourceSwitch));
          for (Supla::Channel* ch = Supla::Channel::Begin(); ch != nullptr;
               ch = ch->next()) {
            int channelNumber = ch->getChannelNumber();
            auto channelType = ch->getChannelType();
            if (channelType == SUPLA_CHANNELTYPE_RELAY) {
              auto relayFunction = ch->getDefaultFunction();
              if (relayFunction == SUPLA_CHANNELFNC_HEATORCOLDSOURCESWITCH) {
                char buf[100] = {};
                SUPLA_WEB_SNPRINTF(buf,
                         sizeof(buf),
                         S_HVAC_HOCS_FMT,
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
        PSTR(S_HVAC_ALGORITHM),
        [&]() {
          if (hvac->isAlgorithmValid(
                  SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_MIDDLE)) {
            selectOptionP(sender,
                SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_MIDDLE,
                PSTR(S_HVAC_ONOFF_MIDDLE),
                hvac->getUsedAlgorithm() ==
                    SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_MIDDLE);
          }
          if (hvac->isAlgorithmValid(
                  SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_AT_MOST)) {
            selectOptionP(sender,
                SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_AT_MOST,
                PSTR(S_HVAC_ONOFF_AT_MOST),
                hvac->getUsedAlgorithm() ==
                    SUPLA_HVAC_ALGORITHM_ON_OFF_SETPOINT_AT_MOST);
          }
          if (hvac->isAlgorithmValid(SUPLA_HVAC_ALGORITHM_PID)) {
            selectOptionP(sender,
                SUPLA_HVAC_ALGORITHM_PID,
                PSTR("PID"),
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
        PSTR(S_HVAC_HISTERESIS),
        [&]() { return hvac->getTemperatureHisteresis(); },
        hvac->parameterFlags.TemperaturesHisteresisReadonly);
  }

  if (!hvac->parameterFlags.MinOnTimeSHidden) {
    hvac->generateKey(key, "min_on_s");
    emitIntField(
        sender,
        key,
        PSTR(S_HVAC_MIN_ON),
        [&]() { return hvac->getMinOnTimeS(); },
        hvac->parameterFlags.MinOnTimeSReadonly);
  }

  if (!hvac->parameterFlags.MinOffTimeSHidden) {
    hvac->generateKey(key, "min_off_s");
    emitIntField(
        sender,
        key,
        PSTR(S_HVAC_MIN_OFF),
        [&]() { return hvac->getMinOffTimeS(); },
        hvac->parameterFlags.MinOffTimeSReadonly);
  }

  if (!hvac->parameterFlags.OutputValueOnErrorHidden &&
      hvac->isOutputControlledInternally()) {
    hvac->generateKey(key, "error_val");
    emitSelectField(
        sender,
        key,
        PSTR(S_HVAC_ERROR_VALUE),
        [&]() {
          selectOptionP(sender,0, PSTR(S_HVAC_OFF), hvac->getOutputValueOnError() == 0);
          selectOptionP(sender,
              100, PSTR(S_HVAC_HEAT), hvac->getOutputValueOnError() == 100);
          selectOptionP(sender,
              -100, PSTR(S_HVAC_COOL), hvac->getOutputValueOnError() == -100);
        },
        hvac->parameterFlags.OutputValueOnErrorReadonly);
  }

  if (!hvac->parameterFlags
           .TemperatureSetpointChangeSwitchesToManualModeHidden) {
    hvac->generateKey(key, "t_chng_keeps");
    emitSwitchField(sender,
                    key,
                    PSTR(S_HVAC_SETPOINT_MANUAL),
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
