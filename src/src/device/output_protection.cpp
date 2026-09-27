#include "output_protection.h"

#ifdef SUPLA_OUTPUT_PROTECTION

#include <math.h>
#include <stdlib.h>
#include <string.h>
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

#include "device_types.h"
#include "device_config.h"
#include "../html/web_message.h"

namespace OutputProtection {
namespace {
constexpr char kKey[] = "outProtect";
constexpr uint8_t kVersion = 3;

enum Measure : uint8_t { Temperature, Current, Power, Voltage, Humidity, RelayState };
enum RuleMode : uint8_t { OffAbove, OnBelow, OnAbove, OffBelow };

bool turnsOn(uint8_t mode) { return mode == OnBelow || mode == OnAbove; }
bool tripsBelow(uint8_t mode) { return mode == OnBelow || mode == OffBelow; }

struct __attribute__((packed)) Record {
  uint8_t target;
  uint8_t source;
  uint8_t measure;
  uint8_t mode;
  int32_t limit100;
};
static_assert(sizeof(Record) == 8, "Protection record size");

struct Target {
  uint8_t channel;
  Supla::ActionHandler *output;
};

struct Binding {
  Supla::Channel *source;
  Supla::Condition *trip;
  Supla::Condition *invalid;
};

Record *records = nullptr;
uint8_t count = 0;
Target *targets = nullptr;
uint8_t targetCount = 0;
uint8_t targetCapacity = 0;
Binding *bindings = nullptr;
uint8_t *keep = nullptr;
bool editing = false;
uint8_t addModes = 0;
Record draft = {255, 255, Temperature, OffAbove, 7000};
int32_t draftOnLimit100 = 500;
bool editError = false;

bool isLightingPin(ChannelType type) {
  switch (channelBase(type)) {
    case CHANNEL_RGB_R:
    case CHANNEL_RGB_G:
    case CHANNEL_RGB_B:
    case CHANNEL_CCT_WARM:
    case CHANNEL_CCT_COLD: return true;
    default: return false;
  }
}

Target *findTarget(uint8_t channel) {
  for (uint8_t i = 0; i < targetCount; ++i)
    if (targets[i].channel == channel) return &targets[i];
  return nullptr;
}

bool supportedSource(uint8_t source, uint8_t measure) {
  auto *channel = Supla::Channel::GetByChannelNumber(source);
  if (!channel) return false;
  const auto type = channel->getChannelType();
  if (measure == Temperature)
    return type == SUPLA_CHANNELTYPE_THERMOMETER ||
           type == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR;
  if (measure == Humidity)
    return type == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR;
  if (measure == RelayState)
    return type == SUPLA_CHANNELTYPE_RELAY;
  return measure <= Voltage && type == SUPLA_CHANNELTYPE_ELECTRICITY_METER;
}

class RelayStateGetter : public Supla::ConditionGetter {
 public:
  double getValue(Supla::Element *element, bool *isValid) override {
    auto *channel = element->getChannel();
    *isValid = channel != nullptr;
    return channel && channel->getValueBool() ? 1.0 : 0.0;
  }
};

Supla::ConditionGetter *makeGetter(uint8_t measure) {
  switch (measure) {
    case Current: return EmCurrent(0);
    case Power: return EmPowerActiveW(0);
    case Voltage: return EmVoltage(0);
    case RelayState: return new RelayStateGetter();
    default: return nullptr;
  }
}

Supla::Condition *makeCondition(const Record &record, bool invalid) {
  if (record.measure == Temperature)
    return invalid ? OnInvalid() : tripsBelow(record.mode) ?
        OnLess(record.limit100 / 100.0) : OnGreater(record.limit100 / 100.0);
  if (record.measure == Humidity)
    return invalid ? OnInvalid(true) : tripsBelow(record.mode) ?
        OnLess(record.limit100 / 100.0, true) : OnGreater(record.limit100 / 100.0, true);
  Supla::ConditionGetter *getter = makeGetter(record.measure);
  if (!getter) return nullptr;
  const double limit = record.measure == RelayState ? 0.5 : record.limit100 / 100.0;
  return invalid ? OnInvalid(getter) : tripsBelow(record.mode) ?
      OnLess(limit, getter) : OnGreater(limit, getter);
}

void unbind() {
  if (!bindings) return;
  for (uint8_t i = 0; i < count; ++i) {
    Binding &binding = bindings[i];
    const uint16_t action = turnsOn(records[i].mode) ? Supla::TURN_ON : Supla::TURN_OFF;
    if (binding.source && binding.trip)
      Supla::LocalAction::DeleteAction(binding.source, binding.trip,
                                       Supla::ON_CHANGE, action);
    if (binding.source && binding.invalid)
      Supla::LocalAction::DeleteAction(binding.source, binding.invalid,
                                       Supla::ON_CHANGE, Supla::TURN_OFF);
  }
  free(bindings);
  bindings = nullptr;
}

bool fieldTarget(const char *key, const char *prefix, uint8_t *target) {
  const size_t length = strlen(prefix);
  if (strncmp(key, prefix, length) != 0 || !key[length]) return false;
  char *end = nullptr;
  unsigned long number = strtoul(key + length, &end, 10);
  if (!end || *end || number > 255) return false;
  *target = static_cast<uint8_t>(number);
  return true;
}

void targetLabel(uint8_t number, char *label, size_t capacity) {
  auto *channel = Supla::Channel::GetByChannelNumber(number);
  if (!channel) {
    snprintf(label, capacity, "Unavailable output %u", number);
    return;
  }
  const bool relay = channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY;
  int used = snprintf(label, capacity, "%s", relay ? "Relay" : "RGBCCT");
  int group = -1;
  if (!relay) {
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto &entry = config.channels[i];
      if (entry.suplaChannelNumber == number && isLightingPin(entry.type)) {
        group = entry.group;
        break;
      }
    }
  }
  bool found = false;
  for (uint8_t i = 0; i < config.channelCount && used < static_cast<int>(capacity); ++i) {
    const auto &entry = config.channels[i];
    if (relay ? (channelBase(entry.type) != CHANNEL_RELAY ||
                 entry.suplaChannelNumber != number) :
                (group < 0 || entry.group != group || !isLightingPin(entry.type)))
      continue;
    used += snprintf(label + used, capacity - used, " / GPIO %d", entry.gpio);
    found = true;
  }
  if (!found && used < static_cast<int>(capacity))
    snprintf(label + used, capacity - used, " / Expander output %u", number);
}

void formatLimit(int32_t value, char *text, size_t capacity) {
  const int32_t magnitude = value < 0 ? -value : value;
  snprintf(text, capacity, "%s%ld.%02ld", value < 0 ? "-" : "",
           static_cast<long>(magnitude / 100),
           static_cast<long>(magnitude % 100));
}
}  // namespace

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
  if (size < 2 || size > 2 + 2 * MAX_CHANNELS * static_cast<int>(sizeof(Record))) return;
  uint8_t blob[2 + 2 * MAX_CHANNELS * sizeof(Record)] = {};
  if (!cfg->getBlob(kKey, reinterpret_cast<char *>(blob), size)) return;
  if (blob[0] != kVersion || blob[1] > 2 * MAX_CHANNELS ||
      static_cast<size_t>(size) != 2 + blob[1] * sizeof(Record)) return;
  Record *next = static_cast<Record *>(malloc(blob[1] * sizeof(Record)));
  if (!next && blob[1]) return;
  uint8_t nextCount = 0;
  for (uint8_t i = 0; i < blob[1]; ++i) {
    Record record = {};
    memcpy(&record, blob + 2 + i * sizeof(Record), sizeof(record));
    if (record.measure > RelayState || record.mode > OffBelow ||
        record.limit100 < -1000000 || record.limit100 > 10000000 ||
        record.source == record.target ||
        (record.measure == RelayState && record.mode != OnAbove &&
         record.mode != OffBelow)) continue;
    bool duplicate = false;
    for (uint8_t j = 0; j < nextCount; ++j)
      if (next[j].target == record.target && next[j].source == record.source &&
          next[j].measure == record.measure && next[j].mode == record.mode)
        duplicate = true;
    if (duplicate) continue;
    next[nextCount++] = record;
  }
  unbind();
  free(records);
  records = next;
  count = nextCount;
}

