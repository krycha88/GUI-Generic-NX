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
#ifdef SUPLA_BUTTON
#include <supla/control/action_trigger.h>
#endif
#include <supla/channels/channel.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>
#include <new>
#include <stdlib.h>
#include <string.h>
#ifdef SUPLA_OUTPUT_PROTECTION
#include "output_protection.h"
#endif

#if defined(SUPLA_BUTTON) || defined(SUPLA_VIRTUAL_RELAY_ACTION_LOOKUP)
#define SUPLA_VIRTUAL_RELAY_RUNTIME_LOOKUP
#endif

namespace {
constexpr char key[] = "vRelay2";
constexpr uint8_t relaySlots = BASE_BUTTON - BASE_RELAY;
constexpr uint8_t capacity = relaySlots + BASE_RGBW - BASE_SENSOR_COMMON;
static_assert(capacity <= 32, "Virtual relay index must fit in five bits");
struct Record {
  uint8_t index : 5;
  uint8_t startup : 3;
  uint8_t group;

  uint8_t channel() const {
    return index < relaySlots ? BASE_RELAY + index : BASE_SENSOR_COMMON + index - relaySlots;
  }
};
static_assert(sizeof(Record) == 2, "Virtual relay record must fit in two bytes");
constexpr int maxSize = capacity * sizeof(Record);
Record *data = nullptr;
#ifdef SUPLA_VIRTUAL_RELAY_RUNTIME_LOOKUP
Supla::Control::VirtualRelay *runtimeRelays = nullptr;
#endif
#ifdef SUPLA_VIRTUAL_RELAY_ACTION_LOOKUP
uint8_t runtimeRelayCount = 0;
#endif
uint8_t count = 0;
bool unavailable = false;
}

bool VirtualRelays::isChannelUsed(uint8_t number) {
  for (uint8_t i = 0; i < count; ++i)
    if (data[i].channel() == number) return true;
  return false;
}

void VirtualRelays::load() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) { unavailable = true; return; }
  const int size = cfg->getBlobSize(key);
  if (size < 0) return;
  if (!size || size > maxSize || size % sizeof(Record)) { unavailable = true; return; }
  const uint8_t entries = size / sizeof(Record);
  auto *records = static_cast<Record *>(malloc(size));
  bool valid = records && cfg->getBlob(key, reinterpret_cast<char *>(records), size);
  for (uint8_t i = 0; valid && i < entries; ++i) {
    const auto &record = records[i];
    valid = record.index < capacity && record.startup <= OutputStartup::On &&
            record.group <= MAX_CONTROL_GROUPS && isSuplaChannelRangeAvailable(record.channel(), 1);
    for (uint8_t j = 0; valid && j < i; ++j)
      valid = record.index != records[j].index;
  }
  if (!valid) {
    free(records);
    unavailable = true;
    SUPLA_LOG_ERROR("Invalid virtual relay configuration or insufficient RAM");
    return;
  }
  data = records;
  count = entries;
}

void VirtualRelays::initialize() {
  if (unavailable || !count) return;
  for (uint8_t i = 0; i < count; ++i)
    if (Supla::Channel::GetByChannelNumber(data[i].channel())) {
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
    relay->getChannel()->setChannelNumber(data[i].channel());
    relay->setDefaultFunction(SUPLA_CHANNELFNC_POWERSWITCH);
    switch (data[i].startup) {
      case OutputStartup::On: relay->setDefaultStateOn(); break;
      case OutputStartup::Off: relay->setDefaultStateOff(); break;
      default: relay->setDefaultStateRestore(); break;
    }
#ifdef SUPLA_OUTPUT_PROTECTION
    OutputProtection::registerOutput(data[i].channel(), relay);
#endif
  }
#ifdef SUPLA_VIRTUAL_RELAY_RUNTIME_LOOKUP
  runtimeRelays = relays;
#endif
#ifdef SUPLA_VIRTUAL_RELAY_ACTION_LOOKUP
  runtimeRelayCount = count;
#endif
}

#ifdef SUPLA_VIRTUAL_RELAY_ACTION_LOOKUP
Supla::ActionHandler *VirtualRelays::findRelayActionHandler(uint8_t channel) {
  for (uint8_t i = 0; i < runtimeRelayCount; ++i)
    if (runtimeRelays[i].getChannel()->getChannelNumber() == channel) return &runtimeRelays[i];
  return nullptr;
}
#endif

