// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#ifdef SUPLA_SETTINGS_PAGES
#include "../network/flash_web.h"
#include <supla/network/network.h>
#include <supla/network/netif_wifi.h>
#include <supla/network/wifi_scan_result.h>
#include <supla/storage/storage.h>
#include <supla/tools.h>
#include <supla/time.h>
#include <stdio.h>
#include <string.h>

namespace Supla {
namespace Html {
namespace {
const char kWifiScanScriptBegin[] SUPLA_WEB_PROGMEM =
"<script>"
"var wifiScanHints=Object.create(null);"
"var wifiScanHintClasses=Object.create(null);";

const char kWifiScanScriptEnd[] SUPLA_WEB_PROGMEM =
";function wifiSsidChanged(){"
"var e=document.getElementById('sid');"
"var h=document.getElementById('wifi_scan_hint');"
"if(e==null||h==null){return;}"
"if(e.value==''){h.textContent='';h.className='hint';return;}"
"if(wifiScanFresh){"
"if(wifiScanHints[e.value]){"
"h.textContent=wifiScanHints[e.value];"
"h.className=wifiScanHintClasses[e.value]||'hint';"
"}else{"
"h.textContent="
"'Warning: this network was not found in the latest Wi-Fi scan';"
"h.className='hint warn';"
"}"
"}else{"
"h.textContent='Wi-Fi scan result is not available yet';"
"h.className='hint';"
"}}"
"</script>";

constexpr char WifiSsidListId[] = "wifi_ssid_list";
constexpr char WifiSsidHintId[] = "wifi_scan_hint";
constexpr char WifiSsidChanged[] = "wifiSsidChanged()";

bool hasFreshWifiScanResults() {
  auto cache = WifiScanResultCache::Instance();
  return cache != nullptr &&
         cache->hasScan() &&
         cache->getCount() > 0 &&
         millis() - cache->getTimestampMs() <= WifiScanDefaultMaxAgeMs;
}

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

const char *wifiScanHintClass(const char *ssid) {
  WifiScanResult result = {};
  auto status = WifiScanResultCache::Instance()->lookup(
      ssid, &result, millis(), WifiScanDefaultMaxAgeMs);

  if (status == WifiScanLookupStatus::NotFound) {
    return "hint warn";
  }

  if (status != WifiScanLookupStatus::Found) {
    return "hint";
  }

  int quality = Supla::rssiToSignalStrength(result.rssi);
  if (quality <= 20) {
    return "hint error";
  }
  if (quality <= 35) {
    return "hint warn";
  }
  return "hint";
}

void sendJsString(Supla::WebSender *sender, const char *text) {
  Supla::sendFlash(sender, PSTR("'"));
  if (text != nullptr) {
    for (const char *ptr = text; *ptr != '\0'; ptr++) {
      switch (*ptr) {
        case '\\':
          Supla::sendFlash(sender, PSTR("\\\\"));
          break;
        case '\'':
          Supla::sendFlash(sender, PSTR("\\'"));
          break;
        case '\n':
          Supla::sendFlash(sender, PSTR("\\n"));
          break;
        case '\r':
          Supla::sendFlash(sender, PSTR("\\r"));
          break;
        case '<':
          Supla::sendFlash(sender, PSTR("\\x3C"));
          break;
        case '>':
          Supla::sendFlash(sender, PSTR("\\x3E"));
          break;
        case '&':
          Supla::sendFlash(sender, PSTR("\\x26"));
          break;
        default:
          sender->send(ptr, 1);
          break;
      }
    }
  }
  Supla::sendFlash(sender, PSTR("'"));
}

void sendWifiScanHint(Supla::WebSender *sender, const char *ssid) {
  auto hint = sender->tag("div");
  hint.attr("class", wifiScanHintClass(ssid));
  hint.attr("id", WifiSsidHintId);
  hint.body([&]() {
    if (ssid != nullptr && ssid[0] != '\0') {
      char message[96] = {};
      WifiScanResult result = {};
      auto status = WifiScanResultCache::Instance()->lookup(
          ssid, &result, millis(), WifiScanDefaultMaxAgeMs);
      formatWifiScanMessage(message, sizeof(message), ssid, false, status,
                            result);
      sender->sendSafe(message);
    }
  });
}

void sendWifiSsidDatalist(Supla::WebSender *sender) {
  if (!hasFreshWifiScanResults()) {
    return;
  }

  auto cache = WifiScanResultCache::Instance();
  auto datalist = sender->tag("datalist");
  datalist.attr("id", WifiSsidListId);
  datalist.body([&]() {
    for (uint8_t i = 0; i < cache->getCount(); i++) {
      WifiScanResult result = {};
      if (!cache->getResult(i, &result)) {
        continue;
      }

      sender->selectOption(result.ssid, result.ssid);
    }
  });
}

void sendWifiScanScript(Supla::WebSender *sender) {
  sender->sendStatic(kWifiScanScriptBegin, sizeof(kWifiScanScriptBegin) - 1);

  bool freshScan = hasFreshWifiScanResults();
  auto cache = WifiScanResultCache::Instance();
  if (freshScan) {
    for (uint8_t i = 0; i < cache->getCount(); i++) {
      WifiScanResult result = {};
      if (!cache->getResult(i, &result)) {
        continue;
      }

      char message[96] = {};
      SUPLA_WEB_SNPRINTF(message,
               sizeof(message),
               "Found in Wi-Fi scan: RSSI %d dBm, quality %d%%",
               static_cast<int>(result.rssi),
               Supla::rssiToSignalStrength(result.rssi));

      Supla::sendFlash(sender, PSTR("wifiScanHints["));
      sendJsString(sender, result.ssid);
      Supla::sendFlash(sender, PSTR("]="));
      sendJsString(sender, message);
      Supla::sendFlash(sender, PSTR(";"));
      Supla::sendFlash(sender, PSTR("wifiScanHintClasses["));
      sendJsString(sender, result.ssid);
      Supla::sendFlash(sender, PSTR("]="));
      sendJsString(sender, wifiScanHintClass(result.ssid));
      Supla::sendFlash(sender, PSTR(";"));
    }
  }

  Supla::sendFlash(sender, PSTR("var wifiScanFresh="));
  sender->send(freshScan ? "true" : "false");
  sender->sendStatic(kWifiScanScriptEnd, sizeof(kWifiScanScriptEnd) - 1);
}

}  // namespace

void SettingsWifiParameters::send(Supla::WebSender* sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) {
    sender->tag("h3").body("Wi-Fi Settings");
    char buf[256] = {};

    if (Supla::Network::GetNetIntfCount() > 1) {
      const char wifiEn[] = "wifi_en";  // HTML field
      uint8_t wifiDisabled = 0;
      cfg->getUInt8(Supla::WifiDisableTag, &wifiDisabled);

      sender->labeledField(
          wifiEn,
          "Enable Wi-Fi",
          [&]() {
            auto switchLabel = sender->tag("label");
            switchLabel.body([&]() {
              auto sw = sender->tag("span");
              sw.attr("class", "switch");
              sw.body([&]() {
                sender->checkboxInput(wifiEn, wifiEn, wifiDisabled == 0);

                auto slider = sender->tag("span");
                slider.attr("class", "slider");
                slider.body("");
              });
            });
          },
          "form-field right-checkbox");
    }

    const char key[] = "sid";
    sender->labeledField(key, "Network name", [&]() {
      auto inputAndHint = sender->tag("div");
      inputAndHint.body([&]() {
        const char *listId = hasFreshWifiScanResults() ? WifiSsidListId
                                                       : nullptr;
        if (cfg->getWiFiSSID(buf)) {
          sender->textInput(
              key, key, buf, -1, listId, WifiSsidChanged, WifiSsidChanged);
          sendWifiScanHint(sender, buf);
        } else {
          sender->textInput(
              key, key, nullptr, -1, listId, WifiSsidChanged, WifiSsidChanged);
          sendWifiScanHint(sender, nullptr);
        }
        sendWifiSsidDatalist(sender);
        sendWifiScanScript(sender);
      });
    }, "form-field sensitive");

    const char keyPass[] = "wpw";
    sender->labeledField(keyPass, "Password", [&]() {
      sender->passwordInput(keyPass, keyPass);
    }, "form-field sensitive");

    sendWifiNetworkAddress(sender);
  }
}

}
}
#endif
