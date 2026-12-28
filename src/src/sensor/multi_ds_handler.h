// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdio>
#include <cstring>
#include <supla/sensor/multi_ds_handler.h>
#include <supla/storage/config_tags.h>
#include <supla/protocol/supla_srpc.h>
#include <supla/time.h>

class NxMultiDsHandler : public Supla::Sensor::MultiDsHandler {
 public:
  NxMultiDsHandler(SuplaDeviceClass *sdc, uint8_t pin, uint8_t offset)
      : MultiDsHandler(sdc, pin), channelOffset(offset), gpio(pin) {
    setChannelNumberOffset(offset);
    next = head;
    head = this;
  }

  static NxMultiDsHandler *pairingHandler() { return head; }
  int getPairingResult() const { return pairingResult; }

  template <typename Visitor>
  static bool forEachPairedSensor(Visitor visit) {
    bool found = false;
    for (auto *bus = head; bus; bus = bus->next) {
      for (auto *sensor : bus->sensors) {
        if (!sensor) continue;
        char rom[24];
        formatRom(rom, sizeof(rom), sensor->getAddress());
        visit(bus->gpio, sensor->getChannel()->getChannelNumber(), rom);
        found = true;
      }
    }
    return found;
  }

  void onLoadConfig(SuplaDeviceClass *) override {
    if (this != head) return;
    auto cfg = Supla::Storage::ConfigInstance();
    if (!cfg) return;
    for (int id = 1; id <= UINT8_MAX; ++id) {
      char key[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
      Supla::Config::generateKey(key, id, Supla::ConfigTag::DsSensorConfig);
      Supla::Sensor::DsSensorConfig stored = {};
      if (!cfg->getBlob(key, reinterpret_cast<char *>(&stored), sizeof(stored))) continue;
      for (auto *bus = head; bus; bus = bus->next) {
        if (stored.channelNumber >= bus->channelOffset &&
            stored.channelNumber < bus->channelOffset + MULTI_DS_MAX_DEVICES_COUNT) {
          bus->addDevice(stored.address, stored.channelNumber, id);
          break;
        }
      }
    }
  }

  void onInit() override {
    dallasTemperature.setOneWire(&oneWire);
    dallasTemperature.begin();
    dallasTemperature.setWaitForConversion(false);
    sdc->addChannelConflictResolver(this);
    if (this != head) return;
    sdc->addFlags(SUPLA_DEVICE_FLAG_CALCFG_SUBDEVICE_PAIRING);
    sdc->addFlags(SUPLA_DEVICE_FLAG_BLOCK_ADDING_CHANNELS_AFTER_DELETION);
    sdc->setSubdevicePairingHandler(head);
  }

  void onRegistered(Supla::Protocol::SuplaSrpc *srpc) override {
    MultiDsHandler::onRegistered(srpc);
    detailsSrpc = srpc;
  }

  bool iterateConnected() override {
    if (!detailsSrpc) return true;
    for (auto *sensor : sensors) {
      if (!sensor || sensor->getDetailsSend()) continue;
      TDS_SubdeviceDetails details = {};
      details.SubDeviceId = sensor->getChannel()->getSubDeviceId();
      snprintf(details.Name, sizeof(details.Name), "DS18B20 GPIO%u",
               static_cast<unsigned>(gpio));
      formatRom(details.SerialNumber, sizeof(details.SerialNumber), sensor->getAddress());
      detailsSrpc->sendSubdeviceDetails(&details);
      sensor->setDetailsSend(true);
      return false;
    }
    return true;
  }

  bool startPairing(Supla::Protocol::SuplaSrpc *srpc,
                    TCalCfg_SubdevicePairingResult *result) override {
    const bool ongoing = pairingResult == SUPLA_CALCFG_PAIRINGRESULT_ONGOING;
    if (result) {
      result->MaximumDurationSec = MUTLI_DS_DEFAULT_PAIRING_DURATION_SEC;
      result->PairingResult = ongoing ? SUPLA_CALCFG_PAIRINGRESULT_ONGOING :
                                       SUPLA_CALCFG_PAIRINGRESULT_PROCEDURE_STARTED;
      if (ongoing) result->ElapsedTimeSec = (millis() - pairingStart) / 1000;
    }
    if (srpc) pairing = srpc;
    if (ongoing) return false;
    pairingResult = SUPLA_CALCFG_PAIRINGRESULT_ONGOING;
    pairingStart = millis();
    lastScan = pairingStart - 1000;
    notifySubdevicePairingStarted(MUTLI_DS_DEFAULT_PAIRING_DURATION_SEC);
    return true;
  }

  void iterateAlways() override {
    if (pairingResult == SUPLA_CALCFG_PAIRINGRESULT_ONGOING && millis() - lastScan >= 1000) {
      const bool firstScan = lastScan == pairingStart - 1000;
      lastScan = millis();
      uint8_t address[8] = {};
      const int status = pairNextSensor(address, firstScan);
      if (status != SUPLA_CALCFG_PAIRINGRESULT_NO_NEW_DEVICE_FOUND ||
          lastScan - pairingStart >= MUTLI_DS_DEFAULT_PAIRING_DURATION_SEC * 1000) {
        finishPairing(status, address);
        if (status == SUPLA_CALCFG_PAIRINGRESULT_SUCCESS)
          sdc->scheduleProtocolsRestart(1500);
      }
    }
    MultiDsHandler::iterateAlways();
  }

  double getTemperature(const uint8_t *address) override {
    const double value = MultiDsHandler::getTemperature(address);
    const int slot = sensorSlot(address);
    if (slot < 0) return value;
    auto &failure = failures[slot];
    if (value != DEVICE_DISCONNECTED_C) {
      failure.count = 0;
      return value;
    }
    if (std::memcmp(failure.address, address, sizeof(failure.address)) != 0) {
      std::memcpy(failure.address, address, sizeof(failure.address));
      failure.count = 0;
    }
    if (failure.count < 3) {
      ++failure.count;
      return TEMPERATURE_NOT_AVAILABLE;
    }
    return value;
  }

 private:
  static NxMultiDsHandler *head;

  static void formatRom(char *out, size_t size, const uint8_t *address, const char *prefix = "") {
    snprintf(out, size, "%s%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X", prefix,
             address[0], address[1], address[2], address[3],
             address[4], address[5], address[6], address[7]);
  }

  static int pairNextSensor(uint8_t *address, bool firstScan) {
    int status = SUPLA_CALCFG_PAIRINGRESULT_NO_NEW_DEVICE_FOUND;
    for (auto *bus = head; bus; bus = bus->next) {
      const int count = bus->refreshSensorsCount();
      if (firstScan) {
        SUPLA_LOG_INFO("MultiDS: pairing bus channel %u, detected devices: %d",
                       static_cast<unsigned>(bus->channelOffset), count);
      }
      for (int i = 0; i < count; ++i) {
        if (!bus->getSensorAddress(address, i) || isPaired(address)) continue;
        if (bus->addDevice(address)) return SUPLA_CALCFG_PAIRINGRESULT_SUCCESS;
        SUPLA_LOG_WARNING("MultiDS: cannot add sensor on bus channel %u",
                          static_cast<unsigned>(bus->channelOffset));
        status = SUPLA_CALCFG_PAIRINGRESULT_RESOURCES_LIMIT_EXCEEDED;
      }
    }
    return status;
  }

  int sensorSlot(const uint8_t *address) const {
    for (int i = 0; i < MULTI_DS_MAX_DEVICES_COUNT; ++i) {
      if (sensors[i] && std::memcmp(sensors[i]->getAddress(), address, 8) == 0)
        return i;
    }
    return -1;
  }

  static bool isPaired(const uint8_t *address) {
    for (auto *bus = head; bus; bus = bus->next) {
      if (bus->sensorSlot(address) >= 0) return true;
    }
    return false;
  }

  void finishPairing(int status, const uint8_t *address) {
    TCalCfg_SubdevicePairingResult result = {};
    result.MaximumDurationSec = MUTLI_DS_DEFAULT_PAIRING_DURATION_SEC;
    result.ElapsedTimeSec = (millis() - pairingStart) / 1000;
    result.PairingResult = status;
    if (status == SUPLA_CALCFG_PAIRINGRESULT_SUCCESS) {
      formatRom(result.Name, sizeof(result.Name), address, "DS ");
      result.NameSize = strlen(result.Name) + 1;
    }
    pairingResult = status;
    notifySubdevicePairingFinished(result);
    if (pairing) {
      pairing->sendPendingCalCfgResult(-1, SUPLA_CALCFG_RESULT_TRUE, -1,
                                      sizeof(result), &result);
      pairing->clearPendingCalCfgResult(-1);
      pairing = nullptr;
    }
  }

  uint8_t channelOffset;
  uint8_t gpio;
  Supla::Protocol::SuplaSrpc *detailsSrpc = nullptr;
  NxMultiDsHandler *next = nullptr;
  Supla::Protocol::SuplaSrpc *pairing = nullptr;
  uint8_t pairingResult = SUPLA_CALCFG_PAIRINGRESULT_NOT_STARTED_NOT_READY;
  uint32_t pairingStart = 0;
  uint32_t lastScan = 0;

  struct Failure {
    uint8_t address[8];
    uint8_t count;
  };
  Failure failures[MULTI_DS_MAX_DEVICES_COUNT] = {};
};
