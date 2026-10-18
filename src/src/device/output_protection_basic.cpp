// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "output_protection.h"

#ifdef SUPLA_OUTPUT_PROTECTION

#include <math.h>
#include <new>
#include <stdlib.h>
#include <string.h>
#include <supla/action_handler.h>
#include <supla/actions.h>
#include <supla/channels/channel.h>
#include <supla/condition.h>
#include <supla/condition_getter.h>
#include <supla/element.h>
#include <supla/element_with_channel_actions.h>
#include <supla/events.h>
#include <supla/local_action.h>
#include <supla/network/web_sender.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

#include "device_config.h"
#ifdef SUPLA_VIRTUAL_RELAY
#include "virtual_relays.h"
#endif
#include "device_types.h"
#include "../html/web_message.h"

namespace OutputProtection {
namespace Basic {
namespace {
constexpr char kKey[] = "outProtect";
constexpr uint8_t kVersion = 4;
enum Measure : uint8_t { Temperature, Current, Power };

struct __attribute__((packed)) Record {
  uint8_t target;
  uint8_t source;
  uint8_t measure;
  int32_t limit100;
};
static_assert(sizeof(Record) == 7, "Basic protection record size");

struct Binding : public Supla::ActionHandler {
  Supla::Channel *source = nullptr;
  Supla::Condition *trip = nullptr;
  Supla::Condition *invalid = nullptr;
  Supla::Channel *target = nullptr;
  Supla::ActionHandler *output = nullptr;

