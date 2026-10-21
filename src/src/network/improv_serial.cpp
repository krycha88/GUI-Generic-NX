// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "improv_serial.h"

#ifdef SUPLA_IMPROV_SERIAL

#include <SuplaDevice.h>
#include <supla/device/register_device.h>
#include <supla/network/esp_wifi.h>
#include <supla/network/network.h>
#include <supla/network/wifi_scan_result.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <string.h>
#include <supla/log_wrapper.h>
#include "../device/device_config.h"

#ifdef ARDUINO_ARCH_ESP8266
#include "../device/device_utils.h"
#endif

extern Supla::ESPWifi wifi;

namespace DeviceUtils {

namespace {
const uint8_t TypeCurrentState = 0x01;
const uint8_t TypeErrorState = 0x02;
const uint8_t TypeRpc = 0x03;
const uint8_t TypeRpcResponse = 0x04;
const uint8_t CommandWifiSettings = 0x01;
const uint8_t CommandGetCurrentState = 0x02;
const uint8_t CommandGetDeviceInfo = 0x03;
const uint8_t CommandGetWifiNetworks = 0x04;
const uint8_t ErrorInvalidRpc = 0x01;
const uint8_t ErrorUnknownRpc = 0x02;
const uint8_t ErrorUnableToConnect = 0x03;
}  // namespace

void ImprovSerial::begin() {
  enabled = false;
#if defined(ARDUINO_ARCH_ESP8266) || !ARDUINO_USB_CDC_ON_BOOT
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channel.gpio < 0) continue;
    const auto function = getFunctionByType(channel.type);
    if (function.uartOwner == CHANNEL_NONE) continue;
#ifdef ARDUINO_ARCH_ESP8266
    const bool conflict = function.hardwareUart || channel.gpio == 1 || channel.gpio == 3;
#else
    const bool conflict = channel.gpio == RX || channel.gpio == TX;
#endif
    if (conflict) {
      SUPLA_LOG_WARNING("Improv Serial disabled: configured UART sensor uses its port or pins");
      return;
    }
  }
#endif
  enabled = true;
  if (WiFi.status() == WL_CONNECTED) {
    state = Provisioned;
    return;
  }

  char ssid[MAX_SSID_SIZE] = {};
  char password[MAX_WIFI_PASSWORD_SIZE] = {};
  auto *config = Supla::Storage::ConfigInstance();
  if (!config || !config->getWiFiSSID(ssid) || !ssid[0]) {
    state = Authorized;
    return;
  }
  config->getWiFiPassword(password);
  memcpy(connectingSsid, ssid, sizeof(connectingSsid));
  wifi.setSsid(ssid);
  wifi.setPassword(password);
  connectionStarted = true;
  provisioningStartedMs = millis();
  connectStartAtMs = 0;
  state = Provisioning;
}

void ImprovSerial::loop() {
  if (!enabled) return;
  uint32_t now = millis();
  if (rxLength && now - lastByteMs > ReceiveTimeoutMs)
    resetReceiver();

  while (Serial.available()) parseByte(static_cast<uint8_t>(Serial.read()));
  now = millis();

  if (connectStartAtMs && static_cast<int32_t>(now - connectStartAtMs) >= 0) {
    connectStartAtMs = 0;
    startWifiConnection();
  }

  if (wifiNetworksRequested) {
    bool scanFinished = now - wifiScanStartedMs > 10000;
    if (wifiDirectScan) {
      scanFinished = scanFinished || WiFi.scanComplete() != WIFI_SCAN_RUNNING;
    } else {
      auto *scanCache = Supla::WifiScanResultCache::Instance();
      scanFinished = scanFinished || (scanCache && scanCache->hasScan() && scanCache->getTimestampMs() >= wifiScanStartedMs);
    }
    if (scanFinished) {
      wifiNetworksRequested = false;
      sendWifiNetworks();
    }
  }

  if (state != Provisioning)
    return;
  if (updateProvisionedState()) {
    sendSettingsResponse(CommandWifiSettings);
  }
  else if (now - provisioningStartedMs > ConnectTimeoutMs) {
    provisioningStartedMs = 0;
    connectStartAtMs = 0;
    connectingSsid[0] = '\0';
    sendError(ErrorUnableToConnect);
    setState(Authorized);
  }
}

void ImprovSerial::resetReceiver() {
  rxLength = 0;
  expectedLength = 0;
  lastByteMs = 0;
}

