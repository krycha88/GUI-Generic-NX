// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "output_protection.h"
#include "../language/language.h"
#include "../network/flash_web.h"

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
#ifdef SUPLA_SDM
#include "../sensor/sdm.h"
#endif
#ifdef SUPLA_VIRTUAL_RELAY
#include "virtual_relays.h"
#endif
#ifdef SUPLA_ZIGBEE
#include "../zigbee/zigbee_bridge.h"
#endif
#ifdef SUPLA_BUTTON
#include "channel_manager.h"
extern ChannelManager cm;
#endif
#ifdef SUPLA_IO_EXPANDER
#include "../io_expander/io_expander.h"
#endif
#include "../html/web_message.h"

namespace OutputProtection {
namespace {
constexpr char kKey[] = "outConds";
constexpr uint8_t kVersion = 4;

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
  uint16_t delaySeconds;
};
static_assert(sizeof(Record) == 10, "Protection record size");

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
  Supla::Control::Button *button = nullptr;
  Supla::LocalAction *zigbeeAction = nullptr;
  Supla::Channel *measurement = nullptr;
  Supla::Element *measurementElement = nullptr;
  Supla::ConditionGetter *getter = nullptr;
  Supla::Condition *trigger = nullptr;
  Supla::Condition *cancel = nullptr;
  Supla::Condition *invalid = nullptr;
  Supla::Channel *target = nullptr;
  Supla::ActionHandler *output = nullptr;
  uint32_t startTick = 0;
  uint32_t delayTicks = 0;
  int32_t limit100 = 0;
  uint16_t buttonEvent = 0;
  uint8_t measure = Temperature;
  uint8_t action = Supla::TURN_OFF;
  bool above = false;
  bool stateSource = false;
  bool triggerOn = false;
  bool immediate = false;
  bool waiting = false;

  void handleAction(int event, int action) override;
  void execute(int event);
  bool conditionMet() const;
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
struct RuleDraft {
  uint8_t target = 255;
  uint8_t source = 255;
  uint8_t kind = 255;
  uint8_t trigger = 0;
  uint8_t action = 0;
  uint8_t gateSource = 255;
  uint8_t gateMeasure = Humidity;
  uint8_t gateAbove = 0;
  uint16_t delaySeconds = 0;
  int32_t threshold100 = 5500;
  int32_t gateLimit100 = 5500;
};
RuleDraft ruleDraft;
bool addRule = false;
bool editError = false;

class TimedCoordinator : public Supla::Element {
 public:
  void onTimer() override { ++ticks; }
  void iterateAlways() override;
  volatile uint32_t ticks = 0;
};

TimedCoordinator *timing = nullptr;

Supla::Control::Button *findButton(uint8_t channel) {
#ifdef SUPLA_BUTTON
  if (auto *button = cm.getButtonByChannelNumber(channel)) return button;
#endif
#ifdef SUPLA_IO_EXPANDER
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
    case 5: return Supla::ON_CLICK_2;
    default: return 0;
  }
}

const char *triggerLabel(uint8_t flags) {
  switch ((flags & kButtonEventMask) >> kButtonEventShift) {
    case 1: return PSTR(S_PRESSING_1X);
    case 2: return PSTR(S_PRESS);
    case 3: return PSTR(S_RELEASE);
    case 4: return PSTR(S_HOLD);
    case 5: return PSTR(S_PRESSING_2X);
    default: return flags & kTriggerOn ? PSTR("ON") : PSTR("OFF");
  }
}

Supla::LocalAction *findZigbeeAction(uint8_t channel) {
#ifdef SUPLA_ZIGBEE
  return ZigbeeBridge::actionSource(channel);
#else
  (void)channel;
  return nullptr;
#endif
}

