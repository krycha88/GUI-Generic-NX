// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "wake_on_lan.h"

#ifdef SUPLA_WAKE_ON_LAN
#include "device_config.h"
#include "../html/web_message.h"
#include "../language/language.h"

#include <supla/control/virtual_relay.h>
#include <supla/log_wrapper.h>
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include <supla/storage/storage.h>
#ifdef ARDUINO_ARCH_ESP32
#include <lwip/sockets.h>
#else
#include <WiFiUdp.h>
#endif
#if defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII)
#include <ETH.h>
#elif defined(ARDUINO_ARCH_ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <new>
#include <stddef.h>
#include <string.h>

namespace {
constexpr char kConfigKey[] = "wol";
constexpr uint8_t kConfigVersion = 1;
constexpr uint8_t kCaptionMax = 23;
constexpr uint8_t kNoChannel = 0xFF;
constexpr uint16_t kWakePort = 9;
struct WakeConfig {
  uint8_t version = kConfigVersion;
  uint8_t channel = kNoChannel;
  uint8_t mac[6] = {};
  char caption[kCaptionMax + 1] = {};
};
constexpr size_t kHeaderSize = offsetof(WakeConfig, caption);
static_assert(kHeaderSize == 8 && sizeof(WakeConfig) == 32, "Invalid WoL config layout");
WakeConfig wakeConfig;

bool validMac(const uint8_t mac[6]) {
  return !(mac[0] & 1) &&
         (mac[0] || mac[1] || mac[2] || mac[3] || mac[4] || mac[5]);
}

int hexDigit(char digit) {
  if (digit >= '0' && digit <= '9') return digit - '0';
  if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
  if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
  return -1;
}

bool parseMac(const char *text, uint8_t mac[6]) {
  if (strlen(text) != 17) return false;
  for (uint8_t i = 0; i < 6; ++i) {
    const int high = hexDigit(text[3 * i]);
    const int low = hexDigit(text[3 * i + 1]);
    if (high < 0 || low < 0 || (i < 5 && text[3 * i + 2] != ':')) return false;
    mac[i] = (high << 4) | low;
  }
  return validMac(mac);
}

bool sendMagicPacket(const uint8_t mac[6]) {
#if defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII)
  const IPAddress ip = ETH.localIP();
  const IPAddress mask = ETH.subnetMask();
#else
  if (WiFi.status() != WL_CONNECTED) return false;
  const IPAddress ip = WiFi.localIP();
  const IPAddress mask = WiFi.subnetMask();
#endif
  if (!uint32_t(ip) || !uint32_t(mask)) return false;
  const IPAddress broadcast(uint32_t(ip) | ~uint32_t(mask));
  uint8_t packet[6 + 16 * 6];
  memset(packet, 0xFF, 6);
  for (size_t i = 6; i < sizeof(packet); i += 6)
    memcpy(packet + i, mac, 6);

#ifdef ARDUINO_ARCH_ESP32
  const int socketFd = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socketFd < 0) return false;
  sockaddr_in target = {};
  target.sin_family = AF_INET;
  target.sin_port = htons(kWakePort);
  target.sin_addr.s_addr = uint32_t(broadcast);
  const int enabled = 1;
  const bool sent = lwip_setsockopt(socketFd, SOL_SOCKET, SO_BROADCAST,
                                  &enabled, sizeof(enabled)) == 0 &&
      lwip_sendto(socketFd, packet, sizeof(packet), 0,
                  reinterpret_cast<const sockaddr *>(&target), sizeof(target)) ==
          static_cast<int>(sizeof(packet));
  lwip_close(socketFd);
  return sent;
#else
  WiFiUDP udp;
  return udp.beginPacket(broadcast, kWakePort) == 1 &&
         udp.write(packet, sizeof(packet)) == sizeof(packet) &&
         udp.endPacket() == 1;
#endif
}

class WakeRelay : public Supla::Control::VirtualRelay {
 public:
  WakeRelay() : VirtualRelay(SUPLA_BIT_FUNC_POWERSWITCH) {
    setDefaultFunction(SUPLA_CHANNELFNC_POWERSWITCH);
    setDefaultStateOff();
    disableCountdownTimerFunction();
    setInitialCaption(wakeConfig.caption[0] ? wakeConfig.caption : S_WOL_DEFAULT_CAPTION);
    memcpy(mac, wakeConfig.mac, sizeof(mac));
  }

  void onInit() override {
    VirtualRelay::onInit();
    ready = true;
  }

  void onLoadState() override {}
  void onSaveState() override {}

  void turnOn(_supla_int_t) override {
    if (!ready) return;
    if (!sendMagicPacket(mac)) SUPLA_LOG_WARNING("Wake-on-LAN packet send failed");
    turnOff(0);
  }

  void turnOff(_supla_int_t) override {
    // Queue an OFF report even if the channel was already off.
    char value[SUPLA_CHANNELVALUE_SIZE] = {1};
    channel.setNewValue(value);
    value[0] = 0;
    channel.setNewValue(value);
  }

