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
#include <errno.h>
#include <lwip/sockets.h>
#else
#include <WiFiUdp.h>
#endif
#if defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII)
#include <ETH.h>
#endif
#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <new>
#include <stddef.h>
#include <string.h>

namespace {
constexpr char kConfigKey[] = "wol";
constexpr uint8_t kConfigVersion = 2;
constexpr uint8_t kMaxComputers = 8;
constexpr uint8_t kCaptionMax = 23;
constexpr uint8_t kNoChannel = 0xFF;
constexpr uint16_t kWakePort = 9;
struct WakeConfig {
  uint8_t channel = kNoChannel;
  uint8_t mac[6] = {};
  char caption[kCaptionMax + 1] = {};
};
constexpr size_t kRecordHeaderSize = 8; // channel, MAC, caption length
constexpr size_t kMaxBlobSize = 1 + kMaxComputers * (kRecordHeaderSize + kCaptionMax);
WakeConfig wakeConfig[kMaxComputers];
const WakeConfig *pendingAllocation = nullptr;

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
  IPAddress ip, mask;
#if defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII)
  if (ETH.linkUp()) {
    ip = ETH.localIP();
    mask = ETH.subnetMask();
  }
#endif
  if ((!uint32_t(ip) || !uint32_t(mask)) && WiFi.status() == WL_CONNECTED) {
    ip = WiFi.localIP();
    mask = WiFi.subnetMask();
  }
  if (!uint32_t(ip) || !uint32_t(mask)) {
    SUPLA_LOG_WARNING("Wake-on-LAN: no active IPv4 interface");
    return false;
  }
  const IPAddress broadcast(uint32_t(ip) | ~uint32_t(mask));
  uint8_t packet[6 + 16 * 6];
  memset(packet, 0xFF, 6);
  for (size_t i = 6; i < sizeof(packet); i += 6)
    memcpy(packet + i, mac, 6);

#ifdef ARDUINO_ARCH_ESP32
  const int socketFd = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socketFd < 0) {
    SUPLA_LOG_WARNING("Wake-on-LAN: socket failed, errno=%d", errno);
    return false;
  }
  sockaddr_in source = {};
  source.sin_family = AF_INET;
  source.sin_addr.s_addr = uint32_t(ip);
  if (lwip_bind(socketFd, reinterpret_cast<const sockaddr *>(&source), sizeof(source)) != 0) {
    SUPLA_LOG_WARNING("Wake-on-LAN: bind failed, errno=%d", errno);
    lwip_close(socketFd);
    return false;
  }
  sockaddr_in target = {};
  target.sin_family = AF_INET;
  target.sin_port = htons(kWakePort);
  target.sin_addr.s_addr = uint32_t(broadcast);
  const int enabled = 1;
  if (lwip_setsockopt(socketFd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) != 0) {
    SUPLA_LOG_WARNING("Wake-on-LAN: SO_BROADCAST failed, errno=%d", errno);
  }
  bool sent = lwip_sendto(socketFd, packet, sizeof(packet), 0,
                         reinterpret_cast<const sockaddr *>(&target), sizeof(target)) ==
              static_cast<int>(sizeof(packet));
  if (!sent) {
    SUPLA_LOG_WARNING("Wake-on-LAN: subnet broadcast failed, errno=%d", errno);
    target.sin_addr.s_addr = INADDR_BROADCAST;
    sent = lwip_sendto(socketFd, packet, sizeof(packet), 0,
                       reinterpret_cast<const sockaddr *>(&target), sizeof(target)) ==
           static_cast<int>(sizeof(packet));
    if (!sent) SUPLA_LOG_WARNING("Wake-on-LAN: broadcast failed, errno=%d", errno);
  }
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
  explicit WakeRelay(const WakeConfig &config) : VirtualRelay(SUPLA_BIT_FUNC_CONTROLLINGTHEGATEWAYLOCK) {
    setDefaultFunction(SUPLA_CHANNELFNC_CONTROLLINGTHEGATEWAYLOCK);
    setDefaultStateOff();
    disableCountdownTimerFunction();
    setInitialCaption(config.caption[0] ? config.caption : S_WOL_DEFAULT_CAPTION);
    memcpy(mac, config.mac, sizeof(mac));
  }

  void onInit() override {
    VirtualRelay::onInit();
    ready = true;
  }

  void onLoadState() override {}
  void onSaveState() override {}

  void turnOn(_supla_int_t) override {
    if (!ready) return;
    if (sendMagicPacket(mac)) {
      SUPLA_LOG_INFO("Wake-on-LAN packet sent");
      setStoredTurnOnDurationMs(2000);
      VirtualRelay::turnOn(2000);
    } else {
      SUPLA_LOG_WARNING("Wake-on-LAN packet send failed");
      turnOff(0);
    }
  }

  void turnOff(_supla_int_t) override {
    if (isOn()) {
      VirtualRelay::turnOff(0);
      return;
    }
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
  WakeConfig pending[kMaxComputers];
  uint8_t submittedMac = 0;
  uint8_t submittedCaption = 0;
  bool invalid = false;
};
}