bool measurementMet(Supla::Channel *measurement, Supla::Element *element,
                    Supla::ConditionGetter *getter, uint8_t measure,
                    int32_t limit100, bool above) {
  if (!measurement) return true;
#ifdef SUPLA_SDM
  if (!measurement->isStateOnline() && Sdm::findByChannel(measurement->getChannelNumber()))
    return false;
#endif
  bool valid = true;
  double value = 0;
  if (measure == Temperature)
    value = measurement->getValueDoubleFirst();
  else if (measure == Humidity)
    value = measurement->getValueDoubleSecond();
  else if (getter)
    value = getter->getValue(element, &valid);
  else
    valid = false;
  if (measure == Temperature && value < -273.15) valid = false;
  if (measure == Humidity && value < 0) valid = false;
  return valid && !isnan(value) &&
         (above ? value * 100 > limit100 : value * 100 < limit100);
}

bool isLightingPin(ChannelType type) {
  switch (type) {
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

void Binding::execute(int event) {
  if (target && action == Supla::TURN_OFF)
    target->setRelayOvercurrentCutOff(true);
  if (output) output->handleAction(event, action);
}

bool Binding::conditionMet() const {
  return measurementMet(measurement, measurementElement, getter, measure,
                        limit100, above);
}

void Binding::handleAction(int event, int action) {
  if (action == Supla::TURN_OFF) {
    waiting = false;
  } else if (action == Supla::TURN_ON) {
    if (immediate) {
      execute(event);
    } else if (timing && output) {
      startTick = timing->ticks;
      waiting = true;
    }
  }
}

void TimedCoordinator::iterateAlways() {
  if (!bindings) return;
  for (uint16_t i = 0; i < static_cast<uint16_t>(count) + timedCount; ++i) {
    Binding &binding = bindings[i];
    if (!binding.waiting) continue;
    if (binding.stateSource && binding.source &&
        binding.source->getValueBool() != binding.triggerOn) {
      binding.waiting = false;
      continue;
    }
    if (ticks - binding.startTick < binding.delayTicks || !binding.conditionMet())
      continue;
    binding.waiting = false;
    binding.execute(Supla::ON_CHANGE);
  }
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
#ifdef SUPLA_SDM
  const auto *sdm = Sdm::findByChannel(source);
  if (sdm && sdm->meter.model == Sdm::SDM220Standard) return false;
#endif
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
  for (uint16_t i = 0; i < static_cast<uint16_t>(count) + timedCount; ++i) {
    Binding &binding = bindings[i];
    if (binding.source && binding.trigger)
      Supla::LocalAction::DeleteAction(binding.source, binding.trigger,
                                       Supla::ON_CHANGE, Supla::TURN_ON);
    if (binding.source && binding.cancel)
      Supla::LocalAction::DeleteAction(binding.source, binding.cancel,
                                       Supla::ON_CHANGE, Supla::TURN_OFF);
    if (binding.source && binding.invalid)
      Supla::LocalAction::DeleteAction(binding.source, binding.invalid,
                                       Supla::ON_CHANGE, Supla::TURN_OFF);
    if (binding.button)
      Supla::LocalAction::DeleteAction(binding.button, &binding,
                                       binding.buttonEvent, Supla::TURN_ON);
    if (binding.zigbeeAction)
      Supla::LocalAction::DeleteAction(binding.zigbeeAction, &binding,
                                       binding.buttonEvent, Supla::TURN_ON);
    delete binding.getter;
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
    SUPLA_WEB_SNPRINTF(label, capacity, S_UNAVAILABLE_OUTPUT_FMT, number);
    return;
  }
#ifdef SUPLA_VIRTUAL_RELAY
  if (VirtualRelays::isChannelUsed(number)) {
    SUPLA_WEB_SNPRINTF(label, capacity, S_VIRTUAL_RELAY_FMT, number);
    return;
  }
#endif
  const bool relay = channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY;
  int used = Supla::copyFlash(label, relay ? PSTR(S_FN_RELAY) : PSTR("RGBCCT"), capacity);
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
    if (relay ? (entry.type != CHANNEL_RELAY ||
                 entry.suplaChannelNumber != number) :
                (group < 0 || entry.group != group || !isLightingPin(entry.type)))
      continue;
    used += snprintf(label + used, capacity - used, " / GPIO %d", entry.gpio);
    found = true;
  }
  if (!found && used < static_cast<int>(capacity))
    used += SUPLA_WEB_SNPRINTF(label + used, capacity - used, " / " S_EXPANDER_OUTPUT);
  if (used < static_cast<int>(capacity))
    snprintf(label + used, capacity - used, " [%u]", number);
}

void measurementLabel(uint8_t number, const char *measure, char *label,
                      size_t capacity) {
  int used = Supla::copyFlash(label, measure, capacity);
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
#ifdef SUPLA_ZIGBEE
  ZigbeeBridge::DeviceInfo device;
  for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i)
    if (ZigbeeBridge::getDevice(i, &device) && device.channel == number) {
      if (device.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
        measurementLabel(number, PSTR(S_ZIGBEE_BUTTON), label, capacity);
        return;
      }
      if (device.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary) {
        measurementLabel(number, PSTR(S_ZIGBEE_BINARY), label, capacity);
        return;
      }
    }
#endif
  if (channel && channel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER)
    measurementLabel(number, PSTR(S_FN_BUTTON), label, capacity);
  else if (channel && channel->getChannelType() == SUPLA_CHANNELTYPE_BINARYSENSOR)
    measurementLabel(number, PSTR(S_BINARY_INPUT), label, capacity);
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
        record.delaySeconds > 3600 ||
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
    if (record.delaySeconds > 3600 || record.flags > 47 ||
        record.limit100 < -1000000 || record.limit100 > 10000000 ||
        (record.measurementSource != 255 && record.measure > Humidity)) continue;
    nextTimed[nextTimedCount++] = record;
  }
  unbind();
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
  const uint16_t bindingCount = static_cast<uint16_t>(count) + timedCount;
  if (bindingCount) bindings = new (std::nothrow) Binding[bindingCount];
  if (bindingCount && !bindings) return;
  for (uint8_t i = 0; i < count; ++i) {
    const Record &record = records[i];
    Target *target = findTarget(record.target);
    auto *element = Supla::Element::getElementByChannelNumber(record.source);
    if (!target || !element || !supportedSource(record.source, record.measure) ||
        (record.delaySeconds && !timing)) continue;
    auto *source = static_cast<Supla::ElementWithChannelActions *>(element);
    Binding &binding = bindings[i];
    binding.source = source->getChannel();
    binding.measurement = binding.source;
    binding.measurementElement = element;
    binding.measure = record.measure;
    binding.action = turnsOn(record.mode) ? Supla::TURN_ON : Supla::TURN_OFF;
    binding.above = !tripsBelow(record.mode);
    binding.immediate = !record.delaySeconds;
    binding.limit100 = record.measure == RelayState ? 50 : record.limit100;
    binding.delayTicks = static_cast<uint32_t>(record.delaySeconds) * 100;
    if (record.delaySeconds && record.measure != Temperature &&
        record.measure != Humidity)
      binding.getter = makeGetter(record.measure);
    binding.output = target->output;
    auto *outputChannel = Supla::Channel::GetByChannelNumber(record.target);
    if (record.measure == Current && record.mode == OffAbove && outputChannel &&
        outputChannel->getChannelType() == SUPLA_CHANNELTYPE_RELAY)
      binding.target = outputChannel;
    binding.trigger = makeCondition(record, false);
    if (record.delaySeconds) {
      Record opposite = record;
      opposite.mode = tripsBelow(record.mode) ? OffAbove : OffBelow;
      binding.cancel = makeCondition(opposite, false);
    }
    if (!turnsOn(record.mode)) binding.invalid = makeCondition(record, true);
    if (binding.trigger) {
      source->addAction(Supla::TURN_ON, &binding, Supla::ON_CHANGE,
                        binding.trigger, true);
      if (!record.delaySeconds)
        binding.trigger->handleAction(Supla::ON_CHANGE, Supla::TURN_ON);
    }
    if (binding.cancel) {
      source->addAction(Supla::TURN_OFF, &binding, Supla::ON_CHANGE,
                        binding.cancel, true);
    }
    if (binding.invalid) {
      source->addAction(Supla::TURN_OFF, target->output, Supla::ON_CHANGE,
                        binding.invalid, true);
      binding.invalid->handleAction(Supla::ON_CHANGE, Supla::TURN_OFF);
    }
  }
  if (!timedCount || !timing) return;
  for (uint8_t i = 0; i < timedCount; ++i) {
    const TimedRecord &record = timedRecords[i];
    Target *target = findTarget(record.target);
    auto *sourceChannel = Supla::Channel::GetByChannelNumber(record.source);
    const bool isButton = sourceChannel &&
        sourceChannel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER;
    auto *button = isButton ? findButton(record.source) : nullptr;
    auto *zigbeeAction = isButton ? findZigbeeAction(record.source) : nullptr;
    auto *element = isButton ? nullptr :
        Supla::Element::getElementByChannelNumber(record.source);
    auto *measurement = record.measurementSource == 255 ? nullptr :
                        Supla::Channel::GetByChannelNumber(record.measurementSource);
    if (!target || (isButton ? ((!button && !zigbeeAction) || !buttonEvent(record.flags)) :
                    (!element || !supportedSource(record.source, RelayState) ||
                     buttonEvent(record.flags))) ||
        (record.measurementSource != 255 &&
         (!measurement || !supportedSource(record.measurementSource, record.measure)))) continue;
    Binding &binding = bindings[static_cast<uint16_t>(count) + i];
    binding.source = isButton ? nullptr : sourceChannel;
    binding.button = button;
    binding.zigbeeAction = zigbeeAction;
    binding.stateSource = !isButton;
    binding.triggerOn = record.flags & kTriggerOn;
    binding.measurement = measurement;
    binding.measurementElement = measurement ?
        Supla::Element::getElementByChannelNumber(record.measurementSource) : nullptr;
    binding.measure = record.measure;
    binding.above = record.flags & kMeasureAbove;
    binding.action = record.flags & kActionOn ? Supla::TURN_ON : Supla::TURN_OFF;
    if (measurement && record.measure != Temperature && record.measure != Humidity)
      binding.getter = makeGetter(record.measure);
    binding.output = target->output;
    binding.delayTicks = static_cast<uint32_t>(record.delaySeconds) * 100;
    binding.limit100 = record.limit100;
    if (button) {
      binding.buttonEvent = buttonEvent(record.flags);
      button->addAction(Supla::TURN_ON, &binding, binding.buttonEvent, true);
    } else if (zigbeeAction) {
      binding.buttonEvent = buttonEvent(record.flags);
      zigbeeAction->addAction(Supla::TURN_ON, &binding, binding.buttonEvent, true);
    } else {
      auto *source = static_cast<Supla::ElementWithChannelActions *>(element);
      binding.trigger = (record.flags & kTriggerOn) ?
          OnGreater(0.5, new RelayStateGetter()) : OnLess(0.5, new RelayStateGetter());
      binding.cancel = (record.flags & kTriggerOn) ?
          OnLess(0.5, new RelayStateGetter()) : OnGreater(0.5, new RelayStateGetter());
      source->addAction(Supla::TURN_ON, &binding, Supla::ON_CHANGE, binding.trigger, true);
      source->addAction(Supla::TURN_OFF, &binding, Supla::ON_CHANGE, binding.cancel, true);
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
  sender->tag("h3").body(flashText(sender, PSTR(S_ADVANCED_OUTPUT_RULES)));
  const char *names[] = {PSTR(S_MEAS_TEMPERATURE_C), PSTR(S_MEAS_CURRENT_L1),
                         PSTR(S_MEAS_POWER_L1), PSTR(S_MEAS_VOLTAGE_L1),
                         PSTR(S_MEAS_HUMIDITY), PSTR(S_MEAS_SOURCE_STATE)};
  sender->tag("h4").body(flashText(sender, PSTR(S_CONFIGURED_RULES)));
  if (!count && !timedCount) sender->tag("p").body(flashText(sender, PSTR(S_NO_RULES)));
  for (uint8_t i = 0; i < count; ++i) {
    const Record &record = records[i];
    auto rule = sender->tag("div");
    rule.attr("class", "saved-action").close();
    char output[96], source[96], summary[192], name[24], value[20];
    targetLabel(record.target, output, sizeof(output));
    SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_OUTPUT_FMT, output);
    sender->tag("p").body(summary);
    if (record.measure == RelayState)
      stateSourceLabel(record.source, source, sizeof(source));
    else
      measurementLabel(record.source, names[record.measure], source, sizeof(source));
    SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_SOURCE_FMT, source);
    sender->tag("p").body(summary);
    if (record.measure == RelayState)
      SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_WHEN_SOURCE_FMT,
               tripsBelow(record.mode) ? "OFF" : "ON",
               turnsOn(record.mode) ? "ON" : "OFF");
    else {
      formatLimit(record.limit100, value, sizeof(value));
      if (tripsBelow(record.mode))
        SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_WHEN_BELOW_FMT, value,
                 turnsOn(record.mode) ? "ON" : "OFF");
      else
        SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_WHEN_ABOVE_FMT, value,
                 turnsOn(record.mode) ? "ON" : "OFF");
    }
    sender->tag("p").body(summary);
    if (record.delaySeconds) {
      SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_DELAY_FMT, record.delaySeconds);
      sender->tag("p").body(summary);
    }
    snprintf(name, sizeof(name), "protKeep%u", i);
    labeledFieldP(sender, name, PSTR(S_RULE), [&]() {
      sender->selectInput(name, name, [&]() {
        selectOptionP(sender, 1, PSTR(S_KEEP), true);
        selectOptionP(sender, 0, PSTR(S_REMOVE), false);
      });
    });
    rule.end();
  }
  for (uint8_t i = 0; i < timedCount; ++i) {
    auto rule = sender->tag("div");
    rule.attr("class", "saved-action").close();
    char output[96], source[96], summary[192], name[24];
    targetLabel(timedRecords[i].target, output, sizeof(output));
    stateSourceLabel(timedRecords[i].source, source, sizeof(source));
    SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_OUTPUT_FMT, output);
    sender->tag("p").body(summary);
    char trigger[48];
    Supla::copyFlash(trigger, triggerLabel(timedRecords[i].flags), sizeof(trigger));
    if (buttonEvent(timedRecords[i].flags))
      SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_TRIGGER_EVENT_FMT, source, trigger);
    else
      SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_TRIGGER_TURNS_FMT, source, trigger);
    sender->tag("p").body(summary);
    SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_ACTION_FMT,
             timedRecords[i].flags & kActionOn ? "ON" : "OFF",
             timedRecords[i].delaySeconds);
    sender->tag("p").body(summary);
    if (timedRecords[i].measurementSource != 255) {
      char measurement[96], limit[20];
      measurementLabel(timedRecords[i].measurementSource,
                       names[timedRecords[i].measure], measurement,
                       sizeof(measurement));
      formatLimit(timedRecords[i].limit100, limit, sizeof(limit));
      if (timedRecords[i].flags & kMeasureAbove)
        SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_CONDITION_ABOVE_FMT, measurement, limit);
      else
        SUPLA_WEB_SNPRINTF(summary, sizeof(summary), S_RULE_CONDITION_BELOW_FMT, measurement, limit);
      sender->tag("p").body(summary);
    }
    snprintf(name, sizeof(name), "protTimeKeep%u", i);
    labeledFieldP(sender, name, PSTR(S_RULE), [&]() {
      sender->selectInput(name, name, [&]() {
        selectOptionP(sender, 1, PSTR(S_KEEP), true);
        selectOptionP(sender, 0, PSTR(S_REMOVE), false);
      });
    });
    rule.end();
  }
  sender->tag("h4").body(flashText(sender, PSTR(S_ADD_RULE)));
  labeledFieldP(sender, "protRuleTarget", PSTR(S_OUTPUT), [&]() {
    sender->selectInput("protRuleTarget", "protRuleTarget", [&]() {
      selectOptionP(sender, -1, PSTR(S_SELECT_OUTPUT), true);
      for (uint8_t i = 0; i < targetCount; ++i) {
        char label[96];
        targetLabel(targets[i].channel, label, sizeof(label));
        sender->selectOption(targets[i].channel, label, false);
      }
    });
  });
  labeledFieldP(sender, "protRuleSource", PSTR(S_SOURCE), [&]() {
    sender->selectInput("protRuleSource", "protRuleSource", [&]() {
      selectOptionP(sender, -1, PSTR(S_SELECT_SOURCE), true);
      for (auto *source = Supla::Channel::Begin(); source; source = source->next()) {
        const int number = source->getChannelNumber();
        if (number < 0 || number >= 255) continue;
        for (uint8_t kind = Temperature; kind <= RelayState + 1; ++kind) {
          if (kind == RelayState + 1 ?
              (source->getChannelType() != SUPLA_CHANNELTYPE_ACTIONTRIGGER ||
                !findButton(number) && !findZigbeeAction(number)) :
               !supportedSource(number, kind)) continue;
          char label[96];
          if (kind == RelayState || kind == RelayState + 1)
            stateSourceLabel(number, label, sizeof(label));
          else
            measurementLabel(number, names[kind], label, sizeof(label));
          sender->selectOption(number * 8 + kind, label, false);
        }
      }
    });
  });
  labeledFieldP(sender, "protRuleTrigger", PSTR(S_WHEN_SOURCE), [&]() {
    sender->selectInput("protRuleTrigger", "protRuleTrigger", [&]() {
      selectOptionP(sender, 0, PSTR(S_TURNS_ON), true);
      selectOptionP(sender, 1, PSTR(S_TURNS_OFF), false);
      selectOptionP(sender, 2, PSTR(S_FN_BUTTON ": " S_PRESSING_1X), false);
      selectOptionP(sender, 3, PSTR(S_FN_BUTTON ": " S_PRESS), false);
      selectOptionP(sender, 4, PSTR(S_FN_BUTTON ": " S_RELEASE), false);
      selectOptionP(sender, 5, PSTR(S_FN_BUTTON ": " S_HOLD), false);
      selectOptionP(sender, 9, PSTR(S_FN_BUTTON ": " S_PRESSING_2X), false);
      selectOptionP(sender, 6, PSTR(S_MEAS_ABOVE_THRESHOLD), false);
      selectOptionP(sender, 7, PSTR(S_MEAS_BELOW_THRESHOLD), false);
      selectOptionP(sender, 8, PSTR(S_FOLLOW_SOURCE), false);
    });
  });
  labeledFieldP(sender, "protRuleThreshold", PSTR(S_SOURCE_THRESHOLD), [&]() {
    sender->numberInput("protRuleThreshold", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(55, 0), Supla::fixed(1, 2)});
  });
  labeledFieldP(sender, "protRuleAction", PSTR(S_THEN_SET_OUTPUT), [&]() {
    sender->selectInput("protRuleAction", "protRuleAction", [&]() {
      sender->selectOption(0, "OFF", true);
      sender->selectOption(1, "ON", false);
    });
  });
  labeledFieldP(sender, "protRuleDelay", PSTR(S_DELAY_S), [&]() {
    sender->numberInput("protRuleDelay", {Supla::fixed(0, 0),
        Supla::fixed(3600, 0), Supla::fixed(0, 0), Supla::fixed(1, 0)});
  });
  labeledFieldP(sender, "protRuleMeasure", PSTR(S_OPTIONAL_MEASUREMENT), [&]() {
    sender->selectInput("protRuleMeasure", "protRuleMeasure", [&]() {
      selectOptionP(sender, -1, PSTR(S_NO_MEAS_CONDITION), true);
      for (auto *source = Supla::Channel::Begin(); source; source = source->next()) {
        const int number = source->getChannelNumber();
        if (number < 0 || number >= 255) continue;
        for (uint8_t kind = Temperature; kind <= Humidity; ++kind) {
          if (!supportedSource(number, kind)) continue;
          char label[96];
          measurementLabel(number, names[kind], label, sizeof(label));
          sender->selectOption(number * 8 + kind, label, false);
        }
      }
    });
  });
  labeledFieldP(sender, "protRuleCompare", PSTR(S_MEAS_CONDITION), [&]() {
    sender->selectInput("protRuleCompare", "protRuleCompare", [&]() {
      selectOptionP(sender, 0, PSTR(S_BELOW), true);
      selectOptionP(sender, 1, PSTR(S_ABOVE), false);
    });
  });
  labeledFieldP(sender, "protRuleLimit", PSTR(S_MEAS_THRESHOLD), [&]() {
    sender->numberInput("protRuleLimit", {Supla::fixed(-10000, 0),
        Supla::fixed(100000, 0), Supla::fixed(55, 0), Supla::fixed(1, 2)});
  });
  sender->tag("p").body(flashText(sender, PSTR(S_RULES_HINT)));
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
    keep[index] = atoi(value) != 0;
    return true;
  }
  if (strncmp(key, "protRule", 8) == 0) {
    editing = true;
    const char *field = key + 8;
    const int selected = atoi(value);
    if (strcmp(field, "Target") == 0) {
      if (selected >= 0 && selected < 255) ruleDraft.target = selected;
    } else if (strcmp(field, "Source") == 0) {
      if (selected >= 0 && selected < 255 * 8 && selected % 8 <= RelayState + 1) {
        ruleDraft.source = selected / 8;
        ruleDraft.kind = selected % 8;
      } else if (selected != -1) editError = true;
    } else if (strcmp(field, "Measure") == 0) {
      if (selected == -1) ruleDraft.gateSource = 255;
      else if (selected >= 0 && selected < 255 * 8 && selected % 8 <= Humidity) {
        ruleDraft.gateSource = selected / 8;
        ruleDraft.gateMeasure = selected % 8;
      } else editError = true;
    } else if (strcmp(field, "Trigger") == 0) {
      if (selected >= 0 && selected <= 9) ruleDraft.trigger = selected;
      else editError = true;
    } else if (strcmp(field, "Action") == 0 || strcmp(field, "Compare") == 0) {
      if (selected != 0 && selected != 1) editError = true;
      else if (strcmp(field, "Action") == 0) ruleDraft.action = selected;
      else ruleDraft.gateAbove = selected;
    } else if (strcmp(field, "Delay") == 0) {
      if (selected >= 0 && selected <= 3600) ruleDraft.delaySeconds = selected;
      else editError = true;
    } else if (strcmp(field, "Threshold") == 0 || strcmp(field, "Limit") == 0) {
      const double parsed = atof(value) * 100;
      if (isnan(parsed) || parsed < -1000000 || parsed > 10000000) editError = true;
      else if (strcmp(field, "Threshold") == 0)
        ruleDraft.threshold100 = static_cast<int32_t>(round(parsed));
      else ruleDraft.gateLimit100 = static_cast<int32_t>(round(parsed));
    } else return false;
    addRule = ruleDraft.target != 255 && ruleDraft.source != 255;
    return true;
  }
  return false;
}