 private:
  uint8_t mac[6];
  bool ready = false;
};

class WakeOnLanParameters : public Supla::HtmlElement {
 public:
  void send(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  WakeConfig pending;
  bool submittedMac = false;
  bool submittedCaption = false;
  bool invalid = false;
  bool remove = false;
};
}

bool WakeOnLan::isChannelUsed(uint8_t channel) {
  return channel != kNoChannel && wakeConfig.channel == channel;
}

Supla::HtmlElement* WakeOnLan::settingsElement() {
  static WakeOnLanParameters parameters;
  return &parameters;
}

void WakeOnLan::load() {
  settingsElement();
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  WakeConfig saved;
  const int size = cfg->getBlobSize(kConfigKey);
  if (size < 0) return;
  if (size < static_cast<int>(kHeaderSize) || size >= static_cast<int>(sizeof(saved)) ||
      !cfg->getBlob(kConfigKey, reinterpret_cast<char *>(&saved), size) ||
      saved.version != kConfigVersion || !validMac(saved.mac) ||
      saved.channel == kNoChannel || !isSuplaChannelRangeAvailable(saved.channel, 1)) {
    SUPLA_LOG_WARNING("Invalid Wake-on-LAN configuration or channel conflict");
    return;
  }
  wakeConfig = saved;
}

void WakeOnLan::initialize() {
  const uint8_t channelNumber = wakeConfig.channel;
  if (channelNumber == kNoChannel) return;
  if (Supla::Channel::GetByChannelNumber(channelNumber)) {
    SUPLA_LOG_WARNING("Wake-on-LAN channel conflict");
    return;
  }
  auto *relay = new (std::nothrow) WakeRelay;
  if (relay && !relay->getChannel()->setChannelNumber(channelNumber)) delete relay;
}

void WakeOnLanParameters::send(Supla::WebSender *sender) {
  auto section = sender->tag("div");
  section.attr("class", "box").close();
  sender->tag("h3").body("Wake-on-LAN");
  sender->tag("p").body(S_WOL_HINT);
  char mac[18] = {};
  if (wakeConfig.channel != kNoChannel)
    snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
             wakeConfig.mac[0], wakeConfig.mac[1], wakeConfig.mac[2], wakeConfig.mac[3], wakeConfig.mac[4], wakeConfig.mac[5]);
  sender->formField([&]() {
    sender->labelFor("wol_mac", S_WOL_MAC);
    sender->voidTag("input").attr("id", "wol_mac").attr("name", "wol_mac")
        .attr("type", "text").attr("maxlength", 17).attr("value", mac).finish();
  });
  sender->formField([&]() {
    sender->labelFor("wol_name", S_NAME);
    sender->voidTag("input").attr("id", "wol_name").attr("name", "wol_name")
        .attr("type", "text").attr("maxlength", kCaptionMax)
        .attr("placeholder", S_WOL_DEFAULT_CAPTION).attr("value", wakeConfig.caption).finish();
  });
  section.end();
}

bool WakeOnLanParameters::handleResponse(const char *key, const char *value) {
  if (strcmp(key, "wol_mac") == 0) {
    submittedMac = true;
    remove = !value[0];
    if (!remove && !parseMac(value, pending.mac)) invalid = true;
  } else if (strcmp(key, "wol_name") == 0) {
    submittedCaption = true;
    const size_t size = strlen(value);
    if (size > kCaptionMax) invalid = true;
    else memcpy(pending.caption, value, size + 1);
  } else {
    return false;
  }
  return true;
}

void WakeOnLanParameters::onProcessingEnd() {
  if (!submittedMac && !submittedCaption) return;
  const bool badInput = invalid || !submittedMac || !submittedCaption;
  submittedMac = submittedCaption = false;
  invalid = false;
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg || badInput) {
    WebMessage::error(S_WOL_SAVE_FAILED);
    return;
  }
  if (remove) {
    if (wakeConfig.channel == kNoChannel) return;
    if (!cfg->eraseKey(kConfigKey)) {
      WebMessage::error(S_WOL_SAVE_FAILED);
      return;
    }
    wakeConfig = WakeConfig{};
  } else {
    if (memcmp(pending.mac, wakeConfig.mac, sizeof(wakeConfig.mac)) == 0 &&
        strcmp(pending.caption, wakeConfig.caption) == 0) return;
    pending.channel = wakeConfig.channel == kNoChannel ? findLowestFreeSuplaChannel(BASE_RELAY) : wakeConfig.channel;
    if (pending.channel == kNoChannel ||
        !cfg->setBlob(kConfigKey, reinterpret_cast<const char *>(&pending), kHeaderSize + strlen(pending.caption))) {
      WebMessage::error(S_WOL_SAVE_FAILED);
      return;
    }
    wakeConfig = pending;
  }
  WebMessage::requireRestart();
}
#endif