bool WakeOnLan::isChannelUsed(uint8_t channel) {
  if (channel == kNoChannel) return false;
  for (uint8_t i = 0; i < kMaxComputers; ++i) {
    if (wakeConfig[i].channel == channel ||
        (pendingAllocation && pendingAllocation[i].channel == channel)) return true;
  }
  return false;
}

Supla::HtmlElement* WakeOnLan::settingsElement() {
  static WakeOnLanParameters parameters;
  return &parameters;
}

void WakeOnLan::load() {
  settingsElement();
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  uint8_t blob[kMaxBlobSize];
  const int size = cfg->getBlobSize(kConfigKey);
  if (size < 0) return;
  if (size < 1 || size > static_cast<int>(sizeof(blob)) ||
      !cfg->getBlob(kConfigKey, reinterpret_cast<char *>(blob), size) ||
      blob[0] != kConfigVersion) {
    SUPLA_LOG_WARNING("Invalid or unsupported Wake-on-LAN configuration");
    return;
  }
  WakeConfig saved[kMaxComputers];
  size_t offset = 1;
  uint8_t count = 0;
  for (; offset < static_cast<size_t>(size) && count < kMaxComputers; ++count) {
    if (static_cast<size_t>(size) - offset < kRecordHeaderSize) break;
    auto &record = saved[count];
    record.channel = blob[offset];
    memcpy(record.mac, blob + offset + 1, sizeof(record.mac));
    const uint8_t captionLength = blob[offset + 7];
    if (captionLength > kCaptionMax ||
        offset + kRecordHeaderSize + captionLength > static_cast<size_t>(size) ||
        record.channel == kNoChannel || !validMac(record.mac) ||
        !isSuplaChannelRangeAvailable(record.channel, 1)) break;
    bool duplicate = false;
    for (uint8_t i = 0; i < count; ++i) {
      if (saved[i].channel == record.channel ||
          memcmp(saved[i].mac, record.mac, sizeof(record.mac)) == 0) duplicate = true;
    }
    if (duplicate) break;
    memcpy(record.caption, blob + offset + kRecordHeaderSize, captionLength);
    offset += kRecordHeaderSize + captionLength;
  }
  if (offset != static_cast<size_t>(size)) {
    SUPLA_LOG_WARNING("Invalid Wake-on-LAN record or channel conflict");
    return;
  }
  memcpy(wakeConfig, saved, sizeof(wakeConfig));
}

void WakeOnLan::initialize() {
  for (const auto &record : wakeConfig) {
    const uint8_t channelNumber = record.channel;
    if (channelNumber == kNoChannel) continue;
    if (Supla::Channel::GetByChannelNumber(channelNumber)) {
      SUPLA_LOG_WARNING("Wake-on-LAN channel conflict");
      continue;
    }
    auto *relay = new (std::nothrow) WakeRelay(record);
    if (relay && !relay->getChannel()->setChannelNumber(channelNumber)) delete relay;
  }
}

