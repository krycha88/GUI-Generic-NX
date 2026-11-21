// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <supla/storage/eeprom.h>

#if defined(SUPLA_HLW8012) || defined(SUPLA_CSE7766) || defined(SUPLA_CSE7761) || defined(SUPLA_BL0939) || defined(SUPLA_BL0942) || defined(SUPLA_ADE7953) || defined(SUPLA_INA219)
#define SUPLA_LOCAL_METER_STATE
#include <Arduino.h>
#include <EEPROM.h>
#include <supla/storage/state_storage_interface.h>

class MeterStateEeprom : public Supla::Eeprom {
 public:
  using Eeprom::Eeprom;

  int getWriteIntervalSeconds() const { return writeIntervalSeconds; }

  void restoreEnergy(uint64_t savedEnergy[2], uint64_t total) const {
    savedEnergy[committedSlot] = total;
  }

  void checkEnergyThreshold(const uint64_t savedEnergy[2], uint64_t total,
                            uint64_t unitsPerCentiWh = 1) {
    const uint64_t lastSaved = savedEnergy[committedSlot];
    if (total >= lastSaved && total - lastSaved >= 1000 * unitsPerCentiWh) {
      thresholdReached = true;
    }
  }

  template <class... Fields>
  void writeEnergy(uint64_t savedEnergy[2], uint64_t total,
                   const Fields &...fields) {
    savedEnergy[1 - committedSlot] = total;
    writingEnergy = true;
    const bool written[] = {
        WriteState(reinterpret_cast<const unsigned char *>(&fields),
                   sizeof(fields))...};
    writingEnergy = false;
    for (bool ok : written) {
      if (!ok) failed = true;
    }
  }

 protected:
  void scheduleSave(uint32_t maximum, uint32_t minimum) override {
    requested = true;
    Storage::scheduleSave(maximum, minimum);
  }

  bool saveStateAllowed(uint32_t now) override {
    if (millis() - lastCommit >= kMeterSaveIntervalMs) intervalPassed = true;
    if (!requested && thresholdReached && intervalPassed) {
      thresholdReached = false;
      lastWriteTimestamp = now;
      return true;
    }
    if (!Storage::saveStateAllowed(now)) return false;
    if (requested || !stateStorage) {
      requested = false;
      return true;
    }

    // Only payload changes count here. SimpleState writes its CRC in finalize.
    stateStorage->prepareSaveState();
    mode = Periodic;
    WriteElementsState();
    if (mode == Periodic) mode = hasMeter ? Deferred : Shared;
    stateStorage->finalizeSaveState();
    return false;
  }

  int updateStorage(unsigned offset, const unsigned char *buf, int size) override {
    if (offset + size > EEPROM.length()) {
      failed = true;
      return size;
    }
    if (writingEnergy) hasMeter = true;  // SimpleState skips this call during its size check.
    return Storage::updateStorage(offset, buf, size);
  }

  int writeStorage(unsigned offset, const unsigned char *buf, unsigned size) override {
    if (mode == Periodic && !writingEnergy) mode = Shared;
    return Eeprom::writeStorage(offset, buf, size);
  }

  void commit() override {
    if (!failed && mode != Deferred && dataChanged) {
      failed = !EEPROM.commit();
      dataChanged = failed;
      if (!failed) {
        const uint32_t now = millis();
        if (hasPreviousWrite) writeIntervalSeconds = (now - lastWrite) / 1000;
        lastWrite = now;
        hasPreviousWrite = true;
        if (hasMeter) {
          committedSlot = 1 - committedSlot;
          lastCommit = now;
          intervalPassed = thresholdReached = false;
        }
      }
    }
    if (failed) scheduleSave(5000, 0);
    mode = Shared;
    hasMeter = failed = false;
  }

 private:
  static constexpr uint32_t kMeterSaveIntervalMs = 30UL * 60 * 1000;
  enum { Shared, Periodic, Deferred } mode = Shared;
  // All meters stage into the other slot before the shared EEPROM commit.
  uint8_t committedSlot = 0;
  uint32_t lastCommit = 0;
  uint32_t lastWrite = 0;
  int writeIntervalSeconds = -1;
  bool hasPreviousWrite = false;
  bool intervalPassed = false, thresholdReached = false, requested = false;
  bool writingEnergy = false, hasMeter = false, failed = false;
};
extern MeterStateEeprom eeprom;
#endif
