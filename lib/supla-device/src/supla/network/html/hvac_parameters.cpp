// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef ARDUINO_ARCH_AVR
#include "hvac_parameters.h"

#include <stdio.h>
#include <string.h>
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

  hvac->generateKey(keyMatch, "master");
  // master thermostat
  if (strcmp(key, keyMatch) == 0) {
    int32_t masterId = stringToInt(value);
    if (masterId >= 0 && masterId <= 255) {
      hvacConfig->MasterThermostatChannelNo = masterId;
      hvacConfig->MasterThermostatIsSet = 1;
    } else {
      hvacConfig->MasterThermostatChannelNo = 0;
      hvacConfig->MasterThermostatIsSet = 0;
    }
    return true;
  }

  hvac->generateKey(keyMatch, "pump");
  if (strcmp(key, keyMatch) == 0) {
    int32_t pumpId = stringToInt(value);
    if (pumpId >= 0 && pumpId <= 255) {
      hvacConfig->PumpSwitchChannelNo = pumpId;
      hvacConfig->PumpSwitchIsSet = 1;
    } else {
      hvacConfig->PumpSwitchChannelNo = 0;
      hvacConfig->PumpSwitchIsSet = 0;
    }
    return true;
  }

  hvac->generateKey(keyMatch, "hocs");
  if (strcmp(key, keyMatch) == 0) {
    int32_t hocsId = stringToInt(value);
    if (hocsId >= 0 && hocsId <= 255) {
      hvacConfig->HeatOrColdSourceSwitchChannelNo = hocsId;
      hvacConfig->HeatOrColdSourceSwitchIsSet = 1;
    } else {
      hvacConfig->HeatOrColdSourceSwitchChannelNo = 0;
      hvacConfig->HeatOrColdSourceSwitchIsSet = 0;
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

  hvac->generateKey(keyMatch, "t_main");
  // main thermometer
  if (strcmp(key, keyMatch) == 0) {
    int32_t tMain = stringToUInt(value);
    hvacConfig->MainThermometerChannelNo = tMain;
    return true;
  }

  hvac->generateKey(keyMatch, "t_aux");
  // aux thermometer
  if (strcmp(key, keyMatch) == 0) {
    int32_t tAux = stringToUInt(value);
    hvacConfig->AuxThermometerChannelNo = tAux;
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

  hvac->generateKey(keyMatch, "sensor");
  // sensor
  if (strcmp(key, keyMatch) == 0) {
    int32_t sensor = stringToUInt(value);
    hvacConfig->BinarySensorChannelNo = sensor;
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
    hvac->handleChannelConfig(config, true);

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
