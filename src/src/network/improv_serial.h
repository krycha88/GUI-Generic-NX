// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// https://github.com/esphome/esphome/blob/dev/esphome/components/improv_serial/improv_serial_component.cpp
#ifdef SUPLA_IMPROV_SERIAL

#include <Arduino.h>

namespace DeviceUtils {

class ImprovSerial {
 public:
  void begin();
  void loop();

 private:
  static const uint8_t MaxPayloadSize = 100;
  static const uint8_t MaxSsidSize = 33;
  static const uint32_t ReceiveTimeoutMs = 100;
  static const uint32_t ConnectTimeoutMs = 60000;
  static const uint32_t ConnectStartDelayMs = 500;

  enum State : uint8_t {
    Authorized = 0x02,
    Provisioning = 0x03,
    Provisioned = 0x04,
  };

  uint8_t rxBuffer[9 + MaxPayloadSize + 1] = {};
  uint8_t rxLength = 0;
  uint8_t expectedLength = 0;
  uint32_t lastByteMs = 0;
  uint32_t provisioningStartedMs = 0;
  uint32_t connectStartAtMs = 0;
  uint32_t wifiScanStartedMs = 0;
  bool wifiNetworksRequested = false;
  bool wifiDirectScan = false;
  bool normalWifiMode = false;
  bool connectionStarted = false;
  bool enabled = false;
  char connectingSsid[MaxSsidSize] = {};
  State state = Authorized;

  void resetReceiver();
  void parseByte(uint8_t value);
  void handleRpc(const uint8_t *data, uint8_t size);
  void applyWifiSettings(const uint8_t *data, uint8_t size);
  void startWifiConnection();
  bool updateProvisionedState();
  void sendWifiNetworks();
  void sendDirectWifiNetworks();
  void sendState(State value);
  void sendError(uint8_t value);
  void sendResponse(uint8_t command, const char *const *values, uint8_t valueCount);
  void sendSettingsResponse(uint8_t command);
  void sendDeviceInfo();
  void setState(State value);
};

}  // namespace DeviceUtils

#endif