void WakeOnLanParameters::send(Supla::WebSender *sender) {
  auto section = sender->tag("div");
  section.attr("class", "box").close();
  sender->tag("h3").body("Wake-on-LAN");
  sender->tag("p").body(S_WOL_HINT);
  for (uint8_t i = 0; i < kMaxComputers; ++i) {
    const auto &record = wakeConfig[i];
    char mac[18] = {}, macKey[12], nameKey[12];
    snprintf(macKey, sizeof(macKey), "wol_mac%u", i);
    snprintf(nameKey, sizeof(nameKey), "wol_name%u", i);
    if (record.channel != kNoChannel)
      snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
               record.mac[0], record.mac[1], record.mac[2], record.mac[3], record.mac[4], record.mac[5]);
    sender->formField([&]() {
      sender->labelFor(macKey, S_WOL_MAC);
      sender->voidTag("input").attr("id", macKey).attr("name", macKey)
          .attr("type", "text").attr("maxlength", 17).attr("value", mac).finish();
    });
    sender->formField([&]() {
      sender->labelFor(nameKey, S_NAME);
      sender->voidTag("input").attr("id", nameKey).attr("name", nameKey)
          .attr("type", "text").attr("maxlength", kCaptionMax)
          .attr("placeholder", S_WOL_DEFAULT_CAPTION).attr("value", record.caption).finish();
    });
  }
  section.end();
}

bool WakeOnLanParameters::handleResponse(const char *key, const char *value) {
  const size_t length = strlen(key);
  if (length == 0 || key[length - 1] < '0' || key[length - 1] >= '0' + kMaxComputers) return false;
  const uint8_t slot = key[length - 1] - '0';
  auto &record = pending[slot];
  if (length == 8 && strncmp(key, "wol_mac", 7) == 0) {
    submittedMac |= 1u << slot;
    memset(record.mac, 0, sizeof(record.mac));
    if (value[0] && !parseMac(value, record.mac)) invalid = true;
  } else if (length == 9 && strncmp(key, "wol_name", 8) == 0) {
    submittedCaption |= 1u << slot;
    const size_t size = strlen(value);
    if (size > kCaptionMax) invalid = true;
    else {
      memset(record.caption, 0, sizeof(record.caption));
      memcpy(record.caption, value, size);
    }
  } else {
    return false;
  }
  return true;
}

void WakeOnLanParameters::onProcessingEnd() {
  if (!submittedMac && !submittedCaption) return;
  const bool badInput = invalid || submittedMac != 0xFF || submittedCaption != 0xFF;
  submittedMac = submittedCaption = 0;
  invalid = false;
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg || badInput) {
    WebMessage::error(S_WOL_SAVE_FAILED);
    return;
  }
  uint8_t count = 0;
  for (auto &record : pending) {
    if (!validMac(record.mac)) continue;
    for (uint8_t i = 0; i < count; ++i) {
      if (memcmp(pending[i].mac, record.mac, sizeof(record.mac)) == 0) {
        WebMessage::error(S_WOL_SAVE_FAILED);
        return;
      }
    }
    record.channel = kNoChannel;
    for (const auto &existing : wakeConfig) {
      if (existing.channel != kNoChannel && memcmp(existing.mac, record.mac, sizeof(record.mac)) == 0) {
        record.channel = existing.channel;
        break;
      }
    }
    pending[count++] = record;
  }
  for (uint8_t i = count; i < kMaxComputers; ++i) pending[i] = WakeConfig{};
  pendingAllocation = pending;
  for (uint8_t i = 0; i < count; ++i) {
    if (pending[i].channel == kNoChannel) pending[i].channel = findLowestFreeSuplaChannel(BASE_RELAY);
    if (pending[i].channel == kNoChannel) {
      pendingAllocation = nullptr;
      WebMessage::error(S_WOL_SAVE_FAILED);
      return;
    }
  }
  pendingAllocation = nullptr;
  if (memcmp(pending, wakeConfig, sizeof(wakeConfig)) == 0) return;
  uint8_t blob[kMaxBlobSize] = {kConfigVersion};
  size_t offset = 1;
  for (uint8_t i = 0; i < count; ++i) {
    const auto &record = pending[i];
    const size_t captionLength = strlen(record.caption);
    blob[offset] = record.channel;
    memcpy(blob + offset + 1, record.mac, sizeof(record.mac));
    blob[offset + 7] = captionLength;
    memcpy(blob + offset + kRecordHeaderSize, record.caption, captionLength);
    offset += kRecordHeaderSize + captionLength;
  }
  if (!(count ? cfg->setBlob(kConfigKey, reinterpret_cast<const char *>(blob), offset) : cfg->eraseKey(kConfigKey))) {
    WebMessage::error(S_WOL_SAVE_FAILED);
    return;
  }
  memcpy(wakeConfig, pending, sizeof(wakeConfig));
  WebMessage::requireRestart();
}
#endif