void ImprovSerial::parseByte(uint8_t value) {
  static const char Header[] = "IMPROV";
  const uint32_t now = millis();
  if (rxLength < sizeof(Header) - 1 && value != Header[rxLength]) {
    resetReceiver();
    if (value == Header[0]) {
      rxBuffer[0] = value;
      rxLength = 1;
      lastByteMs = now;
    }
    return;
  }
  if (rxLength >= sizeof(rxBuffer)) {
    resetReceiver();
    return;
  }
  rxBuffer[rxLength++] = value;
  lastByteMs = now;
  if (rxLength == 7 && value != 1) {
    resetReceiver();
    return;
  }
  if (rxLength == 9) {
    expectedLength = rxBuffer[8];
    if (expectedLength > MaxPayloadSize) {
      sendError(ErrorInvalidRpc);
      resetReceiver();
    }
    return;
  }
  if (rxLength != 10 + expectedLength)
    return;

  uint8_t checksum = 0;
  for (uint8_t i = 0; i < rxLength - 1; ++i) checksum += rxBuffer[i];
  if (checksum != value) {
    sendError(ErrorInvalidRpc);
  }
  else if (rxBuffer[7] == TypeRpc) {
    handleRpc(rxBuffer + 9, expectedLength);
  }
  resetReceiver();
}

void ImprovSerial::handleRpc(const uint8_t *data, uint8_t size) {
  if (size < 2 || data[1] != size - 2) {
    sendError(ErrorInvalidRpc);
    return;
  }
  switch (data[0]) {
    case CommandWifiSettings:
      applyWifiSettings(data, size);
      break;
    case CommandGetCurrentState: {
      const State previousState = state;
      updateProvisionedState();
      if (state == previousState)
        sendState(state);
      if (state == Provisioned)
        sendSettingsResponse(CommandGetCurrentState);
      break;
    }
    case CommandGetDeviceInfo:
      sendDeviceInfo();
      break;
    case CommandGetWifiNetworks:
      wifiScanStartedMs = millis();
      wifiNetworksRequested = true;
      wifiDirectScan = normalWifiMode;
      if (wifiDirectScan) {
        WiFi.scanDelete();
        WiFi.scanNetworks(true, true);
      } else {
        wifi.startConfigModeScan();
      }
      break;
    default:
      sendError(ErrorUnknownRpc);
      break;
  }
}

void ImprovSerial::applyWifiSettings(const uint8_t *data, uint8_t size) {
  wifiNetworksRequested = false;
  wifiDirectScan = false;
  if (size < 5) {
    sendError(ErrorInvalidRpc);
    return;
  }
  const uint8_t ssidLength = data[2];
  const uint8_t passwordOffset = 3 + ssidLength;
  if (ssidLength == 0 || ssidLength >= MAX_SSID_SIZE || passwordOffset >= size) {
    sendError(ErrorInvalidRpc);
    return;
  }
  const uint8_t passwordLength = data[passwordOffset];
  if (passwordLength >= MAX_WIFI_PASSWORD_SIZE || passwordOffset + 1 + passwordLength != size) {
    sendError(ErrorInvalidRpc);
    return;
  }

  char ssid[MAX_SSID_SIZE] = {};
  char password[MAX_WIFI_PASSWORD_SIZE] = {};
  memcpy(ssid, data + 3, ssidLength);
  memcpy(password, data + passwordOffset + 1, passwordLength);
  auto *config = Supla::Storage::ConfigInstance();
  if (!config || !config->setWiFiSSID(ssid) || !config->setWiFiPassword(password)) {
    sendError(ErrorUnableToConnect);
    return;
  }
  config->commit();
  memcpy(connectingSsid, ssid, sizeof(connectingSsid));
  wifi.setSsid(ssid);
  wifi.setPassword(password);
  connectionStarted = false;
  provisioningStartedMs = millis();
  connectStartAtMs = provisioningStartedMs + ConnectStartDelayMs;
  setState(Provisioning);
}

void ImprovSerial::startWifiConnection() {
  connectionStarted = true;
  Supla::Network::SetNormalMode();
  normalWifiMode = true;
  const bool setupNeeded = Supla::Network::PopSetupNeeded();
  if (setupNeeded) {
    Supla::Network::Setup();
#ifdef ARDUINO_ARCH_ESP8266
    DeviceUtils::setupWiFiStability();
#endif
  }
}