#ifdef SUPLA_BUTTON
void VirtualRelays::attachButton(uint8_t group, Supla::Control::Button *button,
                                 Supla::Control::ActionTrigger *actionTrigger) {
  if (!group || !runtimeRelays) return;
  for (uint8_t i = 0; i < count; ++i) {
    if (data[i].group != group) continue;
    runtimeRelays[i].attach(button);
    actionTrigger->setRelatedChannel(&runtimeRelays[i]);
  }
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
    const uint8_t mode = data[i].startup;
    SUPLA_WEB_SNPRINTF(title, sizeof(title), S_VR_ITEM_FMT, data[i].channel());
    snprintf(name, sizeof(name), "vrStartup%u", data[i].channel());
    sender->tag("h4").body(title);
    labeledFieldP(sender, name, PSTR(S_STARTUP_STATE), [&]() {
      sender->selectInput(name, name, [&]() {
        sender->selectOption(OutputStartup::Off, "OFF", mode == OutputStartup::Off);
        sender->selectOption(OutputStartup::On, "ON", mode == OutputStartup::On);
        selectOptionP(sender, OutputStartup::Restore, PSTR(S_RESTORE), mode == OutputStartup::Restore);
      });
    }, "form-field");
#ifdef SUPLA_BUTTON
    snprintf(name, sizeof(name), "vrGroup%u", data[i].channel());
    labeledFieldP(sender, name, PSTR(S_DEVICE_GROUP), [&]() {
      sender->selectInput(name, name, [&]() {
        selectOptionP(sender, 0, PSTR(S_FN_NONE), !data[i].group);
        for (uint8_t group = 1; group <= MAX_CONTROL_GROUPS; ++group)
          sender->selectOption(group, group, group == data[i].group);
      });
    }, "form-field");
#endif
  }
  box.end();
}

namespace {
const char kInvalidSetting[] PROGMEM = S_VR_ERR_SETTING;
Record *pending = nullptr;
int8_t pendingCount = -1;
const char *validationError = nullptr;

int readNumber(const char *value, uint8_t maximum,
               const char *error = kInvalidSetting) {
  if (validationError) return -1;
  char *end = nullptr;
  const long number = strtol(value, &end, 10);
  if (!unavailable && end != value && !*end && number >= 0 && number <= maximum)
    return number;
  validationError = error;
  return -1;
}

bool prepareRecords(uint8_t number) {
  auto *next = number ? static_cast<Record *>(malloc(number * sizeof(Record))) : nullptr;
  if (number && !next) {
    validationError = PSTR(S_VR_ERR_RAM);
    return false;
  }
  uint8_t written = count < number ? count : number;
  if (written) memcpy(next, pending ? pending : data, written * sizeof(Record));
  for (uint8_t index = 0; index < capacity && written < number; ++index) {
    const Record record{index, OutputStartup::Restore, 0};
    if (isSuplaChannelRangeAvailable(record.channel(), 1)) next[written++] = record;
  }
  if (written != number) {
    free(next);
    validationError = PSTR(S_VR_ERR_NO_CH);
    return false;
  }
  free(pending);
  pending = next;
  pendingCount = number;
  return true;
}

void setCount(const char *value) {
  const int number = readNumber(value, capacity);
  if (number < 0) return;
  if (pendingCount >= 0 && pendingCount != count) {
    if (number != pendingCount) validationError = kInvalidSetting;
    return;
  }
  if (number != count) prepareRecords(number);
}

void setSetting(const char *target, const char *value, bool group) {
  const int setting = readNumber(value, group ? MAX_CONTROL_GROUPS : OutputStartup::On);
  if (setting < 0) return;
  const int number = readNumber(target, SUPLA_CHANNELMAXCOUNT - 1, PSTR(S_VR_ERR_CH));
  if (number < 0) return;
  const auto *records = pending ? pending : data;
  const int entries = pendingCount < 0 ? count : pendingCount;
  for (int i = 0; i < entries; ++i) {
    if (records[i].channel() != number) continue;
    if ((group ? records[i].group : records[i].startup) == setting) return;
    if (!pending && !prepareRecords(count)) return;
    if (group) pending[i].group = setting;
    else pending[i].startup = setting;
    return;
  }
}
}

bool VirtualRelays::handle(const char *field, const char *value) {
  if (strcmp(field, "virtualRelayCount") == 0) setCount(value);
  else if (strncmp(field, "vrStartup", 9) == 0) setSetting(field + 9, value, false);
#ifdef SUPLA_BUTTON
  else if (strncmp(field, "vrGroup", 7) == 0) setSetting(field + 7, value, true);
#endif
  else return false;
  return true;
}

static void savePending() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) {
    unavailable = true;
    WebMessage::error(PSTR(S_VR_ERR_SAVE));
    return;
  }
  const int size = cfg->getBlobSize(key);
  uint8_t stored[maxSize];
  if (size > maxSize ||
      (size >= 0 && !cfg->getBlob(key, reinterpret_cast<char *>(stored), size))) {
    unavailable = true;
    WebMessage::error(PSTR(S_VR_ERR_READ));
    return;
  }
  const int length = pendingCount * sizeof(Record);
  if ((size < 0 && !pendingCount) ||
      (size == length && (!pendingCount || memcmp(stored, pending, length) == 0))) return;
  if (!(pendingCount ? cfg->setBlob(key, reinterpret_cast<const char *>(pending), length)
                     : cfg->eraseKey(key))) {
    unavailable = true;
    WebMessage::error(PSTR(S_VR_ERR_SAVE));
    return;
  }
  free(data);
  data = pending;
  pending = nullptr;
  count = pendingCount;
  cfg->saveWithDelay(1000);
  WebMessage::success(PSTR(S_VR_SAVED));
  WebMessage::requireRestart();
}

void VirtualRelays::save() {
  if (validationError) WebMessage::error(validationError);
  else if (pendingCount >= 0) savePending();
  free(pending);
  pending = nullptr;
  pendingCount = -1;
  validationError = nullptr;
}
#endif
