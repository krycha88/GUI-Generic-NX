#include "improv_serial.h"

#ifdef SUPLA_IMPROV_SERIAL

#include <SuplaDevice.h>
#include <supla/device/register_device.h>
#include <supla/network/esp_wifi.h>
#include <supla/network/network.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <string.h>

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
const uint8_t ErrorInvalidRpc = 0x01;
const uint8_t ErrorUnknownRpc = 0x02;
const uint8_t ErrorUnableToConnect = 0x03;
}

void ImprovSerial::begin() {
  state = WiFi.status() == WL_CONNECTED ? Provisioned : Authorized;
}

void ImprovSerial::loop() {
  const uint32_t now = millis();
  if (rxLength && now - lastByteMs > ReceiveTimeoutMs) resetReceiver();

  while (Serial.available()) parseByte(static_cast<uint8_t>(Serial.read()));

  if (state != Provisioning) return;
  if (WiFi.status() == WL_CONNECTED) {
    provisioningStartedMs = 0;
    setState(Provisioned);
    sendResponse(CommandWifiSettings, nullptr, 0);
  } else if (now - provisioningStartedMs > ConnectTimeoutMs) {
    provisioningStartedMs = 0;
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
  if (rxLength != 10 + expectedLength) return;

  uint8_t checksum = 0;
  for (uint8_t i = 0; i < rxLength - 1; ++i) checksum += rxBuffer[i];
  if (checksum != value) {
    sendError(ErrorInvalidRpc);
  } else if (rxBuffer[7] == TypeRpc) {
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
    case CommandGetCurrentState:
      sendState(state);
      if (state == Provisioned) sendResponse(CommandGetCurrentState, nullptr, 0);
      break;
    case CommandGetDeviceInfo:
      sendDeviceInfo();
      break;
    default:
      sendError(ErrorUnknownRpc);
      break;
  }
}

void ImprovSerial::applyWifiSettings(const uint8_t *data, uint8_t size) {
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
  wifi.setSsid(ssid);
  wifi.setPassword(password);
  Supla::Network::SetNormalMode();
  wifi.setup();
  provisioningStartedMs = millis();
  setState(Provisioning);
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
    if (length > 255 || payloadLength + length + 1 >= 255) return;
    payload[payloadLength++] = static_cast<uint8_t>(length);
    memcpy(payload + payloadLength, values[i], length);
    payloadLength += length;
  }
  payload[1] = payloadLength - 2;
  payload[payloadLength++] = 0;  // Improv RPC checksum is omitted for Serial.
  uint8_t frame[] = {'I', 'M', 'P', 'R', 'O', 'V', 1, TypeRpcResponse,
                     static_cast<uint8_t>(payloadLength)};
  uint8_t checksum = 0;
  for (uint8_t i = 0; i < sizeof(frame); ++i) checksum += frame[i];
  for (uint8_t i = 0; i < payloadLength; ++i) checksum += payload[i];
  Serial.write(frame, sizeof(frame));
  Serial.write(payload, payloadLength);
  Serial.write(checksum);
  Serial.write('\n');
}

void ImprovSerial::sendDeviceInfo() {
#ifdef ARDUINO_ARCH_ESP8266
  const char *platform = "ESP8266";
#else
  const char *platform = "ESP32";
#endif
  const char *values[] = {"SuplaDeviceGUI", BUILD_VERSION, platform,
                          Supla::RegisterDevice::getName()};
  sendResponse(CommandGetDeviceInfo, values, 4);
}

void ImprovSerial::setState(State value) {
  state = value;
  sendState(value);
}

}  // namespace DeviceUtils

#endif
