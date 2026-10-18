// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef SUPLA_GUI_ZIGBEE_SUBDEVICE_H
#define SUPLA_GUI_ZIGBEE_SUBDEVICE_H

#ifdef SUPLA_ZIGBEE

#include <Arduino.h>
#include <stdio.h>
#include <supla/element.h>
#include <supla/protocol/supla_srpc.h>
#include <supla/storage/config.h>
#include <supla/storage/config_tags.h>
#include <supla/storage/storage.h>

constexpr uint8_t ZIGBEE_SUBDEVICE_ID = 255;

inline bool isZigbeeSubdeviceIdAvailable() {
  auto *config = Supla::Storage::ConfigInstance();
  if (!config) return false;
  char key[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
  Supla::Config::generateKey(key, ZIGBEE_SUBDEVICE_ID,
                            Supla::ConfigTag::DsSensorConfig);
  return config->getBlobSize(key) <= 0;
}

class ZigbeeSubdevice : public Supla::Element {
 public:
  void onRegistered(Supla::Protocol::SuplaSrpc *protocol) override {
    srpc = protocol;
    pending = true;
    registeredTime = millis();
  }

  bool iterateConnected() override {
    if (!srpc || !pending || !srpc->isRegisteredAndReady() ||
        static_cast<uint32_t>(millis() - registeredTime) < 6000) {
      return true;
    }

    TDS_SubdeviceDetails details = {};
    details.SubDeviceId = ZIGBEE_SUBDEVICE_ID;
    snprintf(details.Name, sizeof(details.Name), "%s", "Zigbee");
    srpc->sendSubdeviceDetails(&details);
    pending = false;
    return false;
  }

 private:
  Supla::Protocol::SuplaSrpc *srpc = nullptr;
  uint32_t registeredTime = 0;
  bool pending = false;
};

#endif
#endif