void registerOutput(uint8_t channel, Supla::ActionHandler *output) {
  if (Target *target = findTarget(channel)) {
    target->output = output;
    return;
  }
  if (targetCount == targetCapacity) {
    const uint8_t capacity = targetCapacity ? targetCapacity * 2 : 4;
    Target *expanded = static_cast<Target *>(realloc(targets, capacity * sizeof(Target)));
    if (!expanded) return;
    targets = expanded;
    targetCapacity = capacity;
  }
  targets[targetCount++] = {channel, output};
}

bool hasOutputs() { return targetCount != 0 || count != 0; }

void bind() {
  unbind();
  if (!count) return;
  bindings = static_cast<Binding *>(calloc(count, sizeof(Binding)));
  if (!bindings) return;
  for (uint8_t i = 0; i < count; ++i) {
    const Record &record = records[i];
    Target *target = findTarget(record.target);
    auto *element = Supla::Element::getElementByChannelNumber(record.source);
    if (!target || !element || !supportedSource(record.source, record.measure)) continue;
    auto *source = static_cast<Supla::ElementWithChannelActions *>(element);
    Binding &binding = bindings[i];
    binding.source = source->getChannel();
    const uint16_t action = turnsOn(record.mode) ? Supla::TURN_ON : Supla::TURN_OFF;
    binding.trip = makeCondition(record, false);
    if (!turnsOn(record.mode)) binding.invalid = makeCondition(record, true);
    if (binding.trip) {
      source->addAction(action, target->output, Supla::ON_CHANGE,
                        binding.trip, true);
      binding.trip->handleAction(Supla::ON_CHANGE, action);
    }
    if (binding.invalid) {
      source->addAction(Supla::TURN_OFF, target->output, Supla::ON_CHANGE,
                        binding.invalid, true);
      binding.invalid->handleAction(Supla::ON_CHANGE, Supla::TURN_OFF);
    }
  }
}