  void handleAction(int event, int action) override {
    if (target && action == Supla::TURN_OFF)
      target->setRelayOvercurrentCutOff(true);
    if (output) output->handleAction(event, action);
  }
};

Record *records = nullptr;
uint8_t count = 0;
Target *targets = nullptr;
uint8_t targetCount = 0;
uint8_t targetCapacity = 0;
Binding *bindings = nullptr;
uint8_t *keep = nullptr;
bool editing = false;
bool add = false;
bool editError = false;
Record draft = {255, 255, Temperature, 7000};

Target *findTargetImpl(uint8_t channel) {
  for (uint8_t i = 0; i < targetCount; ++i)
    if (targets[i].channel == channel) return &targets[i];
  return nullptr;
}

bool supportedSource(uint8_t source, uint8_t measure) {
  auto *channel = Supla::Channel::GetByChannelNumber(source);
  if (!channel) return false;
  if (measure == Temperature)
    return channel->getChannelType() == SUPLA_CHANNELTYPE_THERMOMETER ||
           channel->getChannelType() == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR;
  return measure <= Power && channel->getChannelType() == SUPLA_CHANNELTYPE_ELECTRICITY_METER;
}

Supla::Condition *makeCondition(const Record &record, bool invalid) {
  if (record.measure == Temperature)
    return invalid ? OnInvalid() : OnGreater(record.limit100 / 100.0);
  Supla::ConditionGetter *getter = record.measure == Current ? EmCurrent(0) : EmPowerActiveW(0);
  return invalid ? OnInvalid(getter) : OnGreater(record.limit100 / 100.0, getter);
}

void unbind() {
  if (!bindings) return;
  for (uint8_t i = 0; i < count; ++i) {
    if (bindings[i].source && bindings[i].trip)
      Supla::LocalAction::DeleteAction(bindings[i].source, bindings[i].trip,
                                       Supla::ON_CHANGE, Supla::TURN_OFF);
    if (bindings[i].source && bindings[i].invalid)
      Supla::LocalAction::DeleteAction(bindings[i].source, bindings[i].invalid,
                                       Supla::ON_CHANGE, Supla::TURN_OFF);
  }
  delete[] bindings;
  bindings = nullptr;
}

void outputLabel(uint8_t number, char *label, size_t capacity) {
#ifdef SUPLA_VIRTUAL_RELAY
  if (VirtualRelays::isChannelUsed(number)) {
    snprintf(label, capacity, "Virtual relay [%u]", number);
    return;
  }
#endif
  auto *channel = Supla::Channel::GetByChannelNumber(number);
  const bool relay = channel && channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY;
  int used = snprintf(label, capacity, "%s", relay ? "Relay" : "RGB/CCT output");
  bool found = false;
  for (uint8_t i = 0; i < config.channelCount && used < static_cast<int>(capacity); ++i) {
    const auto &entry = config.channels[i];
    if (entry.suplaChannelNumber != number) continue;
    used += snprintf(label + used, capacity - used, " / GPIO %d", entry.gpio);
    found = true;
  }
  if (!found && used < static_cast<int>(capacity))
    used += snprintf(label + used, capacity - used, " / Expander output");
  if (used < static_cast<int>(capacity))
    snprintf(label + used, capacity - used, " [%u]", number);
}

void measurementLabel(uint8_t number, const char *measure, char *label,
                      size_t capacity) {
  int used = snprintf(label, capacity, "%s", measure);
  for (uint8_t i = 0; i < config.channelCount && used < static_cast<int>(capacity); ++i) {
    const auto &entry = config.channels[i];
    if (entry.suplaChannelNumber != number) continue;
    used += snprintf(label + used, capacity - used, " / GPIO %d", entry.gpio);
  }
  if (used < static_cast<int>(capacity))
    snprintf(label + used, capacity - used, " [%u]", number);
}
}  // namespace

Target *findTarget(uint8_t channel) { return findTargetImpl(channel); }
#ifdef SUPLA_OUTPUT_CONDITIONS
Target *&targetsRef() { return targets; }
uint8_t &targetCountRef() { return targetCount; }
#endif

void load() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  const int size = cfg->getBlobSize(kKey);
  if (size < 0) {
    unbind();
    free(records);
    records = nullptr;
    count = 0;
    return;
  }
  if (size < 2 || size > 2 + MAX_CHANNELS * static_cast<int>(sizeof(Record))) return;
  uint8_t blob[2 + MAX_CHANNELS * sizeof(Record)] = {};
  if (!cfg->getBlob(kKey, reinterpret_cast<char *>(blob), size) ||
      blob[0] != kVersion || blob[1] > MAX_CHANNELS ||
      size != 2 + blob[1] * static_cast<int>(sizeof(Record))) return;
  Record *next = static_cast<Record *>(malloc(blob[1] * sizeof(Record)));
  if (!next && blob[1]) return;
  uint8_t nextCount = 0;
  for (uint8_t i = 0; i < blob[1]; ++i) {
    Record record;
    memcpy(&record, blob + 2 + i * sizeof(Record), sizeof(record));
    if (record.measure > Power || record.source == record.target ||
        record.limit100 < -1000000 || record.limit100 > 10000000) continue;
    next[nextCount++] = record;
  }
  unbind();
  free(records);
  records = next;
  count = nextCount;
}

#ifdef SUPLA_VIRTUAL_RELAY
bool reserveOutputs(uint8_t additional) {
  const uint16_t required = static_cast<uint16_t>(targetCount) + additional;
  if (required > SUPLA_CHANNELMAXCOUNT) return false;
  if (required <= targetCapacity) return true;
  Target *next = static_cast<Target *>(realloc(targets, required * sizeof(Target)));
  if (!next) return false;
  targets = next;
  targetCapacity = required;
  return true;
}
#endif

void registerOutput(uint8_t channel, Supla::ActionHandler *output) {
  if (Target *target = findTarget(channel)) {
    target->output = output;
    return;
  }
  if (targetCount == targetCapacity) {
    const uint8_t capacity = targetCapacity ? targetCapacity * 2 : 4;
    Target *next = static_cast<Target *>(realloc(targets, capacity * sizeof(Target)));
    if (!next) return;
    targets = next;
    targetCapacity = capacity;
  }
  targets[targetCount++] = {channel, output};
}

bool hasOutputs() { return targetCount || count; }

void bind() {
  unbind();
  if (!count) return;
  bindings = new (std::nothrow) Binding[count];
  if (!bindings) return;
  for (uint8_t i = 0; i < count; ++i) {
    const Record &record = records[i];
    Target *target = findTarget(record.target);
    auto *element = Supla::Element::getElementByChannelNumber(record.source);
    if (!target || !element || !supportedSource(record.source, record.measure)) continue;
    auto *source = static_cast<Supla::ElementWithChannelActions *>(element);
    Binding &binding = bindings[i];
    binding.source = source->getChannel();
    binding.output = target->output;
    auto *outputChannel = Supla::Channel::GetByChannelNumber(record.target);
    if (record.measure == Current && outputChannel &&
        outputChannel->getChannelType() == SUPLA_CHANNELTYPE_RELAY)
      binding.target = outputChannel;
    binding.trip = makeCondition(record, false);
    binding.invalid = makeCondition(record, true);
    source->addAction(Supla::TURN_OFF, &binding, Supla::ON_CHANGE,
                      binding.trip, true);
    source->addAction(Supla::TURN_OFF, target->output, Supla::ON_CHANGE,
                      binding.invalid, true);
    binding.trip->handleAction(Supla::ON_CHANGE, Supla::TURN_OFF);
    binding.invalid->handleAction(Supla::ON_CHANGE, Supla::TURN_OFF);
  }
}

void send(Supla::WebSender *sender) {
  if (!targetCount && !count) return;
  auto box = sender->tag("div");
  box.attr("class", "box output-protection").close();
  sender->tag("style").body(
      ".output-protection .basic-saved-rule+.form-field{border-top:0;"
      "border-bottom:1px solid #00d150}");
  sender->tag("h3").body("Basic output protection");
  static const char *names[] = {"Temperature (C)", "Current L1 (A)", "Power L1 (W)"};
  for (uint8_t i = 0; i < count; ++i) {
    char label[96], measurement[96], summary[192], name[24];
    outputLabel(records[i].target, label, sizeof(label));
    measurementLabel(records[i].source, names[records[i].measure], measurement,
                     sizeof(measurement));
    const int32_t limit = records[i].limit100;
    const int32_t magnitude = limit < 0 ? -limit : limit;
    snprintf(summary, sizeof(summary),
             "Output: %.60s\nSource: %.60s\nAction: turn OFF above %s%ld.%02ld",
             label, measurement, limit < 0 ? "-" : "",
             static_cast<long>(magnitude / 100),
             static_cast<long>(magnitude % 100));
    sender->tag("p").attr("class", "basic-saved-rule")
        .attr("style", "white-space:pre-line").body(summary);
    snprintf(name, sizeof(name), "protBasicKeep%u", i);
    sender->labeledField(name, "Rule", [&]() {
      sender->selectInput(name, name, [&]() {
        sender->selectOption(1, "Keep", true);
        sender->selectOption(0, "Remove", false);
      });
    });
  }
  sender->tag("h4").body("Add rule");
  sender->labeledField("protBasicTarget", "Output", [&]() {
    sender->selectInput("protBasicTarget", "protBasicTarget", [&]() {
      sender->selectOption(-1, "Select output", true);
      for (uint8_t i = 0; i < targetCount; ++i) {
        char label[96];
        outputLabel(targets[i].channel, label, sizeof(label));
        sender->selectOption(targets[i].channel, label, false);
      }
    });
  });
  sender->labeledField("protBasicSource", "Source", [&]() {
    sender->selectInput("protBasicSource", "protBasicSource", [&]() {
      sender->selectOption(-1, "Select measurement", true);
      for (auto *source = Supla::Channel::Begin(); source; source = source->next()) {
        const int number = source->getChannelNumber();
        if (number < 0 || number > 255) continue;
        for (uint8_t measure = Temperature; measure <= Power; ++measure) {
          if (!supportedSource(number, measure)) continue;
          char label[96];
          measurementLabel(number, names[measure], label, sizeof(label));
          sender->selectOption(number * 4 + measure, label, false);
        }
      }
    });
  });
  sender->labeledField("protBasicLimit", "Turn off above", [&]() {
    sender->numberInput("protBasicLimit", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(7000, 2), Supla::fixed(1, 2)});
  });
  box.end();
}