bool save() {
  const bool basicResult = Basic::save();
  if (!editing) return basicResult;
  const char *ruleError = nullptr;
  uint8_t blob[3 + 2 * MAX_CHANNELS * sizeof(Record) + MAX_CHANNELS * sizeof(TimedRecord)] = {kVersion, 0, 0};
  for (uint8_t i = 0; i < count; ++i) {
    if (keep && !keep[i]) continue;
    memcpy(blob + 3 + blob[1] * sizeof(Record), &records[i], sizeof(Record));
    ++blob[1];
  }
  if (addRule && (ruleDraft.kind <= Humidity || ruleDraft.trigger == 8)) {
    const bool follow = ruleDraft.trigger == 8;
    if (!findTarget(ruleDraft.target) ||
        (follow ? (ruleDraft.kind != RelayState ||
                   ruleDraft.target == ruleDraft.source ||
                   ruleDraft.delaySeconds || ruleDraft.gateSource != 255) :
                  (ruleDraft.trigger != 6 && ruleDraft.trigger != 7)) ||
        !supportedSource(ruleDraft.source, ruleDraft.kind) ||
        ruleDraft.gateSource != 255 ||
        blob[1] + (follow ? 2 : 1) > 2 * MAX_CHANNELS) {
      editError = true;
      ruleError = PSTR(S_RULE_ERR_MATCHING);
    }
    for (uint8_t part = 0; !editError && part < (follow ? 2 : 1); ++part) {
      Record next = {ruleDraft.target, ruleDraft.source, ruleDraft.kind,
                     static_cast<uint8_t>(follow ?
                         (part ? OffBelow : OnAbove) :
                         (ruleDraft.trigger == 6 ?
                              (ruleDraft.action ? OnAbove : OffAbove) :
                              (ruleDraft.action ? OnBelow : OffBelow))),
                     follow ? 0 : ruleDraft.threshold100,
                     static_cast<uint16_t>(follow ? 0 : ruleDraft.delaySeconds)};
      for (uint8_t i = 0; i < blob[1]; ++i) {
        Record existing = {};
        memcpy(&existing, blob + 3 + i * sizeof(Record), sizeof(existing));
        if (existing.target == next.target && existing.source == next.source &&
            existing.measure == next.measure && existing.mode == next.mode) {
          editError = true;
          ruleError = PSTR(S_RULE_ERR_DUP_THRESHOLD);
        }
      }
      if (!editError) {
        memcpy(blob + 3 + blob[1] * sizeof(Record), &next, sizeof(next));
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
              (second.mode != OffAbove || first.limit100 > second.limit100) :
              (second.mode != OffBelow || first.limit100 < second.limit100)))) {
        editError = true;
        ruleError = PSTR(S_RULE_ERR_CONFLICT);
      }
    }
  }
  for (uint8_t i = 0; i < timedCount; ++i) {
    if (timedKeep && !timedKeep[i]) continue;
    memcpy(blob + 3 + blob[1] * sizeof(Record) + blob[2] * sizeof(TimedRecord),
           &timedRecords[i], sizeof(TimedRecord));
    ++blob[2];
  }
  if (addRule && ruleDraft.kind >= RelayState && ruleDraft.trigger != 8) {
    auto *sourceChannel = Supla::Channel::GetByChannelNumber(ruleDraft.source);
    const bool isButton = ruleDraft.kind == RelayState + 1;
    const bool sourceValid = isButton ?
        (sourceChannel && sourceChannel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER &&
          (findButton(ruleDraft.source) || findZigbeeAction(ruleDraft.source)) &&
          ((ruleDraft.trigger >= 2 && ruleDraft.trigger <= 5) ||
           ruleDraft.trigger == 9)) :
        (supportedSource(ruleDraft.source, RelayState) && ruleDraft.trigger <= 1);
    if (!findTarget(ruleDraft.target) || !sourceValid ||
        (ruleDraft.gateSource != 255 &&
         !supportedSource(ruleDraft.gateSource, ruleDraft.gateMeasure)) ||
        blob[2] >= MAX_CHANNELS)
      ruleError = PSTR(S_RULE_ERR_INVALID);
    uint8_t flags = (ruleDraft.trigger == 0 ? kTriggerOn : 0) |
                    (ruleDraft.action ? kActionOn : 0) |
                    (ruleDraft.gateAbove ? kMeasureAbove : 0);
    if (isButton) flags |= (ruleDraft.trigger == 9 ? 5 : ruleDraft.trigger - 1)
                           << kButtonEventShift;
    TimedRecord next = {ruleDraft.target, ruleDraft.source,
                        ruleDraft.gateSource, ruleDraft.gateMeasure,
                        flags, ruleDraft.delaySeconds, ruleDraft.gateLimit100};
    for (uint8_t i = 0; i < blob[2]; ++i) {
      TimedRecord existing;
      memcpy(&existing, blob + 3 + blob[1] * sizeof(Record) +
                         i * sizeof(TimedRecord), sizeof(existing));
      if (existing.target == next.target && existing.source == next.source &&
          existing.flags == next.flags)
        ruleError = PSTR(S_RULE_ERR_DUP_EVENT);
    }
    if (ruleError) editError = true;
    if (!editError) {
      memcpy(blob + 3 + blob[1] * sizeof(Record) + blob[2] * sizeof(TimedRecord),
             &next, sizeof(next));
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
        WebMessage::success(PSTR(S_PROTECTION_SAVED));
      }
    }
  }
  free(keep);
  keep = nullptr;
  free(timedKeep);
  timedKeep = nullptr;
  editing = false;
  addRule = false;
  ruleDraft = RuleDraft();
  editError = false;
  if (!result) WebMessage::error(ruleError ? ruleError : PSTR(S_PROTECTION_NOT_SAVED));
  return result;
}
}  // namespace OutputProtection

#endif
