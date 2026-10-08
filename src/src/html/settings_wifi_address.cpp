// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-License-Identifier: GPL-2.0-or-later

#include "settings_views.h"
#ifdef SUPLA_SETTINGS_PAGES
#include <supla/network/netif_config.h>
#include <supla/network/web_sender.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/storage/config_tags.h>

namespace Supla {
namespace Html {
namespace {
constexpr const char* kModeSuffix = "mode";
constexpr const char* kStaticBoxSuffix = "static_box";
constexpr const char* kIpSuffix = "ip";
constexpr const char* kMaskSuffix = "mask";
constexpr const char* kGatewaySuffix = "gateway";
constexpr const char* kDns1Suffix = "dns1";
constexpr const char* kDns2Suffix = "dns2";
const char kIpv4Pattern[] SUPLA_WEB_PROGMEM =
"^((25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])\\.){3}"
"(25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])$";
const char kNetmaskPattern[] SUPLA_WEB_PROGMEM =
"^(((25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])\\.){3}"
"(25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])|/?([1-9]|[12][0-9]|3[0-2]))$";
const char kScript[] SUPLA_WEB_PROGMEM =
"<script>"
"function showHideNetifStaticSettings(selectId, boxId){"
"var select=document.getElementById(selectId),"
"box=document.getElementById(boxId);"
"if(select==null||box==null){return;}"
"var staticMode=(select.value==\"1\");"
"box.style.display=staticMode?\"block\":\"none\";"
"var fields=box.getElementsByTagName(\"input\");"
"for(var i=0;i<fields.length;i++){"
"if(fields[i].getAttribute(\"data-static-required\")==\"1\"){"
"if(staticMode){fields[i].setAttribute(\"required\",\"required\");}"
"else{fields[i].removeAttribute(\"required\");}"
"}"
"}"
"}"
"</script>";

const char kIpLabel[] SUPLA_WEB_PROGMEM = "IP address";
const char kIpPlaceholder[] SUPLA_WEB_PROGMEM = "192.168.1.100";
const char kIpTitle[] SUPLA_WEB_PROGMEM =
"Enter an IPv4 address, e.g. 192.168.1.100";
const char kMaskLabel[] SUPLA_WEB_PROGMEM = "Subnet mask";
const char kMaskPlaceholder[] SUPLA_WEB_PROGMEM = "255.255.255.0 or /24";
const char kMaskTitle[] SUPLA_WEB_PROGMEM =
"Enter a subnet mask or prefix, e.g. 255.255.255.0 or /24";
const char kGatewayLabel[] SUPLA_WEB_PROGMEM = "Gateway";
const char kGatewayPlaceholder[] SUPLA_WEB_PROGMEM = "192.168.1.1";
const char kGatewayTitle[] SUPLA_WEB_PROGMEM =
"Enter an IPv4 gateway address, e.g. 192.168.1.1";
const char kDns1Label[] SUPLA_WEB_PROGMEM = "DNS 1";
const char kDns1Placeholder[] SUPLA_WEB_PROGMEM = "8.8.8.8";
const char kDns1Title[] SUPLA_WEB_PROGMEM =
"Enter an IPv4 DNS server address, e.g. 8.8.8.8";
const char kDns2Label[] SUPLA_WEB_PROGMEM = "DNS 2 (optional)";
const char kDns2Placeholder[] SUPLA_WEB_PROGMEM = "8.8.4.4";
const char kDns2Title[] SUPLA_WEB_PROGMEM =
"Enter an optional IPv4 DNS server address, e.g. 8.8.4.4";
}  // namespace

namespace {
void networkAddressKey(char* out, size_t size, const char* prefix, const char* suffix) {
  snprintf(out, size, "%s_%s", prefix, suffix);
}

void renderNetworkAddressField(Supla::WebSender* sender,
                            const Supla::NetifConfigBlob& config_,
                                           const char* prefix,
                                           const char* suffix,
                                           const char* label,
                                           const char* value,
                                           const char* placeholder,
                                           const char* pattern,
                                           const char* title,
                                           bool requiredWhenStatic) {
  char key[64] = {};
  networkAddressKey(key, sizeof(key), prefix, suffix);
  bool staticMode = config_.ipMode == static_cast<uint8_t>(NetifIpMode::Static);
  sender->formField([&]() {
    auto labelTag = sender->tag("label");
    labelTag.attr("for", key).body([&]() {
      sender->sendStatic(label, static_cast<size_t>(-1), true);
    });
    auto input = sender->voidTag("input");
    input.attr("type", "text")
        .attr("name", key)
        .attr("id", key)
        .attr("maxlength", 15)
        .attr("inputmode", "decimal")
        .attrStatic("placeholder", placeholder)
        .attrStatic("pattern", pattern)
        .attrStatic("title", title)
        .attrIf("required", requiredWhenStatic && staticMode);
    if (requiredWhenStatic) {
      input.attr("data-static-required", "1");
    }
    if (value != nullptr) {
      input.attr("value", value);
    }
    input.finish();
  }, "form-field sensitive");
}

void sendNetworkAddress(Supla::WebSender* sender, const char* configTag, const char* prefix) {
  Supla::NetifConfigBlob config_ = {};
  Supla::normalizeDhcpNetifConfig(&config_);
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) cfg->loadNetifConfig(configTag, &config_);

