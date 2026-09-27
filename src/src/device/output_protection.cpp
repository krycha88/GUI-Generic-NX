#include "output_protection.h"

#if defined(SUPLA_OUTPUT_PROTECTION) && defined(SUPLA_OUTPUT_CONDITIONS)

#include <math.h>
#include <new>
#include <stdlib.h>
#include <string.h>
#include <supla/action_handler.h>
#include <supla/actions.h>
#include <supla/channels/channel.h>
#include <supla/condition.h>
#include <supla/condition_getter.h>
#include <supla/control/button.h>
#include <supla/element.h>
#include <supla/element_with_channel_actions.h>
#include <supla/events.h>
#include <supla/local_action.h>
#include <supla/network/web_sender.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

#include "device_types.h"
#include "device_config.h"
#ifdef SUPLA_BUTTON
#include "channel_manager.h"
extern ChannelManager cm;
#endif
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
#include "../io_expander/io_expander.h"
#endif
#include "../html/web_message.h"

namespace OutputProtection {
namespace {
constexpr char kKey[] = "outConds";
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

struct __attribute__((packed)) TimedRecord {
  uint8_t target;
  uint8_t source;
  uint8_t measurementSource;
  uint8_t measure;
  uint8_t flags;
  uint16_t delaySeconds;
  int32_t limit100;
};
static_assert(sizeof(TimedRecord) == 11, "Timed rule record size");
constexpr uint8_t kTriggerOn = 1;
constexpr uint8_t kActionOn = 2;
constexpr uint8_t kMeasureAbove = 4;
constexpr uint8_t kButtonEventShift = 3;
constexpr uint8_t kButtonEventMask = 0x38;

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
Target *&targets = Basic::targetsRef();
uint8_t &targetCount = Basic::targetCountRef();
Binding *bindings = nullptr;
TimedRecord *timedRecords = nullptr;
uint8_t timedCount = 0;
uint8_t *keep = nullptr;
uint8_t *timedKeep = nullptr;
bool editing = false;
uint8_t addModes = 0;
bool addTimed = false;
Record draft = {255, 255, Temperature, OffAbove, 7000};
TimedRecord timedDraft = {255, 255, 255, Humidity, kTriggerOn, 120, 5500};
int32_t draftOnLimit100 = 500;
bool editError = false;

struct TimedBinding : public Supla::ActionHandler {
  Supla::Channel *source = nullptr;
  Supla::Control::Button *button = nullptr;
  Supla::Channel *measurement = nullptr;
  Supla::Element *measurementElement = nullptr;
  Supla::ConditionGetter *getter = nullptr;
  Supla::Condition *on = nullptr;
  Supla::Condition *off = nullptr;
  Supla::ActionHandler *output = nullptr;
  uint32_t startTick = 0;
  uint32_t delayTicks = 0;
  int32_t limit100 = 0;
  uint8_t measure = Humidity;
  uint8_t flags = 0;
  uint16_t buttonEvent = 0;
  bool waiting = false;

