// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "virtual_relays.h"
#include "../network/flash_web.h"
#include "../language/language.h"

#ifdef SUPLA_VIRTUAL_RELAY
#ifndef SUPLA_RELAY
#error "SUPLA_VIRTUAL_RELAY requires SUPLA_RELAY"
#endif
#include "device_config.h"
#include "output_startup.h"
#include "../html/web_message.h"
#include <SuplaDevice.h>
#include <supla/network/web_sender.h>
#include <supla/control/virtual_relay.h>
#include <supla/channels/channel.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>
#include <new>
#include <stdlib.h>
#include <string.h>
#ifdef SUPLA_OUTPUT_PROTECTION
#include "output_protection.h"
#endif

namespace {
constexpr char key[] = "vRelay1";
constexpr uint8_t relaySlots = BASE_BUTTON - BASE_RELAY;
constexpr uint8_t capacity = relaySlots + BASE_RGBW - BASE_SENSOR_COMMON;
static_assert(capacity <= 32, "Virtual relay index must fit in five bits");
uint8_t *data = nullptr;
#ifdef SUPLA_LUA_VIRTUAL_RELAYS
Supla::Control::VirtualRelay *runtimeRelays = nullptr;
uint8_t runtimeRelayCount = 0;
#endif
uint8_t count = 0;
bool unavailable = false;

uint8_t channel(uint8_t record) {
  const uint8_t index = record & 31;
  return index < relaySlots ? BASE_RELAY + index : BASE_SENSOR_COMMON + index - relaySlots;
}

}

bool VirtualRelays::isChannelUsed(uint8_t number) {
  for (uint8_t i = 0; i < count; ++i)
    if (channel(data[i]) == number) return true;
  return false;
}

void VirtualRelays::load() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) { unavailable = true; return; }
  const int size = cfg->getBlobSize(key);
  if (size < 0) return;
  if (size == 0 || size > capacity) { unavailable = true; return; }
  auto *records = static_cast<uint8_t *>(malloc(size));
  bool valid = records && cfg->getBlob(key, reinterpret_cast<char *>(records), size);
  for (uint8_t i = 0; valid && i < size; ++i) {
    valid = (records[i] & 31) < capacity && (records[i] >> 5) <= OutputStartup::On &&
            isSuplaChannelRangeAvailable(channel(records[i]), 1);
    for (uint8_t j = 0; valid && j < i; ++j)
      valid = channel(records[i]) != channel(records[j]);
  }
  if (!valid) {
    free(records);
    unavailable = true;
    SUPLA_LOG_ERROR("Invalid virtual relay configuration or insufficient RAM");
    return;
  }
  data = records;
  count = size;
}

void VirtualRelays::initialize() {
  if (unavailable || !count) return;
  for (uint8_t i = 0; i < count; ++i)
    if (Supla::Channel::GetByChannelNumber(channel(data[i]))) {
      unavailable = true;
      SUPLA_LOG_ERROR("Virtual relay channel conflict");
      return;
    }
  auto *relays = static_cast<Supla::Control::VirtualRelay *>(malloc(count * sizeof(Supla::Control::VirtualRelay)));
  if (!relays) {
    unavailable = true;
    SUPLA_LOG_ERROR("Not enough RAM for virtual relays");
    return;
  }
#ifdef SUPLA_OUTPUT_PROTECTION
  if (!OutputProtection::Basic::reserveOutputs(count)) {
    free(relays);
    unavailable = true;
    SUPLA_LOG_ERROR("Not enough RAM for virtual relay actions");
    return;
  }
#endif
  for (uint8_t i = 0; i < count; ++i) {
    auto *relay = new (&relays[i]) Supla::Control::VirtualRelay(SUPLA_BIT_FUNC_POWERSWITCH);
    relay->getChannel()->setChannelNumber(channel(data[i]));
    relay->setDefaultFunction(SUPLA_CHANNELFNC_POWERSWITCH);
    switch (data[i] >> 5) {
      case OutputStartup::On: relay->setDefaultStateOn(); break;
      case OutputStartup::Off: relay->setDefaultStateOff(); break;
      default: relay->setDefaultStateRestore(); break;
    }
#ifdef SUPLA_OUTPUT_PROTECTION
    OutputProtection::registerOutput(channel(data[i]), relay);
#endif
  }
#ifdef SUPLA_LUA_VIRTUAL_RELAYS
  runtimeRelays = relays;
  runtimeRelayCount = count;
#endif
}

#ifdef SUPLA_LUA_VIRTUAL_RELAYS
Supla::ActionHandler *VirtualRelays::findRelayActionHandler(uint8_t channel) {
  for (uint8_t i = 0; i < runtimeRelayCount; ++i)
    if (runtimeRelays[i].getChannel()->getChannelNumber() == channel) return &runtimeRelays[i];
  return nullptr;
}
#endif