void send(Supla::WebSender *sender) {
  if (!targetCount && !count) return;
  auto box = sender->tag("div");
  box.attr("class", "box output-protection").close();
  sender->tag("style").body(".output-protection h4+.form-field{border-top:0}");
  sender->tag("h3").body("Output protection");
  static const char *names[] = {"Temperature (C)", "Current L1 (A)",
                                "Power L1 (W)", "Voltage L1 (V)",
                                "Humidity (%RH)", "Relay state"};
  if (count) sender->tag("h4").body("Configured rules");
  else sender->tag("p").body("No rules configured");
  for (uint8_t i = 0; i < count; ++i) {
    const Record &record = records[i];
    bool shown = false;
    for (uint8_t j = 0; j < i; ++j)
      if (records[j].target == record.target && records[j].source == record.source &&
          records[j].measure == record.measure) shown = true;
    if (shown) continue;
    const Record *off = nullptr;
    const Record *on = nullptr;
    for (uint8_t j = i; j < count; ++j) {
      const Record &part = records[j];
      if (part.target == record.target && part.source == record.source &&
          part.measure == record.measure) {
        if (turnsOn(part.mode)) on = &part;
        else off = &part;
      }
    }
    char output[96], summary[192], name[24], onValue[20] = {}, offValue[20] = {};
    targetLabel(record.target, output, sizeof(output));
    if (record.measure == RelayState) {
      char source[96];
      targetLabel(record.source, source, sizeof(source));
      snprintf(summary, sizeof(summary), "%s: %s - %s%s%s",
               output, source, on ? "ON when source ON" : "",
               on && off ? " / " : "", off ? "OFF when source OFF" : "");
    } else {
      if (on) formatLimit(on->limit100, onValue, sizeof(onValue));
      if (off) formatLimit(off->limit100, offValue, sizeof(offValue));
      snprintf(summary, sizeof(summary), "%s: %s - %s%s%s%s%s",
               output, names[record.measure],
               on ? (on->mode == OnAbove ? "ON above " : "ON below ") : "", onValue,
               on && off ? " / " : "",
               off ? (off->mode == OffBelow ? "OFF below " : "OFF above ") : "", offValue);
    }
    sender->tag("h4").body(summary);
    snprintf(name, sizeof(name), "protKeep%u", i);
    sender->labeledField(name, "Rule", [&]() {
      sender->selectInput(name, name, [&]() {
        sender->selectOption(1, "Keep", true);
        sender->selectOption(0, "Remove", false);
      });
    });
  }
  sender->tag("h3").body("Add rule");
  sender->labeledField("protAddTarget", "Output", [&]() {
    sender->selectInput("protAddTarget", "protAddTarget", [&]() {
      sender->selectOption(-1, "Select output", true);
      for (uint8_t i = 0; i < targetCount; ++i) {
        char label[96];
        targetLabel(targets[i].channel, label, sizeof(label));
        sender->selectOption(targets[i].channel, label, false);
      }
    });
  });
  sender->labeledField("protAddSource", "Source", [&]() {
    sender->selectInput("protAddSource", "protAddSource", [&]() {
      sender->selectOption(-1, "Select source", true);
      for (auto *source = Supla::Channel::Begin(); source; source = source->next()) {
        const int sourceNo = source->getChannelNumber();
        if (sourceNo < 0 || sourceNo > 255) continue;
        for (uint8_t kind = Temperature; kind <= RelayState; ++kind) {
          if (!supportedSource(sourceNo, kind)) continue;
          char option[48];
          if (kind == RelayState)
            targetLabel(sourceNo, option, sizeof(option));
          else
            snprintf(option, sizeof(option), "Channel %d - %s", sourceNo, names[kind]);
          sender->selectOption(sourceNo * 8 + kind, option, false);
        }
      }
    });
  });
  sender->labeledField("protAddMode", "Rule", [&]() {
    sender->selectInput("protAddMode", "protAddMode", [&]() {
      sender->selectOption(0, "Do not add", true);
      sender->selectOption(1, "Turn off above", false);
      sender->selectOption(2, "Turn on below", false);
      sender->selectOption(3, "Turn on below and off above", false);
      sender->selectOption(4, "Turn on above and off below", false);
      sender->selectOption(5, "Turn on above / when relay ON", false);
      sender->selectOption(6, "Turn off below / when relay OFF", false);
      sender->selectOption(7, "Follow relay state", false);
    });
  });
  sender->tag("p").body("For relay sources, select a relay rule; thresholds are ignored.");
  sender->labeledField("protAddLimitOn", "ON threshold", [&]() {
    sender->numberInput("protAddLimitOn", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(500, 2), Supla::fixed(1, 2)});
  });
  sender->labeledField("protAddLimitOff", "OFF threshold", [&]() {
    sender->numberInput("protAddLimitOff", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(7000, 2), Supla::fixed(1, 2)});
  });
  box.end();
}