bool handle(const char *key, const char *value) {
  if (strncmp(key, "protBasicKeep", 13) == 0) {
    editing = true;
    const int index = atoi(key + 13);
    if (index < 0 || index >= count) { editError = true; return true; }
    if (!keep) {
      keep = static_cast<uint8_t *>(malloc(count));
      if (!keep) { editError = true; return true; }
      memset(keep, 1, count);
    }
    keep[index] = atoi(value) != 0;
    return true;
  }
  if (strncmp(key, "protBasic", 9) != 0) return false;
  editing = true;
  if (strcmp(key, "protBasicTarget") == 0) {
    const int selected = atoi(value);
    if (selected >= 0 && selected <= 255) draft.target = selected;
  } else if (strcmp(key, "protBasicSource") == 0) {
    const int selected = atoi(value);
    if (selected >= 0 && selected <= 1023) {
      draft.source = selected / 4;
      draft.measure = selected % 4;
    }
  } else if (strcmp(key, "protBasicLimit") == 0) {
    const double parsed = atof(value) * 100;
    if (isnan(parsed) || parsed < -1000000 || parsed > 10000000) editError = true;
    else draft.limit100 = static_cast<int32_t>(round(parsed));
  } else return false;
  if (draft.target != 255 && draft.source != 255) add = true;
  return true;
}

