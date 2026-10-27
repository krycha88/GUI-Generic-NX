// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef ARDUINO_ARCH_AVR
#include "hvac_parameters.h"

#include <stdio.h>
#include <string.h>
#include <supla/network/html/channel_reference_select.h>
#include <supla/channels/channel.h>
#include <supla/control/hvac_base.h>
#include <supla/log_wrapper.h>
#include <supla/network/web_sender.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/tools.h>

using Supla::Html::HvacParameters;


HvacParameters::HvacParameters(Supla::Control::HvacBase* hvac)
    : HtmlElement(HTML_SECTION_FORM), hvac(hvac) {
}

HvacParameters::~HvacParameters() {
}

void HvacParameters::setHvacPtr(Supla::Control::HvacBase* hvac) {
  this->hvac = hvac;
}

void HvacParameters::send(Supla::WebSender* sender) {
  (void)sender;
}  // NOLINT(readability/fn_size)

bool HvacParameters::handleResponse(const char* key, const char* value) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (hvac == nullptr || cfg == nullptr) {
    return false;
  }

  if (newValue == nullptr) {
    newValue = new TSD_SuplaChannelNewValue;
    memset(newValue, 0, sizeof(TSD_SuplaChannelNewValue));
    hvacValue = reinterpret_cast<THVACValue*>(newValue->value);
    hvac->getChannel()->fillRawValue(hvacValue);
  }

  if (config == nullptr) {
    config = new TSD_ChannelConfig;
    memset(config, 0, sizeof(TSD_ChannelConfig));
    config->ChannelNumber = hvac->getChannelNumber();
    config->Func = hvac->getChannel()->getDefaultFunction();
    config->ConfigSize = sizeof(TChannelConfig_HVAC);
    config->ConfigType = SUPLA_CONFIG_TYPE_DEFAULT;
    hvacConfig = reinterpret_cast<TChannelConfig_HVAC*>(&(config->Config));
    hvac->copyFullChannelConfigTo(hvacConfig);
    // anti free will be enabled when checkbox is checked, otherwise
    // form field won't be send, so we disable it here
    // In case of hidden modifier, we copy value from current config in order
    // to keep it
    if (hvac->parameterFlags.AntiFreezeAndOverheatProtectionEnabledHidden) {
      hvacConfig->AntiFreezeAndOverheatProtectionEnabled =
          hvac->isAntiFreezeAndHeatProtectionEnabled();
    } else {
      hvacConfig->AntiFreezeAndOverheatProtectionEnabled = false;
    }

    if (hvac->parameterFlags
            .TemperatureSetpointChangeSwitchesToManualModeHidden) {
      hvacConfig->TemperatureSetpointChangeSwitchesToManualMode =
          hvac->isTemperatureSetpointChangeSwitchesToManualMode();
    } else {
      hvacConfig->TemperatureSetpointChangeSwitchesToManualMode = false;
    }

    if (hvac->parameterFlags.AuxMinMaxSetpointEnabledHidden) {
      hvacConfig->AuxMinMaxSetpointEnabled = hvac->isAuxMinMaxSetpointEnabled();
    } else {
      hvacConfig->AuxMinMaxSetpointEnabled = false;
    }
  }

  if (config == nullptr || newValue == nullptr) {
    SUPLA_LOG_ERROR("Memory allocation failed");
    return false;
  }

  char keyMatch[16] = {};

  // Only explicit, valid local choices edit references. Omitted, protected,
  // keep and malformed fields retain the current canonical reference.
  const char *referenceKeys[] = {
      "t_main", "t_aux", "sensor", "master", "pump", "hocs"};
  const bool protectedFields[] = {
      hvac->parameterFlags.MainThermometerChannelNoHidden ||
          hvac->parameterFlags.MainThermometerChannelNoReadonly,
      hvac->parameterFlags.AuxThermometerChannelNoHidden ||
          hvac->parameterFlags.AuxThermometerChannelNoReadonly,
      hvac->parameterFlags.BinarySensorChannelNoHidden ||
          hvac->parameterFlags.BinarySensorChannelNoReadonly,
      hvac->parameterFlags.MasterThermostatChannelNoHidden ||
          hvac->parameterFlags.MasterThermostatChannelNoReadonly,
      hvac->parameterFlags.PumpSwitchHidden ||
          hvac->parameterFlags.PumpSwitchReadonly,
      hvac->parameterFlags.HeatOrColdSourceSwitchHidden ||
          hvac->parameterFlags.HeatOrColdSourceSwitchReadonly};
  for (uint8_t i = 0; i < 6; ++i) {
    hvac->generateKey(keyMatch, referenceKeys[i]);
    if (strcmp(key, keyMatch) != 0) continue;
    if (protectedFields[i] || strcmp(value, "keep") == 0) return true;
    int number = -1;
    const bool unset = i < 3
        ? parseLocalChannelNumber(value, &number) &&
              number == hvac->getChannelNumber()
        : strcmp(value, "-1") == 0;
    if (!unset) {
      if (!parseLocalChannelNumber(value, &number)) return true;
      auto ch = Supla::Channel::GetByChannelNumber(number);
      if (!ch || number == hvac->getChannelNumber()) return true;
      const auto type = ch->getChannelType();
      if (i < 2) {
        if (type != SUPLA_CHANNELTYPE_THERMOMETER &&
            type != SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR) return true;
      } else if (i == 2) {
        if (type != SUPLA_CHANNELTYPE_BINARYSENSOR) return true;
      } else if (i == 3) {
        auto el = Supla::Element::getElementByChannelNumber(number);
        auto otherHvac = el ? el->getHvacBase() : nullptr;
        if (type != SUPLA_CHANNELTYPE_HVAC || !otherHvac ||
            otherHvac->isMasterThermostatSet()) return true;
      } else if (type != SUPLA_CHANNELTYPE_RELAY ||
          ch->getDefaultFunction() !=
              (i == 4 ? SUPLA_CHANNELFNC_PUMPSWITCH
                      : SUPLA_CHANNELFNC_HEATORCOLDSOURCESWITCH)) {
        return true;
      }
    }
    switch (i) {
      case 0: hvacConfig->MainThermometerChannelNo = number; break;
      case 1: hvacConfig->AuxThermometerChannelNo = number; break;
      case 2: hvacConfig->BinarySensorChannelNo = number; break;
      case 3:
        hvacConfig->MasterThermostatChannelNo = unset ? 0 : number;
        hvacConfig->MasterThermostatIsSet = !unset;
        break;
      case 4:
        hvacConfig->PumpSwitchChannelNo = unset ? 0 : number;
        hvacConfig->PumpSwitchIsSet = !unset;
        break;
      case 5:
        hvacConfig->HeatOrColdSourceSwitchChannelNo = unset ? 0 : number;
        hvacConfig->HeatOrColdSourceSwitchIsSet = !unset;
        break;
    }
    referenceChanges |= 1 << i;
    return true;
  }
  hvac->generateKey(keyMatch, "fnc");

  // channel function
  if (strcmp(key, keyMatch) == 0) {
    int32_t channelFunc = stringToUInt(value);
    config->Func = channelFunc;
    return true;
  }

  hvac->generateKey(keyMatch, "subfnc");
  // channel subfunction
  if (strcmp(key, keyMatch) == 0) {
    int32_t subfunction = stringToUInt(value);
    if (subfunction >= 0 && subfunction <= 2) {
      hvacConfig->Subfunction = subfunction;
    }
    return true;
  }

  hvac->generateKey(keyMatch, "hvac_mode");
  // channel mode
  if (strcmp(key, keyMatch) == 0) {
    int32_t mode = stringToUInt(value);
    hvacValue->Mode = mode;
    return true;
  }

  hvac->generateKey(keyMatch, "t_min");
  // setpoint min temperature
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t tHeat = floatStringToInt(value, 1);
      tHeat *= 10;
      Supla::Channel::setHvacSetpointTemperatureHeat(hvacValue, tHeat);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_max");
  // setpoint max temperature
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t tCool = floatStringToInt(value, 1);
      tCool *= 10;
      Supla::Channel::setHvacSetpointTemperatureCool(hvacValue, tCool);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_aux_type");
  // aux thermometer type
  if (strcmp(key, keyMatch) == 0) {
    int32_t tSecType = stringToUInt(value);
    hvacConfig->AuxThermometerType = tSecType;
    return true;
  }

  hvac->generateKey(keyMatch, "anti_freeze");
  // anti freeze temperature
  if (strcmp(key, keyMatch) == 0) {
    bool antiFreeze = (strcmp(value, "on") == 0);
    hvacConfig->AntiFreezeAndOverheatProtectionEnabled = antiFreeze;
    return true;
  }

  hvac->generateKey(keyMatch, "t_chng_keeps");
  // temperature setpoint change switch to manual mode
  if (strcmp(key, keyMatch) == 0) {
    bool tChangeSwitch = (strcmp(value, "on") == 0);
    hvacConfig->TemperatureSetpointChangeSwitchesToManualMode = tChangeSwitch;
    return true;
  }

  hvac->generateKey(keyMatch, "algorithm");
  // algorithm
  if (strcmp(key, keyMatch) == 0) {
    int32_t algorithm = stringToUInt(value);
    hvacConfig->UsedAlgorithm = algorithm;
    return true;
  }

  hvac->generateKey(keyMatch, "min_on_s");
  // min on time
  if (strcmp(key, keyMatch) == 0) {
    int32_t minOnTimeS = stringToInt(value);
    hvacConfig->MinOnTimeS = minOnTimeS;
    return true;
  }

  hvac->generateKey(keyMatch, "min_off_s");
  // min off time
  if (strcmp(key, keyMatch) == 0) {
    int32_t minOffTimeS = stringToInt(value);
    hvacConfig->MinOffTimeS = minOffTimeS;
    return true;
  }

  hvac->generateKey(keyMatch, "t_freeze");
  // temperature freeze
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures,
          TEMPERATURE_FREEZE_PROTECTION,
          temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_eco");
  // temperature eco
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_ECO, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_comfort");
  // temperature comfort
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_COMFORT, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_boost");
  // temperature boost
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_BOOST, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_heat");
  // temperature heat
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_HEAT_PROTECTION, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_hister");
  // temperature hister
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_HISTERESIS, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_below");
  // temperature below alarm
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_BELOW_ALARM, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_above");
  // temperature above alarm
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_ABOVE_ALARM, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "aux_ctrl");
  // aux min/max setpoint enabled
  if (strcmp(key, keyMatch) == 0) {
    bool auxMinMaxEnabled = (strcmp(value, "on") == 0);
    hvacConfig->AuxMinMaxSetpointEnabled = auxMinMaxEnabled;
    return true;
  }

  hvac->generateKey(keyMatch, "t_aux_min");
  // temperature aux min setpoint
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_AUX_MIN_SETPOINT, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "t_aux_max");
  // temperature aux max setpoint
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      int16_t temperature = floatStringToInt(value, 1);
      temperature *= 10;
      Supla::Control::HvacBase::setTemperatureInStruct(
          &hvacConfig->Temperatures, TEMPERATURE_AUX_MAX_SETPOINT, temperature);
    }
    return true;
  }

  hvac->generateKey(keyMatch, "error_val");
  // output on error value
  if (strcmp(key, keyMatch) == 0) {
    if (strnlen(value, 10) > 0) {
      signed char errorValue = stringToInt(value);
      hvacConfig->OutputValueOnError = errorValue;
    }
    return true;
  }

  return false;
}

void HvacParameters::onProcessingEnd() {
  if (config != nullptr) {
    hvac->handleLocalChannelConfig(config, referenceChanges);
    referenceChanges = 0;

    hvacConfig = nullptr;
    delete config;
    config = nullptr;
  }

  if (newValue != nullptr) {
    hvac->handleNewValueFromServer(newValue);

    delete newValue;
    hvacValue = nullptr;
    newValue = nullptr;
  }
}

#endif  // ARDUINO_ARCH_AVR