bool handle(const char *key, const char *value) {
  uint8_t index = 0;
  if (fieldTarget(key, "protKeep", &index)) {
    editing = true;
    if (index >= count) { editError = true; return true; }
    if (!keep) {
      keep = static_cast<uint8_t *>(malloc(count));
      if (!keep) { editError = true; return true; }
      memset(keep, 1, count);
    }
    const uint8_t selected = atoi(value) != 0;
    const Record &group = records[index];
    for (uint8_t i = 0; i < count; ++i)
      if (records[i].target == group.target && records[i].source == group.source &&
          records[i].measure == group.measure) keep[i] = selected;
    return true;
  }
  if (strncmp(key, "protAdd", 7) != 0) return false;
  editing = true;
  const char *field = key + 7;
  if (strcmp(field, "Target") == 0) {
    const int selected = atoi(value);
    if (selected >= 0 && selected <= 255) draft.target = selected;
  } else if (strcmp(field, "Source") == 0) {
    const int selected = atoi(value);
    if (selected >= 0 && selected <= 2047) {
      draft.source = selected / 8;
      draft.measure = selected % 8;
    }
  } else if (strcmp(field, "Mode") == 0) {
    const int selected = atoi(value);
    if (selected >= 0 && selected <= 7) addModes = selected;
    else editError = true;
  } else if (strcmp(field, "LimitOn") == 0 || strcmp(field, "LimitOff") == 0) {
    const double parsed = atof(value) * 100;
    if (isnan(parsed) || parsed < -1000000 || parsed > 10000000) editError = true;
    else if (strcmp(field, "LimitOn") == 0)
      draftOnLimit100 = static_cast<int32_t>(round(parsed));
    else draft.limit100 = static_cast<int32_t>(round(parsed));
  } else {
    return false;
  }
  return true;
}