void VirtualRelays::send(Supla::WebSender *sender) {
  auto box = sender->tag("div");
  box.attr("class", "box").close();
  sender->tag("h3").body(flashText(sender, PSTR(S_VR_TITLE)));
  if (unavailable) {
    sender->tag("p").body(flashText(sender, PSTR(S_VR_UNAVAILABLE)));
    box.end();
    return;
  }
  labeledFieldP(sender, "virtualRelayCount", PSTR(S_VR_COUNT), [&]() {
    sender->numberInput("virtualRelayCount", {Supla::fixed(0, 0), Supla::fixed(capacity, 0),
                                             Supla::fixed(count, 0), Supla::fixed(1, 0)});
  }, "form-field");
  for (uint8_t i = 0; i < count; ++i) {
    char title[40];
    char name[16];
    const uint8_t mode = data[i] >> 5;
    SUPLA_WEB_SNPRINTF(title, sizeof(title), S_VR_ITEM_FMT, channel(data[i]));
    snprintf(name, sizeof(name), "vrStartup%u", channel(data[i]));
    sender->tag("h4").body(title);
    labeledFieldP(sender, name, PSTR(S_STARTUP_STATE), [&]() {
      sender->selectInput(name, name, [&]() {
        sender->selectOption(OutputStartup::Off, "OFF", mode == OutputStartup::Off);
        sender->selectOption(OutputStartup::On, "ON", mode == OutputStartup::On);
        selectOptionP(sender, OutputStartup::Restore, PSTR(S_RESTORE), mode == OutputStartup::Restore);
      });
    }, "form-field");
  }
  box.end();
}

namespace {
const char kInvalidSetting[] PROGMEM = S_VR_ERR_SETTING;

int readNumber(const char *value, uint8_t maximum,
               const char *error = kInvalidSetting) {
  char *end = nullptr;
  const long number = strtol(value, &end, 10);
  if (!unavailable && end != value && !*end && number >= 0 && number <= maximum)
    return number;
  WebMessage::error(error);
  return -1;
}

void setCount(const char *value) {
  const int number = readNumber(value, capacity);
  if (number < 0 || number == count) return;
  if (number > count) {
    auto *next = static_cast<uint8_t *>(malloc(number));
    if (!next) { WebMessage::error(PSTR(S_VR_ERR_RAM)); return; }
    if (count) memcpy(next, data, count);
    uint8_t written = count;
    for (uint8_t index = 0; index < capacity && written < number; ++index)
      if (isSuplaChannelRangeAvailable(channel(index), 1)) next[written++] = index;
    if (written != number) {
      free(next);
      WebMessage::error(PSTR(S_VR_ERR_NO_CH));
      return;
    }
    free(data);
    data = next;
  }
  if (!number) {
    free(data);
    data = nullptr;
  }
  count = number;
}

void setStartup(const char *target, const char *value) {
  const int mode = readNumber(value, OutputStartup::On);
  if (mode < 0) return;
  const int number = readNumber(target, SUPLA_CHANNELMAXCOUNT - 1, PSTR(S_VR_ERR_CH));
  if (number < 0) return;
  for (uint8_t i = 0; i < count; ++i) {
    if (channel(data[i]) != number) continue;
    data[i] = (data[i] & 31) | (mode << 5);
    return;
  }
}
}

bool VirtualRelays::handle(const char *field, const char *value) {
  if (strcmp(field, "virtualRelayCount") == 0) setCount(value);
  else if (strncmp(field, "vrStartup", 9) == 0) setStartup(field + 9, value);
  else return false;
  return true;
}

void VirtualRelays::save() {
  if (unavailable) return;
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    unavailable = true;
    WebMessage::error(PSTR(S_VR_ERR_SAVE));
    return;
  }
  const int size = cfg->getBlobSize(key);
  uint8_t stored[capacity];
  if (size > capacity ||
      (size >= 0 && !cfg->getBlob(key, reinterpret_cast<char *>(stored), size))) {
    unavailable = true;
    WebMessage::error(PSTR(S_VR_ERR_READ));
    return;
  }
  if ((size < 0 && !count) ||
      (size == count && (!count || memcmp(stored, data, count) == 0))) return;
  if (!(count ? cfg->setBlob(key, reinterpret_cast<const char *>(data), count)
              : cfg->eraseKey(key))) {
    unavailable = true;
    WebMessage::error(PSTR(S_VR_ERR_SAVE));
    return;
  }
  cfg->saveWithDelay(1000);
  WebMessage::success(PSTR(S_VR_SAVED));
  WebMessage::requireRestart();
}
#endif