bool ImprovSerial::updateProvisionedState() {
  if (WiFi.status() != WL_CONNECTED)
    return false;
  if (state == Provisioning &&
      (!connectionStarted || strcmp(WiFi.SSID().c_str(), connectingSsid) != 0))
    return false;
  if (state != Provisioned) {
    provisioningStartedMs = 0;
    connectStartAtMs = 0;
    connectingSsid[0] = '\0';
    setState(Provisioned);
  }
  return true;
}

void ImprovSerial::sendWifiNetworks() {
  if (wifiDirectScan) {
    sendDirectWifiNetworks();
    wifiDirectScan = false;
    return;
  }
  auto *scanCache = Supla::WifiScanResultCache::Instance();
  if (scanCache) {
    const uint8_t resultCount = scanCache->getCount();
    for (uint8_t index = 0; index < resultCount; ++index) {
      Supla::WifiScanResult result = {};
      if (!scanCache->getResult(index, &result) || !result.ssid[0])
        continue;
      char rssi[5];
      snprintf(rssi, sizeof(rssi), "%d", result.rssi);
      const char *values[] = {result.ssid, rssi, "YES"};
      sendResponse(CommandGetWifiNetworks, values, 3);
    }
  }
  sendResponse(CommandGetWifiNetworks, nullptr, 0);
}

void ImprovSerial::sendDirectWifiNetworks() {
  const int scanResult = WiFi.scanComplete();
  if (scanResult >= 0) {
    for (int index = 0; index < scanResult; ++index) {
      String ssid = WiFi.SSID(index);
      if (!ssid.length())
        continue;
      char rssi[5];
      snprintf(rssi, sizeof(rssi), "%d", WiFi.RSSI(index));
      const char *values[] = {ssid.c_str(), rssi, "YES"};
      sendResponse(CommandGetWifiNetworks, values, 3);
    }
  }
  WiFi.scanDelete();
  sendResponse(CommandGetWifiNetworks, nullptr, 0);
}

void ImprovSerial::sendState(State value) {
  uint8_t frame[] = {'I', 'M', 'P', 'R', 'O', 'V', 1, TypeCurrentState, 1, value, 0, '\n'};
  for (uint8_t i = 0; i < 10; ++i) frame[10] += frame[i];
  Serial.write(frame, sizeof(frame));
}

void ImprovSerial::sendError(uint8_t value) {
  uint8_t frame[] = {'I', 'M', 'P', 'R', 'O', 'V', 1, TypeErrorState, 1, value, 0, '\n'};
  for (uint8_t i = 0; i < 10; ++i) frame[10] += frame[i];
  Serial.write(frame, sizeof(frame));
}

void ImprovSerial::sendResponse(uint8_t command, const char *const *values, uint8_t valueCount) {
  uint8_t payload[256] = {command, 0, 0};
  uint16_t payloadLength = 2;
  for (uint8_t i = 0; i < valueCount; ++i) {
    const size_t length = strlen(values[i]);
    if (length > 255 || payloadLength + length + 1 >= 255)
      return;
    payload[payloadLength++] = static_cast<uint8_t>(length);
    memcpy(payload + payloadLength, values[i], length);
    payloadLength += length;
  }
  payload[1] = payloadLength - 2;
  uint8_t frame[] = {'I', 'M', 'P', 'R', 'O', 'V', 1, TypeRpcResponse, static_cast<uint8_t>(payloadLength)};
  uint8_t checksum = 0;
  for (uint8_t i = 0; i < sizeof(frame); ++i) checksum += frame[i];
  for (uint8_t i = 0; i < payloadLength; ++i) checksum += payload[i];
  Serial.write(frame, sizeof(frame));
  Serial.write(payload, payloadLength);
  Serial.write(checksum);
  Serial.write('\n');
}

void ImprovSerial::sendSettingsResponse(uint8_t command) {
  IPAddress ip = WiFi.localIP();
  char url[23];
  snprintf(url, sizeof(url), "http://%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  const char *values[] = {url};
  sendResponse(command, values, 1);
}

void ImprovSerial::sendDeviceInfo() {
#ifdef ARDUINO_ARCH_ESP8266
  const char *platform = "ESP8266";
#else
  const char *platform = "ESP32";
#endif
  const char *values[] = {"GUI-Generic", BUILD_VERSION, platform, Supla::RegisterDevice::getName()};
  sendResponse(CommandGetDeviceInfo, values, 4);
}

void ImprovSerial::setState(State value) {
  state = value;
  sendState(value);
}

}  // namespace DeviceUtils

#endif
