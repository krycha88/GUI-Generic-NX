// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef ARDUINO_ARCH_AVR
#include "wifi_parameters.h"

#include <stdio.h>
#include <string.h>

#include <supla/network/network.h>
#include <supla/network/netif_wifi.h>
#include <supla/network/web_sender.h>
#include <supla/network/web_server.h>
#include <supla/network/wifi_scan_result.h>
#include <supla/storage/config_tags.h>
#include <supla/storage/storage.h>
#include <supla/time.h>
#include <supla/tools.h>

namespace Supla {

namespace Html {

namespace {

void formatWifiScanMessage(char *message,
                           size_t messageSize,
                           const char *ssid,
                           bool includeSsid,
                           WifiScanLookupStatus status,
                           const WifiScanResult &result) {
  if (message == nullptr || messageSize == 0) {
    return;
  }
  message[0] = '\0';

  switch (status) {
    case WifiScanLookupStatus::Found: {
      if (includeSsid) {
        SUPLA_WEB_SNPRINTF(message,
                 messageSize,
                 "Wi-Fi: \"%s\" found, RSSI %d dBm, quality %d%%",
                 ssid,
                 static_cast<int>(result.rssi),
                 Supla::rssiToSignalStrength(result.rssi));
      } else {
        SUPLA_WEB_SNPRINTF(message,
                 messageSize,
                 "Found in Wi-Fi scan: RSSI %d dBm, quality %d%%",
                 static_cast<int>(result.rssi),
                 Supla::rssiToSignalStrength(result.rssi));
      }
      break;
    }
    case WifiScanLookupStatus::NotFound: {
      if (includeSsid) {
        SUPLA_WEB_SNPRINTF(message,
                 messageSize,
                 "Wi-Fi: \"%s\" was not found in the latest scan",
                 ssid);
      } else {
        SUPLA_WEB_SNPRINTF(
            message,
            messageSize,
            "Warning: this network was not found in the latest Wi-Fi scan");
      }
      break;
    }
    case WifiScanLookupStatus::Stale: {
      SUPLA_WEB_SNPRINTF(
          message, messageSize, "Wi-Fi scan result is no longer fresh");
      break;
    }
    case WifiScanLookupStatus::NotAvailable:
    default: {
      SUPLA_WEB_SNPRINTF(
          message, messageSize, "Wi-Fi scan result is not available yet");
      break;
    }
  }
}


}  // namespace

WifiParameters::WifiParameters()
    : HtmlElement(HTML_SECTION_NETWORK),
      netifParameters(Supla::ConfigTag::WifiNetifCfgTag, "wifi") {
}

WifiParameters::~WifiParameters() {
}

void WifiParameters::send(Supla::WebSender* sender) {
  (void)sender;
}

bool WifiParameters::handleResponse(const char* key, const char* value) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    return netifParameters.handleResponse(key, value);
  }
  if (strcmp(key, "sid") == 0) {
    wifiSettingsSeen = true;
    cfg->setWiFiSSID(value);
    return true;
  } else if (strcmp(key, "wpw") == 0) {
    wifiSettingsSeen = true;
    if (strlen(value) > 0) {
      cfg->setWiFiPassword(value);
    }
    return true;
  } else if (strcmp(key, "wifi_en") == 0) {
    wifiSettingsSeen = true;
    checkboxFound = true;
    uint8_t wifiDisVale = (strncmp(value, "on", 3) == 0 ? 0 : 1);
    cfg->setUInt8(Supla::WifiDisableTag, wifiDisVale);
    return true;
  }

  bool handled = netifParameters.handleResponse(key, value);
  if (handled) {
    wifiSettingsSeen = true;
  }
  return handled;
}

void WifiParameters::onProcessingEnd() {
  if (!checkboxFound && Supla::Network::GetNetIntfCount() > 1) {
    // checkbox doesn't send value when it is not checked, so on processing end
    // we check if it was found earlier, and if not, then we process it as "off"
    handleResponse("wifi_en", "off");
  }
  if (wifiSettingsSeen) {
    logWifiScanResult();
  }
  wifiSettingsSeen = false;
  checkboxFound = false;
  netifParameters.onProcessingEnd();
}

void WifiParameters::logWifiScanResult() {
  auto server = Supla::WebServer::Instance();
  auto cfg = Supla::Storage::ConfigInstance();
  if (server == nullptr || cfg == nullptr) {
    return;
  }

  char ssid[MAX_SSID_SIZE] = {};
  if (!cfg->getWiFiSSID(ssid) || ssid[0] == '\0') {
    return;
  }

  // FNV-1a over the SSID, without formatting or retaining the log text.
  uint32_t ssidHash = 2166136261u;
  for (const char *ptr = ssid; *ptr; ++ptr) {
    ssidHash ^= static_cast<uint8_t>(*ptr);
    ssidHash *= 16777619u;
  }
  WifiScanResult result = {};
  auto status = WifiScanResultCache::Instance()->lookup(
      ssid, &result, millis(), WifiScanDefaultMaxAgeMs);
  const int8_t rssi = status == WifiScanLookupStatus::Found ? result.rssi : 0;
  if (lastWifiScanLogValid && lastWifiScanSsidHash == ssidHash &&
      lastWifiScanStatus == static_cast<uint8_t>(status) &&
      lastWifiScanRssi == rssi) {
    return;
  }

  char message[128] = {};
  formatWifiScanMessage(message, sizeof(message), ssid, true, status, result);
  if (message[0] == '\0') {
    return;
  }
  lastWifiScanSsidHash = ssidHash;
  lastWifiScanStatus = static_cast<uint8_t>(status);
  lastWifiScanRssi = rssi;
  lastWifiScanLogValid = true;
  server->addLastStateLog(message);
}

};  // namespace Html
};  // namespace Supla

#endif  // ARDUINO_ARCH_AVR