  char ipBuf[32] = {};
  char maskBuf[32] = {};
  char gatewayBuf[32] = {};
  char dns1Buf[32] = {};
  char dns2Buf[32] = {};
  if (config_.ipMode == static_cast<uint8_t>(NetifIpMode::Static)) {
    formatIpv4Address(config_.ip, ipBuf, sizeof(ipBuf));
    formatIpv4Address(config_.netmask, maskBuf, sizeof(maskBuf));
    formatIpv4Address(config_.gateway, gatewayBuf, sizeof(gatewayBuf));
    formatIpv4Address(config_.dns1, dns1Buf, sizeof(dns1Buf));
    if (config_.dns2 != 0) {
      formatIpv4Address(config_.dns2, dns2Buf, sizeof(dns2Buf));
    }
  }

  char modeKey[64] = {};
  char staticBoxId[64] = {};
  char onChange[128] = {};
  networkAddressKey(modeKey, sizeof(modeKey), prefix, kModeSuffix);
  networkAddressKey(staticBoxId, sizeof(staticBoxId), prefix, kStaticBoxSuffix);
  SUPLA_WEB_SNPRINTF(onChange,
           sizeof(onChange),
           "showHideNetifStaticSettings(this.id, '%s')",
           staticBoxId);

  sender->labeledField(modeKey, "IP configuration", [&]() {
    auto select = sender->selectTag(modeKey, modeKey);
    select.attr("onchange", onChange).body([&]() {
      sender->selectOption(
          0,
          "DHCP (recommended)",
          config_.ipMode != static_cast<uint8_t>(NetifIpMode::Static));
      sender->selectOption(
          1,
          "Static",
          config_.ipMode == static_cast<uint8_t>(NetifIpMode::Static));
    });
  });

  sender->sendStatic(kScript, sizeof(kScript) - 1);
  sender->toggleBox(
      staticBoxId,
      config_.ipMode == static_cast<uint8_t>(NetifIpMode::Static),
      [&]() {
        renderNetworkAddressField(sender, config_, prefix,
                    kIpSuffix,
                    kIpLabel,
                    ipBuf,
                    kIpPlaceholder,
                    kIpv4Pattern,
                    kIpTitle,
                    true);
        renderNetworkAddressField(sender, config_, prefix,
                    kMaskSuffix,
                    kMaskLabel,
                    maskBuf,
                    kMaskPlaceholder,
                    kNetmaskPattern,
                    kMaskTitle,
                    true);
        renderNetworkAddressField(sender, config_, prefix,
                    kGatewaySuffix,
                    kGatewayLabel,
                    gatewayBuf,
                    kGatewayPlaceholder,
                    kIpv4Pattern,
                    kGatewayTitle,
                    true);
        renderNetworkAddressField(sender, config_, prefix,
                    kDns1Suffix,
                    kDns1Label,
                    dns1Buf,
                    kDns1Placeholder,
                    kIpv4Pattern,
                    kDns1Title,
                    true);
        renderNetworkAddressField(sender, config_, prefix,
                    kDns2Suffix,
                    kDns2Label,
                    dns2Buf,
                    kDns2Placeholder,
                    kIpv4Pattern,
                    kDns2Title,
                    false);
      });
}

}

void sendWifiNetworkAddress(Supla::WebSender* sender) {
  sendNetworkAddress(sender, Supla::ConfigTag::WifiNetifCfgTag, "wifi");
}

#if defined(ARDUINO_ARCH_ESP32) && (defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_LAN8720))
void sendEthernetNetworkAddress(Supla::WebSender* sender) {
  sendNetworkAddress(sender, Supla::ConfigTag::EthNetifCfgTag, "eth");
}
#endif

}
}
#endif