  void handleAction(int event, int action) override;
};

class TimedCoordinator : public Supla::Element {
 public:
  void onTimer() override { ++ticks; }
  void iterateAlways() override;
  volatile uint32_t ticks = 0;
};

TimedCoordinator *timing = nullptr;
TimedBinding *timedBindings = nullptr;

Supla::Control::Button *findButton(uint8_t channel) {
#ifdef SUPLA_BUTTON
  if (auto *button = cm.getButtonByChannelNumber(channel)) return button;
#endif
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
  return Supla::IoExpander::getButtonByChannelNumber(channel);
#else
  (void)channel;
  return nullptr;
#endif
}

uint16_t buttonEvent(uint8_t flags) {
  switch ((flags & kButtonEventMask) >> kButtonEventShift) {
    case 1: return Supla::ON_CLICK_1;
    case 2: return Supla::ON_PRESS;
    case 3: return Supla::ON_RELEASE;
    case 4: return Supla::ON_HOLD;
    default: return 0;
  }
}

const char *triggerLabel(uint8_t flags) {
  switch ((flags & kButtonEventMask) >> kButtonEventShift) {
    case 1: return "Pressing 1x";
    case 2: return "press";
    case 3: return "release";
    case 4: return "hold";
    default: return flags & kTriggerOn ? "ON" : "OFF";
  }
}

bool timedConditionMet(const TimedBinding &binding) {
  if (!binding.measurement) return true;
  bool valid = true;
  double value = 0;
  if (binding.measure == Temperature)
    value = binding.measurement->getValueDoubleFirst();
  else if (binding.measure == Humidity)
    value = binding.measurement->getValueDoubleSecond();
  else if (binding.getter)
    value = binding.getter->getValue(binding.measurementElement, &valid);
  else
    valid = false;
  if (binding.measure == Temperature && value < -273.15) valid = false;
  if (binding.measure == Humidity && value < 0) valid = false;
  return valid && !isnan(value) &&
         ((binding.flags & kMeasureAbove) ? value * 100 > binding.limit100 :
                                            value * 100 < binding.limit100);
}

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
  return Basic::findTarget(channel);
}

void TimedBinding::handleAction(int, int action) {
  if (!output || !timing) return;
  if (action == Supla::TURN_ON) {
    startTick = timing->ticks;
    waiting = true;
  } else if (action == Supla::TURN_OFF) {
    waiting = false;
  }
}

void TimedCoordinator::iterateAlways() {
  if (!timedBindings) return;
  for (uint8_t i = 0; i < timedCount; ++i) {
    TimedBinding &binding = timedBindings[i];
    if (!binding.waiting) continue;
    if (binding.source &&
        binding.source->getValueBool() != static_cast<bool>(binding.flags & kTriggerOn)) {
      binding.waiting = false;
      continue;
    }
    if (ticks - binding.startTick < binding.delayTicks ||
        !timedConditionMet(binding)) continue;
    binding.waiting = false;
    binding.output->handleAction(Supla::ON_CHANGE,
                                 binding.flags & kActionOn ? Supla::TURN_ON : Supla::TURN_OFF);
  }
}

void unbindTimed() {
  if (!timedBindings) return;
  for (uint8_t i = 0; i < timedCount; ++i) {
    TimedBinding &binding = timedBindings[i];
    if (binding.source && binding.on)
      Supla::LocalAction::DeleteAction(binding.source, binding.on,
                                       Supla::ON_CHANGE, Supla::TURN_ON);
    if (binding.source && binding.off)
      Supla::LocalAction::DeleteAction(binding.source, binding.off,
                                       Supla::ON_CHANGE, Supla::TURN_OFF);
    if (binding.button)
      Supla::LocalAction::DeleteAction(binding.button, &binding,
                                       binding.buttonEvent, Supla::TURN_ON);
    delete binding.getter;
  }
  delete[] timedBindings;
  timedBindings = nullptr;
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
    return type == SUPLA_CHANNELTYPE_RELAY ||
           type == SUPLA_CHANNELTYPE_BINARYSENSOR;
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
  delete[] bindings;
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
    snprintf(label, capacity, "Unavailable output [%u]", number);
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

void stateSourceLabel(uint8_t number, char *label, size_t capacity) {
  auto *channel = Supla::Channel::GetByChannelNumber(number);
  if (channel && channel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER)
    measurementLabel(number, "Button", label, capacity);
  else if (channel && channel->getChannelType() == SUPLA_CHANNELTYPE_BINARYSENSOR)
    measurementLabel(number, "Binary input", label, capacity);
  else
    targetLabel(number, label, capacity);
}

void formatLimit(int32_t value, char *text, size_t capacity) {
  const int32_t magnitude = value < 0 ? -value : value;
  snprintf(text, capacity, "%s%ld.%02ld", value < 0 ? "-" : "",
           static_cast<long>(magnitude / 100),
           static_cast<long>(magnitude % 100));
}
}  // namespace

void load() {
  Basic::load();
  if (!timing) timing = new (std::nothrow) TimedCoordinator();
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  const int size = cfg->getBlobSize(kKey);
  if (size < 0) {
    unbind();
    unbindTimed();
    free(records);
    free(timedRecords);
    records = nullptr;
    timedRecords = nullptr;
    count = 0;
    timedCount = 0;
    return;
  }
  if (size < 3 || size > 3 + 2 * MAX_CHANNELS * static_cast<int>(sizeof(Record)) +
                          MAX_CHANNELS * static_cast<int>(sizeof(TimedRecord))) return;
  uint8_t blob[3 + 2 * MAX_CHANNELS * sizeof(Record) + MAX_CHANNELS * sizeof(TimedRecord)] = {};
  if (!cfg->getBlob(kKey, reinterpret_cast<char *>(blob), size)) return;
  if (blob[0] != kVersion || blob[1] > 2 * MAX_CHANNELS || blob[2] > MAX_CHANNELS ||
      static_cast<size_t>(size) != 3 + blob[1] * sizeof(Record) +
                                   blob[2] * sizeof(TimedRecord)) return;
  Record *next = static_cast<Record *>(malloc(blob[1] * sizeof(Record)));
  if (!next && blob[1]) return;
  TimedRecord *nextTimed = static_cast<TimedRecord *>(malloc(blob[2] * sizeof(TimedRecord)));
  if (!nextTimed && blob[2]) { free(next); return; }
  uint8_t nextCount = 0;
  for (uint8_t i = 0; i < blob[1]; ++i) {
    Record record = {};
    memcpy(&record, blob + 3 + i * sizeof(Record), sizeof(record));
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
  uint8_t nextTimedCount = 0;
  for (uint8_t i = 0; i < blob[2]; ++i) {
    TimedRecord record;
    memcpy(&record, blob + 3 + blob[1] * sizeof(Record) +
                   i * sizeof(TimedRecord), sizeof(record));
    if (record.delaySeconds > 3600 || record.flags > 39 ||
        record.limit100 < -1000000 || record.limit100 > 10000000 ||
        (record.measurementSource != 255 && record.measure > Humidity)) continue;
    nextTimed[nextTimedCount++] = record;
  }
  unbind();
  unbindTimed();
  free(records);
  free(timedRecords);
  records = next;
  timedRecords = nextTimed;
  count = nextCount;
  timedCount = nextTimedCount;
}

void registerOutput(uint8_t channel, Supla::ActionHandler *output) {
  Basic::registerOutput(channel, output);
}

bool hasOutputs() { return Basic::hasOutputs() || count != 0 || timedCount != 0; }

void bind() {
  Basic::bind();
  unbind();
  unbindTimed();
  if (count) bindings = new (std::nothrow) Binding[count];
  if (count && !bindings) return;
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
    if (record.measure == Current && record.mode == OffAbove && outputChannel &&
        outputChannel->getChannelType() == SUPLA_CHANNELTYPE_RELAY)
      binding.target = outputChannel;
    const uint16_t action = turnsOn(record.mode) ? Supla::TURN_ON : Supla::TURN_OFF;
    binding.trip = makeCondition(record, false);
    if (!turnsOn(record.mode)) binding.invalid = makeCondition(record, true);
    if (binding.trip) {
      source->addAction(action, &binding, Supla::ON_CHANGE,
                        binding.trip, true);
      binding.trip->handleAction(Supla::ON_CHANGE, action);
    }
    if (binding.invalid) {
      source->addAction(Supla::TURN_OFF, target->output, Supla::ON_CHANGE,
                        binding.invalid, true);
      binding.invalid->handleAction(Supla::ON_CHANGE, Supla::TURN_OFF);
    }
  }
  if (!timedCount || !timing) return;
  timedBindings = new (std::nothrow) TimedBinding[timedCount];
  if (!timedBindings) return;
  for (uint8_t i = 0; i < timedCount; ++i) {
    const TimedRecord &record = timedRecords[i];
    Target *target = findTarget(record.target);
    auto *sourceChannel = Supla::Channel::GetByChannelNumber(record.source);
    const bool isButton = sourceChannel &&
        sourceChannel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER;
    auto *button = isButton ? findButton(record.source) : nullptr;
    auto *element = isButton ? nullptr :
        Supla::Element::getElementByChannelNumber(record.source);
    auto *measurement = record.measurementSource == 255 ? nullptr :
                        Supla::Channel::GetByChannelNumber(record.measurementSource);
    if (!target || (isButton ? (!button || !buttonEvent(record.flags)) :
                    (!element || !supportedSource(record.source, RelayState) ||
                     buttonEvent(record.flags))) ||
        (record.measurementSource != 255 &&
         (!measurement || !supportedSource(record.measurementSource, record.measure)))) continue;
    TimedBinding &binding = timedBindings[i];
    binding.source = isButton ? nullptr : sourceChannel;
    binding.button = button;
    binding.measurement = measurement;
    binding.measurementElement = measurement ?
        Supla::Element::getElementByChannelNumber(record.measurementSource) : nullptr;
    binding.measure = record.measure;
    binding.flags = record.flags;
    if (measurement && record.measure != Temperature && record.measure != Humidity)
      binding.getter = makeGetter(record.measure);
    binding.output = target->output;
    binding.delayTicks = static_cast<uint32_t>(record.delaySeconds) * 100;
    binding.limit100 = record.limit100;
    if (button) {
      binding.buttonEvent = buttonEvent(record.flags);
      button->addAction(Supla::TURN_ON, &binding, binding.buttonEvent, true);
    } else {
      auto *source = static_cast<Supla::ElementWithChannelActions *>(element);
      binding.on = (record.flags & kTriggerOn) ?
          OnGreater(0.5, new RelayStateGetter()) : OnLess(0.5, new RelayStateGetter());
      binding.off = (record.flags & kTriggerOn) ?
          OnLess(0.5, new RelayStateGetter()) : OnGreater(0.5, new RelayStateGetter());
      source->addAction(Supla::TURN_ON, &binding, Supla::ON_CHANGE, binding.on, true);
      source->addAction(Supla::TURN_OFF, &binding, Supla::ON_CHANGE, binding.off, true);
    }
  }
}

void send(Supla::WebSender *sender) {
  Basic::send(sender);
  if (!targetCount && !count && !timedCount) return;
  auto box = sender->tag("div");
  box.attr("class", "box output-protection").close();
  sender->tag("style").body(
      ".output-protection h4+.form-field{border-top:0}"
      ".output-protection .saved-action p{margin:0;line-height:1.4}"
      ".output-protection .saved-action .form-field{border-top:0;"
      "border-bottom:1px solid #00d150}"
      ".output-protection .saved-action+.saved-action{margin-top:1em}");
  sender->tag("h3").body("Advanced output conditions");
  static const char *names[] = {"Temperature (C)", "Current L1 (A)",
                                "Power L1 (W)", "Voltage L1 (V)",
                                "Humidity (%RH)", "Source state"};
  sender->tag("h4").body("Threshold or source state");
  if (!count) sender->tag("p").body("No threshold or state rules configured");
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
    auto rule = sender->tag("div");
    rule.attr("class", "saved-action").close();
    char output[96], source[96], summary[192], name[24], value[20];
    targetLabel(record.target, output, sizeof(output));
    snprintf(summary, sizeof(summary), "Output: %s", output);
    sender->tag("p").body(summary);
    if (record.measure == RelayState)
      stateSourceLabel(record.source, source, sizeof(source));
    else
      measurementLabel(record.source, names[record.measure], source, sizeof(source));
    snprintf(summary, sizeof(summary), "Source: %s", source);
    sender->tag("p").body(summary);
    if (on) {
      if (record.measure == RelayState)
        snprintf(summary, sizeof(summary), "Action: turn ON when source ON");
      else {
        formatLimit(on->limit100, value, sizeof(value));
        snprintf(summary, sizeof(summary), "Action: turn ON %s %s",
                 on->mode == OnAbove ? "above" : "below", value);
      }
      sender->tag("p").body(summary);
    }
    if (off) {
      if (record.measure == RelayState)
        snprintf(summary, sizeof(summary), "Action: turn OFF when source OFF");
      else {
        formatLimit(off->limit100, value, sizeof(value));
        snprintf(summary, sizeof(summary), "Action: turn OFF %s %s",
                 off->mode == OffBelow ? "below" : "above", value);
      }
      sender->tag("p").body(summary);
    }
    snprintf(name, sizeof(name), "protKeep%u", i);
    sender->labeledField(name, "Rule", [&]() {
      sender->selectInput(name, name, [&]() {
        sender->selectOption(1, "Keep", true);
        sender->selectOption(0, "Remove", false);
      });
    });
    rule.end();
  }
  sender->tag("h4").body("Add rule");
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
          char option[96];
          if (kind == RelayState)
            stateSourceLabel(sourceNo, option, sizeof(option));
          else
            measurementLabel(sourceNo, names[kind], option, sizeof(option));
          sender->selectOption(sourceNo * 8 + kind, option, false);
        }
      }
    });
  });
  sender->labeledField("protAddMode", "Rule", [&]() {
    sender->selectInput("protAddMode", "protAddMode", [&]() {
      sender->selectOption(0, "Do not add", true);
      sender->selectOption(2, "Turn on below", false);
      sender->selectOption(3, "Turn on below and off above", false);
      sender->selectOption(4, "Turn on above and off below", false);
      sender->selectOption(5, "Turn on above / when source ON", false);
      sender->selectOption(6, "Turn off below / when source OFF", false);
      sender->selectOption(7, "Follow source state", false);
    });
  });
  sender->tag("p").body("For relay or binary input sources, select a state rule; thresholds are ignored.");
  sender->labeledField("protAddLimitOn", "ON threshold", [&]() {
    sender->numberInput("protAddLimitOn", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(500, 2), Supla::fixed(1, 2)});
  });
  sender->labeledField("protAddLimitOff", "OFF threshold", [&]() {
    sender->numberInput("protAddLimitOff", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(7000, 2), Supla::fixed(1, 2)});
  });
  sender->tag("h4").body("Delayed action");
  if (!timedCount) sender->tag("p").body("No delayed actions configured");
  for (uint8_t i = 0; i < timedCount; ++i) {
    auto rule = sender->tag("div");
    rule.attr("class", "saved-action").close();
    char output[96], source[96], summary[192], name[24];
    targetLabel(timedRecords[i].target, output, sizeof(output));
    stateSourceLabel(timedRecords[i].source, source, sizeof(source));
    snprintf(summary, sizeof(summary), "Output: %s", output);
    sender->tag("p").body(summary);
    snprintf(summary, sizeof(summary), "Trigger: %s -> %s", source,
             triggerLabel(timedRecords[i].flags));
    sender->tag("p").body(summary);
    snprintf(summary, sizeof(summary), "Action: turn %s after at least %u s",
             timedRecords[i].flags & kActionOn ? "ON" : "OFF",
             timedRecords[i].delaySeconds);
    sender->tag("p").body(summary);
    if (timedRecords[i].measurementSource != 255) {
      char measurement[96], limit[20];
      measurementLabel(timedRecords[i].measurementSource,
                       names[timedRecords[i].measure], measurement,
                       sizeof(measurement));
      formatLimit(timedRecords[i].limit100, limit, sizeof(limit));
      snprintf(summary, sizeof(summary), "Condition: %s %s %s", measurement,
               timedRecords[i].flags & kMeasureAbove ? "above" : "below", limit);
      sender->tag("p").body(summary);
    }
    snprintf(name, sizeof(name), "protTimeKeep%u", i);
    sender->labeledField(name, "Rule", [&]() {
      sender->selectInput(name, name, [&]() {
        sender->selectOption(1, "Keep", true);
        sender->selectOption(0, "Remove", false);
      });
    });
    rule.end();
  }
  sender->tag("h4").body("Add rule");
  sender->labeledField("protTimeTarget", "Output", [&]() {
    sender->selectInput("protTimeTarget", "protTimeTarget", [&]() {
      sender->selectOption(-1, "Select output", true);
      for (uint8_t i = 0; i < targetCount; ++i) {
        char label[96];
        targetLabel(targets[i].channel, label, sizeof(label));
        sender->selectOption(targets[i].channel, label, false);
      }
    });
  });
  sender->labeledField("protTimeSource", "Source", [&]() {
    sender->selectInput("protTimeSource", "protTimeSource", [&]() {
      sender->selectOption(-1, "Select relay, binary input or button", true);
      for (auto *source = Supla::Channel::Begin(); source; source = source->next()) {
        const int sourceNo = source->getChannelNumber();
        if (sourceNo < 0 || sourceNo >= 255 ||
            (!supportedSource(sourceNo, RelayState) &&
             !(source->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER &&
               findButton(sourceNo)))) continue;
        char label[96];
        stateSourceLabel(sourceNo, label, sizeof(label));
        sender->selectOption(sourceNo, label, false);
      }
    });
  });
  sender->labeledField("protTimeTrigger", "Trigger", [&]() {
    sender->selectInput("protTimeTrigger", "protTimeTrigger", [&]() {
      sender->selectOption(1, "Source ON", true);
      sender->selectOption(0, "Source OFF", false);
      sender->selectOption(2, "Button: Pressing 1x", false);
      sender->selectOption(3, "Button: press", false);
      sender->selectOption(4, "Button: release", false);
      sender->selectOption(5, "Button: hold", false);
    });
  });
  sender->tag("p").body("Choose a source state for relays and binary inputs, or an event for buttons.");
  sender->labeledField("protTimeDelay", "Delay (s)", [&]() {
    sender->numberInput("protTimeDelay", {Supla::fixed(0, 0),
        Supla::fixed(3600, 0), Supla::fixed(120, 0), Supla::fixed(1, 0)});
  });
  sender->labeledField("protTimeAction", "Then set output", [&]() {
    sender->selectInput("protTimeAction", "protTimeAction", [&]() {
      sender->selectOption(0, "OFF", true);
      sender->selectOption(1, "ON", false);
    });
  });
  sender->labeledField("protTimeMeasure", "Optional measurement", [&]() {
    sender->selectInput("protTimeMeasure", "protTimeMeasure", [&]() {
      sender->selectOption(-1, "No measurement condition", true);
      for (auto *source = Supla::Channel::Begin(); source; source = source->next()) {
        const int sourceNo = source->getChannelNumber();
        if (sourceNo < 0 || sourceNo >= 255) continue;
        for (uint8_t kind = Temperature; kind <= Humidity; ++kind) {
          if (!supportedSource(sourceNo, kind)) continue;
          char label[96];
          measurementLabel(sourceNo, names[kind], label, sizeof(label));
          sender->selectOption(sourceNo * 8 + kind, label, false);
        }
      }
    });
  });
  sender->labeledField("protTimeCompare", "Measurement condition", [&]() {
    sender->selectInput("protTimeCompare", "protTimeCompare", [&]() {
      sender->selectOption(0, "Below", true);
      sender->selectOption(1, "Above", false);
    });
  });
  sender->labeledField("protTimeLimit", "Measurement threshold", [&]() {
    sender->numberInput("protTimeLimit", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(55, 0), Supla::fixed(1, 2)});
  });
  box.end();
}