bool save() {
  if (!editing) return true;
  uint8_t blob[2 + 2 * MAX_CHANNELS * sizeof(Record)] = {kVersion, 0};
  for (uint8_t i = 0; i < count; ++i) {
    if (keep && !keep[i]) continue;
    memcpy(blob + 2 + blob[1] * sizeof(Record), &records[i], sizeof(Record));
    ++blob[1];
  }
  if (addModes) {
    const bool relayRule = draft.measure == RelayState;
    const bool twoModes = addModes == 3 || addModes == 4 || addModes == 7;
    if (!findTarget(draft.target) || draft.target == draft.source ||
        (relayRule ? addModes < 5 :
         (addModes == 7 ||
          (addModes >= 4 && draft.measure != Temperature && draft.measure != Humidity))) ||
        !supportedSource(draft.source, draft.measure) ||
        blob[1] + (twoModes ? 2 : 1) > 2 * MAX_CHANNELS) editError = true;
    for (uint8_t mode = OffAbove; mode <= OffBelow; ++mode) {
      const bool selected = addModes <= 3 ? (addModes & (1 << mode)) :
          addModes == 4 || addModes == 7 ? mode >= OnAbove :
          addModes == 5 ? mode == OnAbove : mode == OffBelow;
      if (!selected) continue;
      for (uint8_t i = 0; i < blob[1]; ++i) {
        Record existing = {};
        memcpy(&existing, blob + 2 + i * sizeof(Record), sizeof(existing));
        if (existing.target == draft.target && existing.source == draft.source &&
            existing.measure == draft.measure && existing.mode == mode)
          editError = true;
      }
      if (!editError) {
        Record part = draft;
        part.mode = mode;
        if (relayRule) part.limit100 = 0;
        else if (turnsOn(mode)) part.limit100 = draftOnLimit100;
        memcpy(blob + 2 + blob[1] * sizeof(Record), &part, sizeof(part));
        ++blob[1];
      }
    }
  }
  for (uint8_t i = 0; i < blob[1]; ++i) {
    Record first = {};
    memcpy(&first, blob + 2 + i * sizeof(Record), sizeof(first));
    if (!turnsOn(first.mode)) continue;
    for (uint8_t j = 0; j < blob[1]; ++j) {
      Record second = {};
      memcpy(&second, blob + 2 + j * sizeof(Record), sizeof(second));
      if (second.target == first.target && second.source == first.source &&
          second.measure == first.measure && !turnsOn(second.mode) &&
          (first.measure != RelayState && (first.mode == OnBelow ?
              (second.mode != OffAbove || first.limit100 >= second.limit100) :
              (second.mode != OffBelow || first.limit100 <= second.limit100))))
        editError = true;
    }
  }
  bool result = !editError;
  bool unchanged = result && blob[1] == count;
  if (unchanged) {
    for (uint8_t i = 0; i < count; ++i) {
      if (memcmp(blob + 2 + i * sizeof(Record), &records[i], sizeof(Record))) {
        unchanged = false;
        break;
      }
    }
  }
  if (!unchanged) {
    auto *cfg = Supla::Storage::ConfigInstance();
    if (!cfg) result = false;
    else if (result) {
      result = blob[1] ? cfg->setBlob(kKey, reinterpret_cast<const char *>(blob),
                                    2 + blob[1] * sizeof(Record)) :
                         (cfg->getBlobSize(kKey) < 0 || cfg->eraseKey(kKey));
      if (result) {
        cfg->saveWithDelay(5000);
        load();
        bind();
        WebMessage::success("Output protection saved");
      }
    }
  }
  free(keep);
  keep = nullptr;
  editing = false;
  addModes = 0;
  draft = {255, 255, Temperature, OffAbove, 7000};
  draftOnLimit100 = 500;
  editError = false;
  if (!result) WebMessage::error("Protection settings not saved");
  return result;
}
}  // namespace OutputProtection

#endif
