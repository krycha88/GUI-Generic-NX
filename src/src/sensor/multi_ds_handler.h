// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstring>
#include <supla/sensor/multi_ds_handler.h>

class NxMultiDsHandler : public Supla::Sensor::MultiDsHandler {
 public:
  using MultiDsHandler::MultiDsHandler;

  double getTemperature(const uint8_t *address) override {
    const double value = MultiDsHandler::getTemperature(address);
    for (uint8_t i = 0; i < MULTI_DS_MAX_DEVICES_COUNT; ++i) {
      if (!sensors[i] || std::memcmp(sensors[i]->getAddress(), address, 8) != 0)
        continue;

      auto &failure = failures[i];
      if (value != DEVICE_DISCONNECTED_C) {
        failure.count = 0;
        break;
      }
      if (std::memcmp(failure.address, address, sizeof(failure.address)) != 0) {
        std::memcpy(failure.address, address, sizeof(failure.address));
        failure.count = 0;
      }
      if (failure.count < 3) {
        ++failure.count;
        return TEMPERATURE_NOT_AVAILABLE;
      }
      break;
    }
    return value;
  }

 private:
  struct Failure {
    uint8_t address[8];
    uint8_t count;
  };
  Failure failures[MULTI_DS_MAX_DEVICES_COUNT] = {};
};
