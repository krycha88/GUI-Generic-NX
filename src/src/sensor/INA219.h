// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_INA219

#include <Adafruit_INA219.h>
#include <math.h>
#include <supla/sensor/one_phase_electricity_meter.h>
#include "../device/meter_state_eeprom.h"
#include <supla/storage/storage.h>

namespace Supla {
namespace Sensor {

class INA219 : public OnePhaseElectricityMeter {
 public:
  INA219(uint8_t address, uint8_t channelNumber, TwoWire *wire = &Wire)
      : sensor(address), wire(wire) {
    getChannel()->setChannelNumber(channelNumber);
    getChannel()->setInitialCaption("INA219 DC");
    setRefreshRate(1);
  }

  void onInit() override {
    ready = sensor.begin(wire);
    lastReadTime = millis();
    setFwdActEnergy(0, forwardEnergy / kUnitsPerCentiWh);
    setRvrActEnergy(0, reverseEnergy / kUnitsPerCentiWh);
    getChannel()->setStateOffline();
    updateChannelValues();
  }

  void readValuesFromDevice() override {
    const uint32_t now = millis();
    if (!ready) {
      ready = sensor.begin(wire);
      hasSample = false;
      getChannel()->setStateOffline();
      return;
    }

    const float voltage = sensor.getBusVoltage_V();
    const bool voltageOk = sensor.success();
    const float amperes = sensor.getCurrent_mA() / 1000.0f;
    if (!voltageOk || !sensor.success() || !isfinite(voltage) ||
        !isfinite(amperes) || voltage < 0) {
      ready = false;
      hasSample = false;
      getChannel()->setStateOffline();
      return;
    }

    const int64_t power = llround(static_cast<double>(voltage) * amperes * 100000);
    const uint32_t elapsed = now - lastSample;
    if (hasSample && elapsed <= 3000) {
      uint64_t &energy = power >= 0 ? forwardEnergy : reverseEnergy;
      energy += static_cast<uint64_t>(power >= 0 ? power : -power) * elapsed;
    }
    lastSample = now;
    hasSample = true;
    setVoltage(0, static_cast<uint16_t>(lroundf(voltage * 100)));
    setCurrent(0, static_cast<uint32_t>(lroundf(fabsf(amperes) * 1000)));
    setPowerActive(0, power);
    setFwdActEnergy(0, forwardEnergy / kUnitsPerCentiWh);
    eeprom.checkEnergyThreshold(savedEnergy, forwardEnergy + reverseEnergy, kUnitsPerCentiWh);
    setRvrActEnergy(0, reverseEnergy / kUnitsPerCentiWh);
    getChannel()->setStateOnline();
  }

  void onSaveState() override {
    eeprom.writeEnergy(savedEnergy, forwardEnergy + reverseEnergy, forwardEnergy, reverseEnergy);
  }

  void onLoadState() override {
    Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&forwardEnergy), sizeof(forwardEnergy));
    Supla::Storage::ReadState(reinterpret_cast<unsigned char *>(&reverseEnergy), sizeof(reverseEnergy));
    eeprom.restoreEnergy(savedEnergy, forwardEnergy + reverseEnergy);
  }

  void resetStorage() override {
    forwardEnergy = reverseEnergy = 0;
    hasSample = false;
    setFwdActEnergy(0, 0);
    setRvrActEnergy(0, 0);
    Supla::Storage::ScheduleSave(1000);
    updateChannelValues();
  }

 private:
  static constexpr uint64_t kUnitsPerCentiWh = 3600000000ULL;
  Adafruit_INA219 sensor;
  TwoWire *wire;
  bool ready = false;
  bool hasSample = false;
  uint32_t lastSample = 0;
  uint64_t forwardEnergy = 0;
  uint64_t reverseEnergy = 0;
  uint64_t savedEnergy[2] = {0, 0};
};

}  // namespace Sensor
}  // namespace Supla

#endif