bool handle(const char *key, const char *value) {
  if (Basic::handle(key, value)) return true;
  uint8_t index = 0;
  if (fieldTarget(key, "protTimeKeep", &index)) {
    editing = true;
    if (index >= timedCount) { editError = true; return true; }
    if (!timedKeep) {
      timedKeep = static_cast<uint8_t *>(malloc(timedCount));
      if (!timedKeep) { editError = true; return true; }
      memset(timedKeep, 1, timedCount);
    }
    timedKeep[index] = atoi(value) != 0;
    return true;
  }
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
  if (strncmp(key, "protTime", 8) == 0) {
    editing = true;
    const char *field = key + 8;
    const int selected = atoi(value);
    if (strcmp(field, "Target") == 0) {
      if (selected >= 0 && selected < 255) timedDraft.target = selected;
    } else if (strcmp(field, "Source") == 0) {
      if (selected >= 0 && selected < 255) timedDraft.source = selected;
    } else if (strcmp(field, "Measure") == 0) {
      if (selected == -1) timedDraft.measurementSource = 255;
      else if (selected >= 0 && selected < 255 * 8 && selected % 8 <= Humidity) {
        timedDraft.measurementSource = selected / 8;
        timedDraft.measure = selected % 8;
      } else editError = true;
    } else if (strcmp(field, "Trigger") == 0 || strcmp(field, "Action") == 0 ||
               strcmp(field, "Compare") == 0) {
      if (strcmp(field, "Trigger") == 0 && (selected < 0 || selected > 5))
        editError = true;
      else if (strcmp(field, "Trigger") != 0 && selected != 0 && selected != 1)
        editError = true;
      else {
        const uint8_t mask = strcmp(field, "Trigger") == 0 ? kTriggerOn :
                             strcmp(field, "Action") == 0 ? kActionOn : kMeasureAbove;
        if (strcmp(field, "Trigger") == 0)
          timedDraft.flags = (timedDraft.flags & ~(kTriggerOn | kButtonEventMask)) |
                             (selected == 1 ? kTriggerOn : 0) |
                             (selected >= 2 ? (selected - 1) << kButtonEventShift : 0);
        else
          timedDraft.flags = (timedDraft.flags & ~mask) | (selected ? mask : 0);
      }
    } else if (strcmp(field, "Delay") == 0) {
      if (selected >= 0 && selected <= 3600) timedDraft.delaySeconds = selected;
      else editError = true;
    } else if (strcmp(field, "Limit") == 0) {
      const double parsed = atof(value) * 100;
      if (isnan(parsed) || parsed < -1000000 || parsed > 10000000) editError = true;
      else timedDraft.limit100 = static_cast<int32_t>(round(parsed));
    } else return false;
    addTimed = timedDraft.target != 255 && timedDraft.source != 255;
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
  const bool basicResult = Basic::save();
  if (!editing) return basicResult;
  const char *timedError = nullptr;
  uint8_t blob[3 + 2 * MAX_CHANNELS * sizeof(Record) + MAX_CHANNELS * sizeof(TimedRecord)] = {kVersion, 0, 0};
  for (uint8_t i = 0; i < count; ++i) {
    if (keep && !keep[i]) continue;
    memcpy(blob + 3 + blob[1] * sizeof(Record), &records[i], sizeof(Record));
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
        memcpy(&existing, blob + 3 + i * sizeof(Record), sizeof(existing));
        if (existing.target == draft.target && existing.source == draft.source &&
            existing.measure == draft.measure && existing.mode == mode)
          editError = true;
      }
      if (!editError) {
        Record part = draft;
        part.mode = mode;
        if (relayRule) part.limit100 = 0;
        else if (turnsOn(mode)) part.limit100 = draftOnLimit100;
        memcpy(blob + 3 + blob[1] * sizeof(Record), &part, sizeof(part));
        ++blob[1];
      }
    }
  }
  for (uint8_t i = 0; i < blob[1]; ++i) {
    Record first = {};
    memcpy(&first, blob + 3 + i * sizeof(Record), sizeof(first));
    if (!turnsOn(first.mode)) continue;
    for (uint8_t j = 0; j < blob[1]; ++j) {
      Record second = {};
      memcpy(&second, blob + 3 + j * sizeof(Record), sizeof(second));
      if (second.target == first.target && second.source == first.source &&
          second.measure == first.measure && !turnsOn(second.mode) &&
          (first.measure != RelayState && (first.mode == OnBelow ?
              (second.mode != OffAbove || first.limit100 >= second.limit100) :
              (second.mode != OffBelow || first.limit100 <= second.limit100))))
        editError = true;
    }
  }
  for (uint8_t i = 0; i < timedCount; ++i) {
    if (timedKeep && !timedKeep[i]) continue;
    memcpy(blob + 3 + blob[1] * sizeof(Record) + blob[2] * sizeof(TimedRecord),
           &timedRecords[i], sizeof(TimedRecord));
    ++blob[2];
  }
  if (addTimed) {
    auto *sourceChannel = Supla::Channel::GetByChannelNumber(timedDraft.source);
    const bool isButton = sourceChannel &&
        sourceChannel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER;
    if (!findTarget(timedDraft.target) ||
        (isButton ? (!findButton(timedDraft.source) || !buttonEvent(timedDraft.flags)) :
                    (!supportedSource(timedDraft.source, RelayState) ||
                     buttonEvent(timedDraft.flags))) ||
        (timedDraft.measurementSource != 255 &&
         (timedDraft.measure > Humidity ||
          !supportedSource(timedDraft.measurementSource, timedDraft.measure))) ||
        timedDraft.delaySeconds > 3600 ||
        blob[2] >= MAX_CHANNELS)
      timedError = "Delayed action: invalid output, source or measurement";
    for (uint8_t i = 0; i < blob[2]; ++i) {
      TimedRecord existing;
      memcpy(&existing, blob + 3 + blob[1] * sizeof(Record) +
                         i * sizeof(TimedRecord), sizeof(existing));
      if (existing.target == timedDraft.target && existing.source == timedDraft.source &&
          existing.flags == timedDraft.flags)
        timedError = "Delayed action: this source and action already have a rule";
    }
    if (timedError) editError = true;
    if (!editError) {
      memcpy(blob + 3 + blob[1] * sizeof(Record) + blob[2] * sizeof(TimedRecord),
             &timedDraft, sizeof(TimedRecord));
      ++blob[2];
    }
  }
  bool result = !editError && basicResult;
  bool unchanged = result && blob[1] == count && blob[2] == timedCount;
  if (unchanged) {
    for (uint8_t i = 0; i < count; ++i) {
      if (memcmp(blob + 3 + i * sizeof(Record), &records[i], sizeof(Record))) {
        unchanged = false;
        break;
      }
    }
    for (uint8_t i = 0; unchanged && i < timedCount; ++i)
      if (memcmp(blob + 3 + count * sizeof(Record) + i * sizeof(TimedRecord),
                 &timedRecords[i], sizeof(TimedRecord))) unchanged = false;
  }
  if (!unchanged) {
    auto *cfg = Supla::Storage::ConfigInstance();
    if (!cfg) result = false;
    else if (result) {
      result = (blob[1] || blob[2]) ?
                   cfg->setBlob(kKey, reinterpret_cast<const char *>(blob),
                                3 + blob[1] * sizeof(Record) +
                                    blob[2] * sizeof(TimedRecord)) :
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
  free(timedKeep);
  timedKeep = nullptr;
  editing = false;
  addModes = 0;
  addTimed = false;
  draft = {255, 255, Temperature, OffAbove, 7000};
  timedDraft = {255, 255, 255, Humidity, kTriggerOn, 120, 5500};
  draftOnLimit100 = 500;
  editError = false;
  if (!result) WebMessage::error(timedError ? timedError : "Protection settings not saved");
  return result;
}
}  // namespace OutputProtection

#endif