bool save() {
  if (!editing) return true;
  uint8_t blob[2 + MAX_CHANNELS * sizeof(Record)] = {kVersion, 0};
  for (uint8_t i = 0; i < count; ++i) {
    if (keep && !keep[i]) continue;
    memcpy(blob + 2 + blob[1] * sizeof(Record), &records[i], sizeof(Record));
    ++blob[1];
  }
  if (add) {
    if (!findTarget(draft.target) || !supportedSource(draft.source, draft.measure) ||
        draft.target == draft.source || blob[1] >= MAX_CHANNELS) editError = true;
    for (uint8_t i = 0; i < blob[1]; ++i) {
      Record existing;
      memcpy(&existing, blob + 2 + i * sizeof(Record), sizeof(existing));
      if (existing.target == draft.target && existing.source == draft.source &&
          existing.measure == draft.measure) editError = true;
    }
    if (!editError) {
      memcpy(blob + 2 + blob[1] * sizeof(Record), &draft, sizeof(draft));
      ++blob[1];
    }
  }
  bool result = !editError;
  bool unchanged = result && blob[1] == count;
  for (uint8_t i = 0; unchanged && i < count; ++i)
    if (memcmp(blob + 2 + i * sizeof(Record), &records[i], sizeof(Record)))
      unchanged = false;
  if (result && !unchanged) {
    auto *cfg = Supla::Storage::ConfigInstance();
    result = cfg && (blob[1] ? cfg->setBlob(kKey, reinterpret_cast<const char *>(blob),
                                           2 + blob[1] * sizeof(Record)) :
                              (cfg->getBlobSize(kKey) < 0 || cfg->eraseKey(kKey)));
    if (result) {
      cfg->saveWithDelay(5000);
      load();
      bind();
      WebMessage::success("Output protection saved");
    }
  }
  free(keep);
  keep = nullptr;
  editing = false;
  add = false;
  editError = false;
  draft = {255, 255, Temperature, 7000};
  if (!result) WebMessage::error("Protection settings not saved");
  return result;
}
}  // namespace Basic

#ifndef SUPLA_OUTPUT_CONDITIONS
void load() { Basic::load(); }
void bind() { Basic::bind(); }
void registerOutput(uint8_t channel, Supla::ActionHandler *output) {
  Basic::registerOutput(channel, output);
}
bool hasOutputs() { return Basic::hasOutputs(); }
void send(Supla::WebSender *sender) { Basic::send(sender); }
bool handle(const char *key, const char *value) { return Basic::handle(key, value); }
bool save() { return Basic::save(); }
#endif
}  // namespace OutputProtection

#endif
