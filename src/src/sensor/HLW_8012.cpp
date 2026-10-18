// SPDX-FileCopyrightText: krycha88
// SPDX-License-Identifier: GPL-2.0-or-later

#include "../network/flash_web.h"
/*
  Copyright (C) krycha88

  This program is free software; you can redistribute it and/or
  modify it under the terms of the GNU General Public License
  as published by the Free Software Foundation; either version 2
  of the License, or (at your option) any later version.
  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.
  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/
#ifdef SUPLA_HLW8012

#include "HLW_8012.h"
#include "../html/web_message.h"
#include <supla/log_wrapper.h>

namespace Supla {
namespace Sensor {

HLW_8012::HLW_8012(int8_t pinCF, int8_t pinCF1, int8_t pinSEL, bool useInterrupts)
    : CustomHtmlElement("/calibrate", HTML_SECTION_BUTTON_AFTER),
      pinCF(pinCF),
      pinCF1(pinCF1),
      pinSEL(pinSEL),
      useInterrupts(useInterrupts),
      currentMultiplier(18388),
      voltageMultiplier(247704),
      powerMultiplier(2586583),
      currentWhen(LOW) {
  sensor = new HLW8012();
}

void HLW_8012::onInit() {
  extChannel.setFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);

  sensor->begin(pinCF, pinCF1, pinSEL, currentWhen, useInterrupts);
  sensor->setCurrentMultiplier(currentMultiplier);
  sensor->setVoltageMultiplier(voltageMultiplier);
  sensor->setPowerMultiplier(powerMultiplier);

  attachInterrupt(pinCF, hjl01_cf_interrupt, FALLING);
  attachInterrupt(pinCF1, hjl01_cf1_interrupt, FALLING);

  readValuesFromDevice();
  updateChannelValues();
}

void HLW_8012::readValuesFromDevice() {
  bool currentChanelRelay = false;

  for (auto element = Supla::Element::begin(); element != nullptr; element = element->next()) {
    if (element->getChannel()) {
      auto channel = element->getChannel();

      if (channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY) {
        if (channel->getValueBool())
          currentChanelRelay = true;
      }
    }
  }

  const float measuredEnergy = sensor->getEnergy();
  if (currentChanelRelay) {
    energy = _energy + (measuredEnergy / 36);
  }

  bool valid;
  float _reactive = 0;
  float _pf = 0;

  float _current = sensor->getCurrent(valid);
  setCurrent(0, valid ? _current * 1000 : 0);

  float _voltage = sensor->getVoltage(valid);
  setVoltage(0, valid ? _voltage * 100 : 0);

  float _active = sensor->getActivePower(valid);
  setPowerActive(0, valid ? _active * 100000 : 0);

  float _apparent = _voltage * _current;
  if (_apparent > _active) {
    _reactive = sqrt(_apparent * _apparent - _active * _active);
  }

  if (_active > _apparent) {
    _pf = 1;
  }
  else if (_apparent == 0) {
    _pf = 0;
  }
  else {
    _pf = _active / _apparent;
  }

  setPowerFactor(0, _pf * 1000);
  setFwdActEnergy(0, energy);
  setPowerApparent(0, _apparent * 100000);
  setPowerReactive(0, _reactive * 100000);
}

void HLW_8012::onSaveState() {
  Supla::Storage::WriteState((unsigned char *)&energy, sizeof(energy));

  double tempValue = static_cast<double>(currentMultiplier);
  Supla::Storage::WriteState((unsigned char *)&tempValue, sizeof(tempValue));

  tempValue = static_cast<double>(voltageMultiplier);
  Supla::Storage::WriteState((unsigned char *)&tempValue, sizeof(tempValue));

  tempValue = static_cast<double>(powerMultiplier);
  Supla::Storage::WriteState((unsigned char *)&tempValue, sizeof(tempValue));

  Supla::Storage::WriteState((unsigned char *)&currentWhen, sizeof(currentWhen));
}

void HLW_8012::onLoadState() {
  if (Supla::Storage::ReadState((unsigned char *)&energy, sizeof(energy))) {
    setCounter(energy);
  }

  double tempValue;
  Supla::Storage::ReadState((unsigned char *)&tempValue, sizeof(tempValue));
  currentMultiplier = static_cast<float>(tempValue);

  Supla::Storage::ReadState((unsigned char *)&tempValue, sizeof(tempValue));
  voltageMultiplier = static_cast<float>(tempValue);

  Supla::Storage::ReadState((unsigned char *)&tempValue, sizeof(tempValue));
  powerMultiplier = static_cast<float>(tempValue);

  Supla::Storage::ReadState((unsigned char *)&currentWhen, sizeof(currentWhen));
}

float HLW_8012::getCurrentMultiplier() {
  return currentMultiplier;
}

float HLW_8012::getVoltageMultiplier() {
  return voltageMultiplier;
}

float HLW_8012::getPowerMultiplier() {
  return powerMultiplier;
}

bool HLW_8012::getMode() {
  return currentWhen;
}

_supla_int64_t HLW_8012::getCounter() {
  return energy;
}

void HLW_8012::setCurrentMultiplier(float value) {
  currentMultiplier = value;
  sensor->setCurrentMultiplier(value);
}

void HLW_8012::setVoltageMultiplier(float value) {
  voltageMultiplier = value;
  sensor->setVoltageMultiplier(value);
}

void HLW_8012::setPowerMultiplier(float value) {
  powerMultiplier = value;
  sensor->setPowerMultiplier(value);
}

void HLW_8012::setMode(bool value) {
  currentWhen = value;
  sensor->setMode((hlw8012_mode_t)value);
}

void HLW_8012::setCounter(_supla_int64_t newEnergy) {
  _energy = newEnergy;  // ------- energy value read from memory at startup
  energy = newEnergy;
  setFwdActEnergy(0, newEnergy);
  Supla::Storage::ScheduleSave(1000);
}

int HLW_8012::handleCalcfgFromServer(TSD_DeviceCalCfgRequest *request) {
  if (request && request->Command == SUPLA_CALCFG_CMD_RESET_COUNTERS) {
    setCounter(0);
    return SUPLA_CALCFG_RESULT_DONE;
  }
  return SUPLA_CALCFG_RESULT_NOT_SUPPORTED;
}

// When using interrupts we have to call the library entry point
// whenever an interrupt is triggered
void IRAM_ATTR HLW_8012::hjl01_cf1_interrupt() {
  sensor->cf1_interrupt();
}

void IRAM_ATTR HLW_8012::hjl01_cf_interrupt() {
  sensor->cf_interrupt();
}

bool HLW_8012::calibrate(float calibPower, float calibVoltage) {
  sensor->resetMultipliers();

  bool valid = false;
  float activePower = 0;
  float voltage = 0;
  float current = 0;

  // krótkie okno stabilizacji
  unsigned long start = millis();
  while (millis() - start < 2000) {
    delay(10);
    yield();
  }

  // kilka prób
  for (uint8_t i = 0; i < 10; i++) {
    activePower = sensor->getActivePower(valid);
    voltage = sensor->getVoltage(valid);
    current = sensor->getCurrent(valid);

    if (valid && activePower > 0 && voltage > 0)
      break;

    delay(50);
    yield();
  }

  if (!valid) {
    SUPLA_LOG_ERROR("[HLW] Calibration failed - invalid readings");
    return false;
  }

  SUPLA_LOG_INFO("[HLW] Active Power (W): %.2f", activePower);
  SUPLA_LOG_INFO("[HLW] Voltage (V): %.2f", voltage);
  SUPLA_LOG_INFO("[HLW] Current (A): %.2f", current);

  // ustawienie referencji
  if (calibPower > 0)
    sensor->expectedActivePower(calibPower);

  if (calibVoltage > 0)
    sensor->expectedVoltage(calibVoltage);

  if (calibPower > 0 && calibVoltage > 0 && current > 0)
    sensor->setCurrentMultiplier(sensor->getCurrentMultiplier() * (calibPower / calibVoltage) / current);

  // stabilizacja
  start = millis();
  while (millis() - start < 1000) {
    delay(10);
    yield();
  }

  currentMultiplier = sensor->getCurrentMultiplier();
  voltageMultiplier = sensor->getVoltageMultiplier();
  powerMultiplier = sensor->getPowerMultiplier();

  SUPLA_LOG_INFO("[HLW] New multipliers:");
  SUPLA_LOG_INFO("Current: %.2f", currentMultiplier);
  SUPLA_LOG_INFO("Voltage: %.2f", voltageMultiplier);
  SUPLA_LOG_INFO("Power  : %.2f", powerMultiplier);

  Supla::Storage::ScheduleSave(1000);

  return true;
}

void HLW_8012::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type=\"button\" class=\"btn btn-primary\" onclick=\"location.href='/calibrate';\">"
      "CALIBRATE ENERGY"
      "</button>"));
}

void HLW_8012::sendCustom(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>HLW8012 / BL0937 calibration</h3>"));

  Supla::sendFlash(sender, PSTR("<p>Connect stable load (e.g. 60W / 100W / 1000W) before calibration</p>"));

  // ===== CURRENT VALUES =====

  char buf[32];

  Supla::sendFlash(sender, PSTR("<p style=\"margin:12px 0;\"><small>"));

  Supla::sendFlash(sender, PSTR("Current: "));
  dtostrf(currentMultiplier, 1, 0, buf);
  sender->send(buf);

  Supla::sendFlash(sender, PSTR(" | Voltage: "));
  dtostrf(voltageMultiplier, 1, 0, buf);
  sender->send(buf);

  Supla::sendFlash(sender, PSTR(" | Power: "));
  dtostrf(powerMultiplier, 1, 0, buf);
  sender->send(buf);

  Supla::sendFlash(sender, PSTR("</small></p>"));

  // ===== FORM =====

  Supla::sendFlash(sender, PSTR("<form method='POST' action='/calibrate'>"));

  // POWER
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
  const char pKey[] = "hlw_power";
  sender->sendLabelFor(pKey, "Reference power (W)");
  Supla::sendFlash(sender, PSTR("<input type='number' min='1' "));
  sender->sendNameAndId(pKey);
  Supla::sendFlash(sender, PSTR(" required>"));
  Supla::sendFlash(sender, PSTR("</div>"));

  // VOLTAGE
  Supla::sendFlash(sender, PSTR("<div class=\"form-field\">"));
  const char vKey[] = "hlw_voltage";
  sender->sendLabelFor(vKey, "Reference voltage (V)");
  Supla::sendFlash(sender, PSTR("<input type='number' min='100' "));
  sender->sendNameAndId(vKey);
  Supla::sendFlash(sender, PSTR(" value='230' required>"));
  Supla::sendFlash(sender, PSTR("</div>"));

  Supla::sendFlash(sender, PSTR("<button type='submit' name='hlw_apply' value='1' "
      "class='btn btn-primary'>"
      "Calibrate"
      "</button>"));

  Supla::sendFlash(sender, PSTR("</form>"));
  Supla::sendFlash(sender, PSTR("</div>"));
}

bool HLW_8012::handleResponse(const char *key, const char *value) {
  static float power = 0;
  static float voltage = 0;

  if (!strcmp(key, "hlw_power")) {
    power = atof(value);

    if (power > 0)
      WebMessage::info("Reference power set");

    return true;
  }

  if (!strcmp(key, "hlw_voltage")) {
    voltage = atof(value);

    if (voltage > 0)
      WebMessage::info("Reference voltage set");

    return true;
  }

  if (!strcmp(key, "hlw_apply")) {
    if (power <= 0 || voltage <= 0) {
      WebMessage::error("Invalid calibration values");
      return true;
    }

    WebMessage::info("Starting calibration...");

    if (!calibrate(power, voltage)) {
      WebMessage::error("Calibration failed");
    }
    else {
      WebMessage::success("Calibration completed");
    }

    return true;
  }

  return false;
}

HLW8012 *HLW_8012::sensor = nullptr;
};  // namespace Sensor
};  // namespace Supla
#endif
