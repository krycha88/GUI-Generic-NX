// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)

#include "lua_device.h"
#include "lua_vm.h"

#include "../device/channel_manager.h"
#ifdef SUPLA_VIRTUAL_RELAY
#include "../device/virtual_relays.h"
#endif
#ifdef SUPLA_IO_EXPANDER
#include "../io_expander/io_expander.h"
#endif
#include "../network/custom_html_element.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#ifdef SUPLA_ZIGBEE
#include "../zigbee/zigbee_bridge.h"
#endif

#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <supla/actions.h>
#include <SuplaDevice.h>
#ifdef SUPLA_LUA_TFT
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#endif
#include <supla/action_handler.h>
#ifdef SUPLA_BUTTON
#include <supla/auto_lock.h>
#include <supla/events.h>
#include <supla/local_action.h>
#endif
#include <supla/channel.h>
#include <supla/device/notifications.h>
#include <supla/log_wrapper.h>
#include <supla/network/esp_web_server.h>

#include <atomic>
#include <math.h>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#if defined(SUPLA_RELAY) || defined(SUPLA_RGBW) || defined(SUPLA_BUTTON) || defined(SUPLA_HVAC)
extern ChannelManager cm;
#endif

namespace NxLua {
namespace {

#ifdef SUPLA_LUA_TFT
constexpr size_t MaxSourceBytes = CanvasLimits.sourceBytes;
constexpr char NumberKey[] = "luaNumber";
#else
constexpr size_t MaxSourceBytes = ExternalLimits.sourceBytes;
#endif
constexpr char PendingPath[] = "/nx-lua.tmp";
constexpr uint32_t FileFormat = 0x31584c4e;
constexpr uint32_t ManualStart = 0x80000000U;
constexpr uint32_t TaskStack = 11 * 1024 + 512;
constexpr uint32_t InternalReserve = 12 * 1024;
constexpr uint32_t VmStartupBytes = 4 * 1024;
constexpr uint32_t TaskCleanupInterval = 50;
constexpr uint32_t RequestReleaseInterval = 500;
constexpr uint32_t RegistrationGraceMs = 5000;
constexpr uint32_t SampleInterval = 50;
constexpr uint32_t ActionExpiry = 250;
constexpr uint32_t NotificationInterval = 60000;
constexpr int16_t NotificationContext = -1;
static_assert(sizeof(PushNotification::title) == SUPLA_PN_TITLE_MAXSIZE);
static_assert(sizeof(PushNotification::message) == SUPLA_PN_BODY_MAXSIZE);
constexpr auto InternalHeap = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr auto ExternalHeap = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

enum class Operation : uint8_t { Check, Simulate, Run };
enum class State : uint8_t { Queued, Loading, Ready, Testing, Prepared, Running, Done };

struct Snapshot {
  Sample *samples;
  size_t count;
#ifdef SUPLA_BUTTON
  uint8_t buttonEvents[MaxBindings]{};
#endif
#ifdef SUPLA_LUA_TFT
  Gesture gesture{};
  uint32_t tap = 0;
  uint32_t tappedAt = 0;
#endif

  bool apply(Vm &vm) const {
    if (!vm.step(samples, count)) return false;
#ifdef SUPLA_BUTTON
    return vm.dispatchButtons(buttonEvents);
#else
    return true;
#endif
  }
};

struct Batch {
  Action actions[MaxActions];
  size_t count = 0;
  PushNotification *notification = nullptr;
#ifdef SUPLA_LUA_TFT
  StoredNumber number{};
#endif
  char log[96]{};
};

using SourceBuffer = std::unique_ptr<char[], decltype(&heap_caps_free)>;

struct Session {
  SourceBuffer source{nullptr, heap_caps_free};
  size_t length = 0;
  std::atomic<State> state{State::Queued};
  std::atomic<bool> stop{false};
  Operation operation;
  bool autostart = true;
  bool fromStorage = false;
  bool external = false;
  struct {
    uint32_t identity;
    uint8_t channel;
    bool output;
#ifdef SUPLA_BUTTON
    uint8_t buttonEvents = 0;
#endif
  } bindings[MaxBindings]{};
  size_t bindingCount = 0;
  Sample *sampleBuffers = nullptr;
  size_t samplesPerBuffer = 0;
  bool useSecondBuffer = false;
  QueueHandle_t samples = nullptr;
  QueueHandle_t commands = nullptr;
#ifdef SUPLA_LUA_TFT
  QueueHandle_t canvas = nullptr;
  StoredNumber number{};
  bool useCanvas = false;
  QueueHandle_t tiles = nullptr;
  std::atomic<uint32_t> tftSession{0};
  Gesture gesture{};
  uint32_t tap = 0;
  uint32_t tappedAt = 0;
#endif
  char report[512]{};
  size_t peak = 0;
  uint32_t lastSample = 0;
  uint32_t simulatedAdvance = 0;

  ~Session() {
    if (samples) vQueueDelete(samples);
#ifdef SUPLA_LUA_TFT
    if (tiles) vQueueDelete(tiles);
    if (canvas) vQueueDelete(canvas);
#endif
    if (commands) {
      Batch pending;
      if (xQueueReceive(commands, &pending, 0) == pdTRUE) heap_caps_free(pending.notification);
      vQueueDelete(commands);
    }
    heap_caps_free(sampleBuffers);
  }
};

Session *candidate = nullptr;
Session *active = nullptr;
uint32_t queuedAt = 0;
bool waitingForRequest = false;
uint32_t taskFinishedAt = 0;
uint32_t simulatedTime = 0;
char report[512]{};
char actionReport[80]{};
char scriptLog[96]{};
const char *notificationReport = nullptr;
uint32_t notificationReportAt = 0;
bool notificationRegistered = false;

uint32_t realClock() { return millis(); }
uint32_t simulationClock() { return simulatedTime; }

void *internalAlloc(void *ptr, size_t size) {
  if (!size) {
    heap_caps_free(ptr);
    return nullptr;
  }
  const size_t oldSize = ptr ? heap_caps_get_allocated_size(ptr) : 0;
  if (size > oldSize && heap_caps_get_free_size(InternalHeap) < InternalReserve + size)
    return nullptr;
  return heap_caps_realloc(ptr, size, InternalHeap);
}

void *externalAlloc(void *ptr, size_t size) {
  if (!size) {
    heap_caps_free(ptr);
    return nullptr;
  }
  return heap_caps_realloc(ptr, size, ExternalHeap);
}

void *allocateBuffer(size_t bytes) {
  void *storage = externalAlloc(nullptr, bytes);
  return storage ? storage : internalAlloc(nullptr, bytes);
}

Sample *allocateSamples(size_t count) {
  static_assert(std::is_trivially_destructible<Sample>::value);
  if (!count) return nullptr;
  void *storage = allocateBuffer(count * sizeof(Sample));
  return storage ? new (storage) Sample[count] : nullptr;
}

uint32_t crc32(const char *data, size_t size, uint32_t previous = 0) {
  uint32_t crc = ~previous;
  for (size_t i = 0; i < size; ++i) {
    crc ^= static_cast<uint8_t>(data[i]);
    for (int bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
  }
  return ~crc;
}

struct SourceHeader {
  uint32_t format;
  uint32_t length;
  uint32_t checksum;
};

bool readSourceHeader(fs::File &file, SourceHeader &header) {
  return file && file.read(reinterpret_cast<uint8_t *>(&header), sizeof(header)) == sizeof(header) &&
         (header.format & ~ManualStart) == FileFormat && header.length &&
         header.length <= MaxSourceBytes && file.size() == sizeof(header) + header.length;
}

SourceBuffer readSource(const char *path, size_t &length, bool *autostart = nullptr) {
  if (!LittleFS.begin()) return {nullptr, heap_caps_free};
  auto file = LittleFS.open(path, "r");
  SourceHeader header{};
  if (!readSourceHeader(file, header)) return {nullptr, heap_caps_free};
  SourceBuffer source(static_cast<char *>(allocateBuffer(header.length + 1)), heap_caps_free);
  if (!source || file.read(reinterpret_cast<uint8_t *>(source.get()), header.length) != header.length ||
      (crc32(source.get(), header.length) ^ (header.format & ManualStart)) != header.checksum ||
      memchr(source.get(), 0, header.length)) return {nullptr, heap_caps_free};
  source[header.length] = 0;
  length = header.length;
  if (autostart) *autostart = !(header.format & ManualStart);
  return source;
}

bool verifySource(const char *path) {
  auto file = LittleFS.open(path, "r");
  SourceHeader header{};
  if (!readSourceHeader(file, header)) return false;
  uint32_t checksum = 0;
  char block[128];
  for (size_t offset = 0; offset < header.length;) {
    const size_t remaining = header.length - offset;
    const size_t count = remaining < sizeof(block) ? remaining : sizeof(block);
    if (file.read(reinterpret_cast<uint8_t *>(block), count) != count ||
        memchr(block, 0, count)) return false;
    checksum = crc32(block, count, checksum);
    offset += count;
  }
  return (checksum ^ (header.format & ManualStart)) == header.checksum;
}

bool saveSource(const Session &session) {
  if (!LittleFS.begin()) return false;
  auto file = LittleFS.open(PendingPath, "w");
  if (!file) return false;
  const uint32_t flags = session.autostart ? 0 : ManualStart;
  const SourceHeader header{FileFormat | flags, static_cast<uint32_t>(session.length),
                            crc32(session.source.get(), session.length) ^ flags};
  const bool written =
      file.write(reinterpret_cast<const uint8_t *>(&header), sizeof(header)) == sizeof(header) &&
      file.write(reinterpret_cast<const uint8_t *>(session.source.get()), session.length) ==
          session.length;
  file.close();
  if (!written || !verifySource(PendingPath)) return false;
  const bool rotate = LittleFS.exists(SourcePath) && verifySource(SourcePath);
  if (rotate) {
    if (LittleFS.exists(PreviousPath) && !LittleFS.remove(PreviousPath)) return false;
    if (!LittleFS.rename(SourcePath, PreviousPath)) return false;
  }
  if (LittleFS.rename(PendingPath, SourcePath)) return true;
  if (rotate) LittleFS.rename(PreviousPath, SourcePath);
  return false;
}

uint32_t deviceToken() {
  const uint64_t mac = ESP.getEfuseMac();
  uint32_t hash = static_cast<uint32_t>(mac ^ (mac >> 32));
  hash ^= crc32(reinterpret_cast<const char *>(config.channels),
                config.channelCount * sizeof(ChannelConfig));
  hash ^= crc32(reinterpret_cast<const char *>(config.i2cSensors),
                sizeof(config.i2cSensors));
  return hash;
}

bool isZigbee(uint8_t number) {
#ifdef SUPLA_ZIGBEE
  return ZigbeeBridge::isChannelAssigned(number);
#else
  return false;
#endif
}

#ifdef SUPLA_IO_EXPANDER
const Supla::IoExpander::PinConfig *expanderPin(uint8_t number) {
  const Supla::IoExpander::PinConfig *light = nullptr;
  for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
    const auto *pin = Supla::IoExpander::getPinConfig(i);
    if (!pin) break;
    if (pin->suplaChannel != number) continue;
    if (pin->function == Supla::IoExpander::PIN_RELAY ||
        pin->function == Supla::IoExpander::PIN_BINARY_SENSOR) return pin;
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
    if (pin->function == Supla::IoExpander::PIN_CCT_WARM) return pin;
    if (!light && Supla::IoExpander::getDimmer(*pin)) light = pin;
#endif
  }
  return light;
}
#endif

uint32_t bindingToken(uint32_t token, Supla::Channel &channel) {
#ifdef SUPLA_IO_EXPANDER
  if (const auto *pin = expanderPin(channel.getChannelNumber()))
    token ^= crc32(reinterpret_cast<const char *>(pin), sizeof(*pin));
#endif
#ifdef SUPLA_ZIGBEE
  const auto number = channel.getChannelNumber();
  if (isZigbee(number)) {
    ZigbeeBridge::DeviceInfo device{};
    const auto count = ZigbeeBridge::deviceCount();
    for (uint8_t i = 0; i < count; ++i) {
      if (!ZigbeeBridge::getDevice(i, &device) || device.channel != number) continue;
      token ^= crc32(reinterpret_cast<const char *>(device.ieee), sizeof(device.ieee));
      token = token * 16777619U ^ device.endpoint;
      break;
    }
  }
#endif
  const uint32_t result = token * 16777619U ^
      (channel.getChannelType() * 16777619U + channel.getChannelNumber());
  return result ? result : 1;
}

Supla::ActionHandler *relayFor(uint8_t number) {
  if (isZigbee(number)) return nullptr;
#ifdef SUPLA_IO_EXPANDER
  if (const auto *pin = expanderPin(number))
    return pin->function == Supla::IoExpander::PIN_RELAY ?
        Supla::IoExpander::getRelayByChannelNumber(number) : nullptr;
#endif
#ifdef SUPLA_LUA_VIRTUAL_RELAYS
  if (auto *relay = VirtualRelays::findRelayActionHandler(number)) return relay;
#endif
#ifdef SUPLA_RELAY
  const auto found = cm.relays.find(number);
  return found == cm.relays.end() || found->second.relayGpio < 0 ?
      nullptr : found->second.ptr;
#else
  return nullptr;
#endif
}

bool trackedSource(int number) {
  if (isZigbee(number)) return true;
#ifdef SUPLA_LUA_VIRTUAL_RELAYS
  if (VirtualRelays::findRelayActionHandler(number)) return true;
#endif
#ifdef SUPLA_IO_EXPANDER
  if (expanderPin(number)) return true;
#endif
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &entry = config.channels[i];
    const int first = entry.suplaChannelNumber;
    if (first < SUPLA_CHANNELMAXCOUNT && number >= first &&
        number < first + getReservedChannelSpan(entry.type)) return true;
  }
  for (const auto &sensor : config.i2cSensors)
    if (sensor.enabled && (sensor.suplaChannelNumber == number ||
        (sensor.pressureChannelNumber != 0xff && sensor.pressureChannelNumber == number)))
      return true;
  return false;
}

bool canWrite(uint8_t number) {
  return relayFor(number) && trackedSource(number);
}

#ifdef SUPLA_RGBW
Supla::Control::LightingPwmBase *lightFor(const Supla::Channel &channel) {
  const auto function = channel.getDefaultFunction();
  if (function != SUPLA_CHANNELFNC_DIMMER &&
      function != SUPLA_CHANNELFNC_DIMMERANDRGBLIGHTING) return nullptr;
  const int number = channel.getChannelNumber();
  for (const auto &entry : cm.leds)
    if (entry.second.suplaChannel == number) return entry.second.ptr;
#ifdef SUPLA_PCA9685
  if (const auto *pin = expanderPin(number)) return Supla::IoExpander::getDimmer(*pin);
#endif
  return nullptr;
}
#endif

struct ChannelInfo {
  const char *name;
  const char *alias;
};

ChannelInfo channelInfo(const Supla::Channel &channel) {
  switch (channel.getChannelType()) {
    case SUPLA_CHANNELTYPE_RELAY: return {S_LUA_RELAY};
#ifdef SUPLA_HVAC
    case SUPLA_CHANNELTYPE_HVAC:
      if (!cm.getHvacByChannelNumber(channel.getChannelNumber())) return {};
      return {S_FN_HVAC_OUTPUT, "heat"};
#endif
#ifdef SUPLA_BUTTON
    case SUPLA_CHANNELTYPE_ACTIONTRIGGER:
      if (!cm.getButtonByChannelNumber(channel.getChannelNumber())) return {};
      return {S_FN_BUTTON, "button"};
#endif
#ifdef SUPLA_RGBW
    case SUPLA_CHANNELTYPE_DIMMERANDRGBLED:
      if (!lightFor(channel)) return {};
      if (channel.getDefaultFunction() == SUPLA_CHANNELFNC_DIMMER) return {S_ZB_ROLE_DIMMER, "dimmer"};
      return {"RGBW", "rgbw"};
#endif
    case SUPLA_CHANNELTYPE_BINARYSENSOR: return {S_LUA_BINARY};
    case SUPLA_CHANNELTYPE_THERMOMETER: return {S_LUA_THERMOMETER};
    case SUPLA_CHANNELTYPE_HUMIDITYSENSOR: return {S_LUA_HYGROMETER};
    case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR: return {S_LUA_TEMP_HUM};
    case SUPLA_CHANNELTYPE_PRESSURESENSOR: return {S_PRESSURE, "pressure"};
    case SUPLA_CHANNELTYPE_DISTANCESENSOR:
      if (channel.getDefaultFunction() == SUPLA_CHANNELFNC_DEPTHSENSOR)
        return {S_DEPTH, "depth"};
      return {S_DISTANCE, "distance"};
    case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT: return {S_GENERAL_MEASUREMENT, "value"};
    case SUPLA_CHANNELTYPE_ELECTRICITY_METER: return {S_LUA_METER};
    default: return {};
  }
}

bool checkBindings(const Session &session, uint32_t token) {
  for (size_t i = 0; i < session.bindingCount; ++i) {
    const auto &binding = session.bindings[i];
    auto *channel = Supla::Channel::GetByChannelNumber(binding.channel);
    if (!channel || !channelInfo(*channel).name || bindingToken(token, *channel) != binding.identity ||
        (binding.output && !canWrite(binding.channel))) return false;
#ifdef SUPLA_BUTTON
    if (binding.buttonEvents && channel->getChannelType() != SUPLA_CHANNELTYPE_ACTIONTRIGGER) return false;
#endif
  }
  return true;
}

template <typename Emit>
void collect(Supla::Channel &channel, Emit emit) {
  const bool online = channel.isStateOnline() && !channel.isStateOnlineAndNotAvailable();
  const auto add = [&](Field field, double value, bool valid, uint8_t phase = 0) {
    emit(field, value, online && valid && isfinite(value), phase);
  };
  switch (channel.getChannelType()) {
    case SUPLA_CHANNELTYPE_RELAY: add(Field::State, channel.getValueBool(), true); break;
#ifdef SUPLA_HVAC
    case SUPLA_CHANNELTYPE_HVAC: add(Field::Heating, channel.isHvacFlagHeating(), true); break;
#endif
#ifdef SUPLA_BUTTON
    case SUPLA_CHANNELTYPE_ACTIONTRIGGER: {
      auto *button = cm.getButtonByChannelNumber(channel.getChannelNumber());
      add(Field::Pressed, button && button->getLastState() == Supla::Control::PRESSED,
          button && button->isReady());
      break;
    }
#endif
#ifdef SUPLA_RGBW
    case SUPLA_CHANNELTYPE_DIMMERANDRGBLED: {
      auto *light = lightFor(channel);
      const bool dimmer = channel.getDefaultFunction() == SUPLA_CHANNELFNC_DIMMER;
      add(Field::State, light && (dimmer ? light->isOnW() : light->isOn()), light != nullptr);
      break;
    }
#endif
    case SUPLA_CHANNELTYPE_BINARYSENSOR: add(Field::Open, channel.getValueBool(), true); break;
    case SUPLA_CHANNELTYPE_THERMOMETER: {
      const auto value = channel.getValueDouble();
      add(Field::Temperature, value, value > -273);
      break;
    }
    case SUPLA_CHANNELTYPE_HUMIDITYSENSOR: {
      const auto value = channel.getValueDoubleSecond();
      add(Field::Humidity, value, value >= 0 && value <= 100);
      break;
    }
    case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR: {
      const auto temperature = channel.getValueDoubleFirst();
      const auto humidity = channel.getValueDoubleSecond();
      add(Field::Temperature, temperature, temperature > -273);
      add(Field::Humidity, humidity, humidity >= 0 && humidity <= 100);
      break;
    }
    case SUPLA_CHANNELTYPE_PRESSURESENSOR:
    case SUPLA_CHANNELTYPE_DISTANCESENSOR: {
      const auto value = channel.getValueDouble();
      add(Field::Value, value, value >= 0);
      break;
    }
    case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT:
      add(Field::Value, channel.getValueDouble(), true);
      break;
    case SUPLA_CHANNELTYPE_ELECTRICITY_METER: {
      TElectricityMeter_ExtendedValue_V3 meter{};
      const bool measured = channel.getExtValueAsElectricityMeter(&meter) && meter.m_count > 0;
      const auto flags = meter.measured_values;
      const auto &values = meter.m[0];
      for (uint8_t phase = 0; phase < 3; ++phase) {
        const auto channelFlags = channel.getFlags();
        const bool available = measured &&
            !(phase == 1 && (channelFlags & SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED)) &&
            !(phase == 2 && (channelFlags & SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED));
        add(Field::Current, values.current[phase] /
                ((flags & EM_VAR_CURRENT_OVER_65A) ? 100.0 : 1000.0),
            available && (flags & EM_VAR_CURRENT), phase + 1);
        add(Field::Power, values.power_active[phase] /
                ((flags & EM_VAR_POWER_ACTIVE_KW) ? 100.0 : 100000.0),
            available && (flags & EM_VAR_POWER_ACTIVE), phase + 1);
        add(Field::Voltage, values.voltage[phase] / 100.0,
            available && (flags & EM_VAR_VOLTAGE), phase + 1);
      }
      break;
    }
  }
}

#ifdef SUPLA_BUTTON
struct ButtonListener : Supla::ActionHandler {
  static constexpr uint16_t FirstAction = 0x8000;
  std::atomic<uint8_t> pending[MaxBindings]{};
  uint16_t held = 0;

  void handleAction(int event, int action) override {
    const unsigned i = action - FirstAction;
    if (i >= MaxBindings) return;
    const uint16_t bit = 1U << i;
    if (event == Supla::ON_PRESS) {
      held &= ~bit;
    } else if (event == Supla::ON_HOLD) {
      if (held & bit) return;
      held |= bit;
      pending[i].fetch_or(Hold);
    } else if (event == Supla::ON_CLICK_1) {
      pending[i].fetch_or(Click);
    } else if (event == Supla::ON_CLICK_2) {
      pending[i].fetch_or(DoubleClick);
    }
  }

  void listen(const Session &session, bool enable) {
    Supla::AutoLock lock(SuplaDevice.getTimerAccessMutex());
    held = 0;
    for (size_t i = 0; i < session.bindingCount; ++i) {
      const auto &binding = session.bindings[i];
      if (!binding.buttonEvents) continue;
      pending[i].store(0);
      auto *button = cm.getButtonByChannelNumber(binding.channel);
      if (!button) continue;
      if (!enable) {
        button->disableAction(-1, this, -1);
        continue;
      }
      const uint16_t action = FirstAction + i;
      if (binding.buttonEvents & Click) button->addAction(action, this, Supla::ON_CLICK_1);
      if (binding.buttonEvents & DoubleClick) button->addAction(action, this, Supla::ON_CLICK_2);
      if (binding.buttonEvents & Hold) {
        button->addAction(action, this, Supla::ON_PRESS);
        button->addAction(action, this, Supla::ON_HOLD);
      }
    }
    if (!enable) Supla::LocalAction::DeleteActionsHandledBy(this);
  }
} buttonListener;
#endif

bool allocateSampleBuffers(Session &session) {
  for (size_t i = 0; i < session.bindingCount; ++i) {
    auto *channel = Supla::Channel::GetByChannelNumber(session.bindings[i].channel);
    if (channel) {
      collect(*channel, [&](Field, double, bool, uint8_t) { ++session.samplesPerBuffer; });
    }
  }
  if (!session.samplesPerBuffer) return true;
  session.sampleBuffers = allocateSamples(2 * session.samplesPerBuffer);
  return session.sampleBuffers && heap_caps_get_free_size(InternalHeap) >= InternalReserve;
}

bool enqueueSnapshot(Session &session) {
  // With one queue slot, a free slot means the consumer has finished with the next buffer.
  if (!uxQueueSpacesAvailable(session.samples)) return false;
  Snapshot snapshot{session.sampleBuffers, 0};
  if (session.useSecondBuffer && snapshot.samples) snapshot.samples += session.samplesPerBuffer;
  for (size_t i = 0; i < session.bindingCount; ++i) {
    const auto &binding = session.bindings[i];
#ifdef SUPLA_BUTTON
    if (binding.buttonEvents) snapshot.buttonEvents[i] = buttonListener.pending[i].exchange(0);
#endif
    auto *channel = Supla::Channel::GetByChannelNumber(binding.channel);
    if (channel) collect(*channel, [&](Field field, double value, bool valid, uint8_t phase) {
      if (snapshot.count < session.samplesPerBuffer)
        snapshot.samples[snapshot.count] = {binding.identity, binding.channel, field, phase, valid, value};
      ++snapshot.count;
    });
  }
#ifdef SUPLA_LUA_TFT
  snapshot.gesture = session.gesture;
  snapshot.tap = session.tap;
  snapshot.tappedAt = session.tappedAt;
  session.tap = 0;
#endif
  if (snapshot.count != session.samplesPerBuffer || xQueueSend(session.samples, &snapshot, 0) != pdTRUE) return false;
  session.useSecondBuffer = !session.useSecondBuffer;
  return true;
}

bool simulationSamples(char *input, const Vm &vm, Snapshot &snapshot, size_t capacity) {
  const auto &names = FieldNames;
  char *save = nullptr;
  for (char *line = strtok_r(input, "\r\n", &save); line;
       line = strtok_r(nullptr, "\r\n", &save)) {
    char alias[24], field[16], value[24], extra;
    unsigned phase;
    if (sscanf(line, "%23s %15s %u %23s %c", alias, field, &phase, value, &extra) != 4 ||
        snapshot.count == capacity) return false;
    size_t i = 0;
    for (; i < vm.bindingCount(); ++i)
      if (!strcmp(vm.bindings()[i].alias, alias)) break;
    if (i == vm.bindingCount()) return false;
    const auto &binding = vm.bindings()[i];
#ifdef SUPLA_BUTTON
    if (const auto event = buttonEvent(field)) {
      if (phase || strcmp(value, "true") || !(binding.buttonEvents & event) ||
          snapshot.buttonEvents[i]) return false;
      snapshot.buttonEvents[i] = event;
      continue;
    }
#endif
    size_t f = 0;
    for (; f < sizeof(names) / sizeof(names[0]); ++f)
      if (!strcmp(names[f], field)) break;
    if (f == sizeof(names) / sizeof(names[0]) ||
        (f >= static_cast<size_t>(Field::Current) ? phase < 1 || phase > 3 : phase != 0))
      return false;
    const auto sampleField = static_cast<Field>(f);
    const bool valid = strcmp(value, "nil") != 0;
    double number = 0;
    if (valid && isBooleanField(sampleField)) {
      if (!strcmp(value, "true")) number = 1;
      else if (strcmp(value, "false")) return false;
    } else if (valid) {
      char *end;
      number = strtod(value, &end);
      if (*end || !isfinite(number)) return false;
    }
    for (size_t j = 0; j < snapshot.count; ++j) {
      const auto &sample = snapshot.samples[j];
      if (sample.channel == binding.channel && sample.field == sampleField &&
          sample.phase == phase) return false;
    }
    snapshot.samples[snapshot.count++] = {
      binding.identity, binding.channel, sampleField, static_cast<uint8_t>(phase), valid, number
    };
  }
  return true;
}

void addSimulationResult(Session &session, Vm &vm) {
  size_t used = strlen(session.report);
  for (size_t i = 0; i < vm.decisionCount() && used < sizeof(session.report); ++i) {
    const auto &decision = vm.decisions()[i];
    used += snprintf(session.report + used, sizeof(session.report) - used,
                     "#%u %s %s\n", decision.channel, decision.result, decision.reason);
  }
  Action actions[MaxActions];
  const size_t count = vm.takeActions(actions);
  for (size_t i = 0; i < count && used < sizeof(session.report); ++i)
    used += snprintf(session.report + used, sizeof(session.report) - used,
                     "%lu ms #%u %s\n", static_cast<unsigned long>(simulatedTime),
                     actions[i].channel, actions[i].on ? "ON" : "OFF");
  PushNotification notification;
  vm.takeNotification(notification);
  if (notification.title[0] && used < sizeof(session.report))
    used += snprintf(session.report + used, sizeof(session.report) - used,
                     "%s: %s\n%s\n", S_LUA_NOTIFICATION_PLANNED,
                     notification.title, notification.message);
  if (vm.lastLog()[0] && used < sizeof(session.report))
    snprintf(session.report + used, sizeof(session.report) - used, "%s\n", vm.lastLog());
}

void runVm(Session &session) {
  const bool simulation = session.operation != Operation::Run;
  if (simulation) simulatedTime = 0;
  auto limits = session.external ? ExternalLimits : InternalLimits;
#ifdef SUPLA_LUA_TFT
  if (session.useCanvas) limits = CanvasLimits;
#endif
  Vm vm(simulation ? simulationClock : realClock,
        session.external ? externalAlloc : internalAlloc, simulation, realClock,
        limits);
#ifdef SUPLA_LUA_TFT
  vm.stored = session.number;
#endif
  if (!vm.load(session.source.get(), session.length)) {
    snprintf(session.report, sizeof(session.report), "%s", vm.error());
  } else if (session.operation == Operation::Check) {
    snprintf(session.report, sizeof(session.report), "%s", S_LUA_CHECK_OK);
  } else if (session.operation == Operation::Simulate) {
    char *input = session.source.get() + session.length + 1;
    size_t capacity = 0;
    for (const char *line = input; capacity < MaxSamples;) {
      line += strspn(line, "\r\n");
      if (!*line) break;
      ++capacity;
      line += strcspn(line, "\r\n");
    }
    session.sampleBuffers = allocateSamples(capacity);
    Snapshot snapshot{session.sampleBuffers, 0};
    if (capacity && !snapshot.samples) {
      snprintf(session.report, sizeof(session.report), "%s", S_LUA_NO_MEMORY);
    } else if (!simulationSamples(input, vm, snapshot, capacity)) {
      snprintf(session.report, sizeof(session.report), "%s", S_LUA_INVALID_SAMPLES);
    } else {
      session.source.reset();
      if (snapshot.apply(vm)) {
        addSimulationResult(session, vm);
        if (session.simulatedAdvance) {
          simulatedTime = session.simulatedAdvance;
          if (vm.step(snapshot.samples, snapshot.count)) addSimulationResult(session, vm);
        }
        if (!session.report[0])
          snprintf(session.report, sizeof(session.report), "%s", S_LUA_NO_ACTIONS);
      }
    }
    if (vm.error()[0]) snprintf(session.report, sizeof(session.report), "%s", vm.error());
  } else {
    if (session.fromStorage) session.source.reset();
#ifdef SUPLA_LUA_TFT
    if (vm.tftTiles()) {
      session.tiles = xQueueCreate(1, sizeof(TftTiles));
      if (vm.canvas()) session.canvas = xQueueCreate(1, sizeof(Canvas));
      if (!session.tiles || (vm.canvas() && !session.canvas)) {
        snprintf(session.report, sizeof(session.report), "%s (TFT)", S_LUA_NO_MEMORY);
        return;
      }
    }
#endif
    session.bindingCount = vm.bindingCount();
    for (size_t i = 0; i < session.bindingCount; ++i) {
      const auto &binding = vm.bindings()[i];
      session.bindings[i] = {binding.identity, binding.channel, binding.output};
#ifdef SUPLA_BUTTON
      session.bindings[i].buttonEvents = binding.buttonEvents;
#endif
    }
    session.state.store(State::Ready);
    Snapshot snapshot{};
    char publishedLog[96]{};
    while (!session.stop.load()) {
      if (xQueueReceive(session.samples, &snapshot, pdMS_TO_TICKS(50)) != pdTRUE) continue;
      if (session.stop.load() || !snapshot.apply(vm)) break;
#ifdef SUPLA_LUA_TFT
      if (snapshot.tap && (snapshot.tap & ~3U) == session.tftSession.load() &&
          millis() - snapshot.tappedAt <= ActionExpiry &&
          !vm.dispatchTap(snapshot.tap & 3, snapshot.gesture)) break;
#endif
      Batch batch{};
      batch.count = vm.takeActions(batch.actions);
      batch.notification = vm.releaseNotification();
      const bool logChanged = strcmp(publishedLog, vm.lastLog()) != 0;
      if (logChanged) {
        snprintf(publishedLog, sizeof(publishedLog), "%s", vm.lastLog());
        snprintf(batch.log, sizeof(batch.log), "%s", publishedLog);
      }
      bool send = batch.count || batch.notification || logChanged;
#ifdef SUPLA_LUA_TFT
      if (vm.saveNumber) {
        batch.number = vm.stored;
        vm.saveNumber = false;
        send = true;
      }
#endif
      if (send &&
          xQueueSend(session.commands, &batch, 0) != pdTRUE) {
        heap_caps_free(batch.notification);
        snprintf(session.report, sizeof(session.report), "%s", S_LUA_QUEUE_FULL);
        break;
      }
#ifdef SUPLA_LUA_TFT
      if (session.tiles && vm.takeTftChange()) {
        if (session.canvas) xQueueOverwrite(session.canvas, vm.canvas());
        xQueueOverwrite(session.tiles, vm.tftTiles());
      }
#endif
      if (session.state.load() == State::Testing) session.state.store(State::Prepared);
    }
    if (vm.error()[0]) snprintf(session.report, sizeof(session.report), "%s", vm.error());
  }
  session.peak = vm.peak();
}

void worker(void *arg) {
  auto *session = static_cast<Session *>(arg);
  runVm(*session);
#if INCLUDE_uxTaskGetStackHighWaterMark
  SUPLA_LOG_DEBUG("Lua: minimum free task stack %u B",
                  static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
#endif
  session->state.store(State::Done);
  vTaskDelete(nullptr);
}

bool extendedAvailable() {
  return heap_caps_get_free_size(ExternalHeap) >= ExternalLimits.vmBytes &&
         heap_caps_get_largest_free_block(ExternalHeap) >= VmStartupBytes;
}

#ifdef SUPLA_LUA_TFT
bool usesCanvas(const char *source) {
  return strstr(source, "nx.tft_page") || strstr(source, "nx.tft_show") ||
         strstr(source, "nx.on_swipe") || strstr(source, "nx.storage");
}
#endif

void queueSession(Session *session) {
  if (!session || !session->source) {
    delete session;
    snprintf(report, sizeof(report), "%s", S_LUA_NO_MEMORY);
    return;
  }
  size_t internalLimit = InternalLimits.sourceBytes;
#if defined(SUPLA_LUA_TFT) && defined(CONFIG_IDF_TARGET_ESP32C6)
  session->useCanvas = usesCanvas(session->source.get());
  if (session->useCanvas) internalLimit = CanvasLimits.sourceBytes;
#endif
  if (session->length > internalLimit && !extendedAvailable()) {
    snprintf(report, sizeof(report), "%s: %u B > %u B", S_LUA_SOURCE,
             static_cast<unsigned>(session->length), static_cast<unsigned>(internalLimit));
    delete session;
    return;
  }
  candidate = session;
  queuedAt = millis();
  waitingForRequest = !session->fromStorage;
  report[0] = 0;
}

void launch() {
  auto *session = candidate;
  candidate = nullptr;
  session->external = extendedAvailable();
#ifdef SUPLA_LUA_TFT
  if (session->external && heap_caps_get_free_size(ExternalHeap) >= CanvasLimits.vmBytes)
    session->useCanvas = session->length > ExternalLimits.sourceBytes || usesCanvas(session->source.get());
  if (session->length > ExternalLimits.sourceBytes && !session->useCanvas) {
    snprintf(report, sizeof(report), "%s (PSRAM)", S_LUA_NO_MEMORY);
    delete session;
    return;
  }
  if (session->useCanvas) {
    if (auto cfg = Supla::Storage::ConfigInstance()) {
      const auto size = cfg->getBlobSize(NumberKey);
      if (size >= 6 && size <= sizeof(session->number.bytes) &&
          cfg->getBlob(NumberKey, reinterpret_cast<char *>(session->number.bytes), size))
        session->number.size = size;
    }
  }
#endif
  if (session->operation == Operation::Run) {
    session->samples = xQueueCreate(1, sizeof(Snapshot));
    session->commands = xQueueCreate(1, sizeof(Batch));
    if (!session->samples || !session->commands) {
      snprintf(report, sizeof(report), "%s (xQueueCreate)", S_LUA_NO_MEMORY);
      delete session;
      return;
    }
  }
  const size_t required = TaskStack + InternalReserve + (session->external ? 0 : VmStartupBytes);
  const auto freeBytes = heap_caps_get_free_size(InternalHeap);
  const auto largest = heap_caps_get_largest_free_block(InternalHeap);
  session->state.store(State::Loading);
  if (freeBytes < required || largest < TaskStack) {
    snprintf(report, sizeof(report), "%s\nDRAM: %u / %u B\n%s: %u / %u B",
             S_LUA_NO_MEMORY, static_cast<unsigned>(freeBytes), static_cast<unsigned>(required),
             S_LARGEST_FREE_BLOCK, static_cast<unsigned>(largest), static_cast<unsigned>(TaskStack));
  } else if (xTaskCreate(worker, "NX Lua", TaskStack, session, tskIDLE_PRIORITY + 1, nullptr) != pdPASS) {
    snprintf(report, sizeof(report), "%s (xTaskCreate)", S_LUA_NO_MEMORY);
  } else {
    candidate = session;
    report[0] = 0;
    return;
  }
  delete session;
}

void startSavedScript() {
  if (!LittleFS.begin()) {
    snprintf(report, sizeof(report), "%s", S_LUA_READ_ERROR);
    return;
  }
  if (!LittleFS.exists(SourcePath)) return;
  size_t length = 0;
  bool autostart = true;
  auto source = readSource(SourcePath, length, &autostart);
  if (!source) {
    snprintf(report, sizeof(report), "%s", S_LUA_READ_ERROR);
    return;
  }
  if (!autostart) return;
  auto *session = new (std::nothrow) Session;
  if (session) {
    session->operation = Operation::Run;
    session->fromStorage = true;
    session->length = length;
    session->source = std::move(source);
  }
  queueSession(session);
}

void releaseTask(Session *&session) {
#ifdef SUPLA_BUTTON
  if (session == active) buttonListener.listen(*session, false);
#endif
  delete session;
  session = nullptr;
  taskFinishedAt = millis();
}

void finish(Session *&session) {
  if (session->report[0]) snprintf(report, sizeof(report), "%s", session->report);
  const auto used = strlen(report);
  if (used < sizeof(report))
    snprintf(report + used, sizeof(report) - used, "\nVM %u B (%s)",
             static_cast<unsigned>(session->peak), session->external ? "PSRAM" : "RAM");
  releaseTask(session);
}

void sendNotification(const PushNotification &notification, uint32_t now) {
  notificationReportAt = now;
  static uint32_t lastAttempt = 0;
  static bool attempted = false;
  if (now - notification.requestedAt > ActionExpiry) {
    notificationReport = S_LUA_NOTIFICATION_EXPIRED;
  } else if (attempted && now - lastAttempt < NotificationInterval) {
    notificationReport = S_LUA_NOTIFICATION_LIMIT;
  } else {
    lastAttempt = now;
    attempted = true;
    const bool submitted = notificationRegistered &&
        Supla::Notification::Send(NotificationContext, notification.title, notification.message);
    notificationReport = submitted ? S_LUA_NOTIFICATION_SUBMITTED : S_LUA_NOTIFICATION_UNAVAILABLE;
  }
}



class Page : public Supla::CustomHtmlElement {
 public:
  Page() : CustomHtmlElement("/lua", Supla::HTML_SECTION_BUTTON_AFTER) {}

  MenuGroup getMenuGroup() const override { return MenuGroup::Integrations; }

  void send(Supla::WebSender *sender) override {
    sender->tag("a").attr("href", getUrl()).attr("class", "wide-link").body(S_LUA_TITLE);
  }

  void sendCustom(Supla::WebSender *sender) override {
    waitingForRequest = false;
    auto *web = static_cast<Supla::EspWebServer *>(Supla::WebServer::Instance());
    if (web && web->getServerPtr()->hasArg("result")) {
      sendResult(sender);
      sendDelete(sender);
      return;
    }
    sender->tag("h2").body(S_LUA_TITLE);
    sender->send(
        "<style>"
        ".lua-card{padding:12px}"
        ".lua-card #lua-status{overflow-wrap:anywhere;margin-bottom:8px}"
        ".lua-channel span{color:#465950;font-size:13px}"
        "#lua-status p:first-child{font-size:16px;font-weight:bold}"
        "#lua-summary button{margin:0;min-height:34px;padding:4px}"
        ".lua-card[data-nx-page] p{margin-bottom:12px}"
        ".lua-card [value=delete]{color:#a32222;background:white;border-color:#e7bcbc}"
        ".lua-card details a{display:block;color:#17553c}"
        ".lua-card pre,.lua-card code{white-space:pre-wrap;overflow-wrap:anywhere}"
        ".lua-card pre,.lua-channel code{background:#f1f5f3;padding:8px;border-radius:6px}"
        ".lua-card .form-field{display:block;padding:12px 0;margin:0;border-color:#d6e1db}"
        ".lua-card .form-field:first-of-type{padding-top:0}"
        ".lua-card .form-field:last-of-type{padding-bottom:0}"
        ".lua-card .form-field label{display:block;width:auto;margin:0 0 6px;color:#24332c}"
        ".lua-card .form-field input[type=checkbox]{width:auto;margin:0 6px 0 0}"
        ".lua-card label[for=nxsource],.lua-card summary{font-size:16px;font-weight:bold}"
        ".lua-card summary{cursor:pointer;color:#17553c;padding:4px 0}"
        ".lua-card details[open] summary{margin-bottom:8px}"
        ".lua-card .form-field textarea{display:block;width:100%;padding:10px;"
        "margin-bottom:12px;background:#f8faf9;font:14px/1.5 monospace;tab-size:2}"
        ".lua-card #nxadvance{display:block;padding:8px}"
        ".lua-actions{display:grid;grid-template-columns:1fr 2fr;gap:8px}"
        ".lua-card button,.lua-actions button{min-height:44px;font-size:15px;padding:8px 4px;"
        "margin-top:10px;box-shadow:none;border-radius:7px;text-transform:none;font-weight:bold;"
        "background:#edf5f0;color:#174e36;border:1px solid #b7cfbf}"
        ".lua-actions button{margin:0;background:white}"
        ".lua-actions [value=run]{background:#102e21;color:white;border-color:#102e21}"
        ".lua-card button:active,.lua-actions button:active{filter:brightness(.9)}"
        "@media(max-width:470px){.lua-actions{grid-template-columns:1fr}}"
        ".lua-channel code,.lua-channel span{display:block;margin:4px 0}"
        "#lua-search{width:100%;padding:9px;border:1px solid #b7cfbf;border-radius:7px}"
        "#lua-count{display:block;color:#465950;margin:6px 0}"
        ".lua-channel{overflow-wrap:anywhere;border-top:1px solid #d6e1db}"
        ".lua-channel summary{padding:10px 0;font-size:15px}"
        ".lua-channel summary span{margin:2px 0 0 18px;font-weight:normal}"
        ".lua-channel[open]{padding-bottom:12px}"
        ".lua-channel .lua-actions{grid-template-columns:repeat(auto-fit,minmax(min(100%,165px),1fr));margin-top:10px}"
        "</style>");
    Supla::sendPageTabs(sender, {
        {"script", PSTR(S_LUA_SCRIPT)}, {"channels", PSTR(S_LUA_CHANNEL_TAB)},
        {"simulation", PSTR(S_LUA_SIMULATION)}});
    sender->tag("div").attr("id", "lua-summary").attr("class", "box lua-card").attr("data-nx-page", "script channels simulation").body([&]() {
      sendResult(sender);
      sender->tag("button").attr("type", "button").attr("onclick", "nxLuaRefresh()")
          .body(S_LUA_REFRESH);
    });
    sender->send(
        "<script>"
        "document.addEventListener('nx-tab',function(e){"
        "for(const f of ['nxsamples','nxadvance'])document.getElementById(f).disabled=e.detail!=='simulation'});"
        "function nxLuaEdit(){nxShowTab('script');const e=document.getElementById('nxsource');"
        "e.focus();e.scrollTop=0;document.getElementById('nx-tabs').scrollIntoView()}"
        "function nxLuaFilter(){"
        "const q=document.getElementById('lua-search').value.trim().toLowerCase();"
        "const rows=document.querySelectorAll('#lua-channels details');let n=0;"
        "for(const row of rows){"
        "const match=/^#?\\d+$/.test(q)?Number(q.replace('#',''))===Number(row.dataset.channel):"
        "(row.querySelector('summary').textContent+' '+row.querySelector('code').textContent.split(',')[0]"
        "+' '+Array.from(row.querySelectorAll('p'),p=>p.textContent.split('—')[0]).join(' ')).toLowerCase().includes(q);"
        "row.hidden=!match;if(match)n++}"
        "document.getElementById('lua-count').textContent=n+' / '+rows.length}"
        "async function nxLuaCopy(btn,text){"
        "const t=document.createElement('textarea');t.value=text;t.readOnly=true;"
        "t.style.cssText='width:100%;height:8em';let ok=false;"
        "try{await navigator.clipboard.writeText(text);ok=true}catch(e){"
        "btn.after(t);t.select();try{ok=document.execCommand('copy')}catch(e){}}"
        "if(ok)t.remove();else t.onblur=()=>t.remove();"
        "if(!btn.dataset.label)btn.dataset.label=btn.textContent;"
        "btn.textContent=ok?'" S_LUA_COPIED "':'" S_LUA_MANUAL_COPY "';"
        "clearTimeout(btn.copyTimer);btn.copyTimer=setTimeout(()=>btn.textContent=btn.dataset.label,2500)}"
        "function nxLuaCopyAll(btn){"
        "const lines=['-- " S_LUA_EXPORT "',"
        "'-- " S_LUA_EXPORT_RULES "'];"
        "for(const row of document.querySelectorAll('#lua-channels details')){"
        "const title=Array.from(row.querySelector('summary').childNodes,n=>n.textContent).join(' ').replace(/\\s+/g,' ');"
        "const fields=Array.from(row.querySelectorAll('p'),p=>p.textContent.split(' — ')[0]);"
        "lines.push('-- '+title+' | '+row.querySelector('summary + span').textContent+' | '+fields.join(', '),"
        "row.querySelector('code').textContent)}"
        "lines.push('', '-- " S_LUA_EXPORT_EXAMPLES "',"
        "'-- 1. " S_LUA_LOG_EX "',"
        "'-- nx.on_start(function() nx.log(\"" S_LUA_TEST_MSG "\") end)',"
        "'-- 2. " S_LUA_PUSH_EX "',"
        "'-- nx.on_start(function() nx.notify(\"Generic NX\", \"" S_LUA_TEST_MSG "\") end)',"
        "'-- 3. " S_LUA_TIMER_EX "',"
        "'-- nx.on_start(function()',"
        "'--   nx.after(\"test\", 5000, function() nx.log(\"" S_LUA_TIMER_MSG "\") end)',"
        "'-- end)',"
        "'-- 4. " S_LUA_TEMP_EX "',"
        "'-- local function readTemp()',"
        "'--   local t = nx.get(\"sensor\", \"temperature\")',"
        "'--   if t == nil then nx.log(\"" S_NO_DATA "\") return end',"
        "'--   nx.log(t .. \" °C\")',"
        "'-- end',"
        "'-- nx.on_start(readTemp)',"
        "'-- nx.on(\"sensor\", \"change\", readTemp)',"
        "'-- 5. " S_LUA_HUM_EX "',"
        "'-- local notified = false',"
        "'-- local function checkHumidity()',"
        "'--   local h = nx.get(\"sensor\", \"humidity\")',"
        "'--   if h == nil then nx.log(\"" S_NO_DATA "\") return end',"
        "'--   nx.log(h .. \" %\")',"
        "'--   if h <= 70 then notified = false',"
        "'--   elseif not notified then notified = nx.notify(\"Generic NX\", \"" S_LUA_HUM_MSG "\") end',"
        "'-- end',"
        "'-- nx.on_start(checkHumidity)',"
        "'-- nx.on(\"sensor\", \"change\", checkHumidity)',"
        "'-- 6. " S_LUA_STATE_EX "',"
        "'-- local function readState()',"
        "'--   local state = nx.get(\"relay\", \"state\")',"
        "'--   if state == nil then nx.log(\"" S_NO_DATA "\") return end',"
        "'--   nx.log(state and \"" S_ON "\" or \"" S_OFF "\")',"
        "'-- end',"
        "'-- nx.on_start(readState)',"
        "'-- nx.on(\"relay\", \"change\", readState)',"
        "'-- 7. humidity / relay',"
        "'-- local function fan()',"
        "'--   local h = nx.get(\"sensor\", \"humidity\")',"
        "'--   if h == nil then return end',"
        "'--   if h > 70 then nx.action(\"relay\", \"on\")',"
        "'--   elseif h < 60 then nx.action(\"relay\", \"off\") end',"
        "'-- end',"
        "'-- nx.on_start(fan)',"
        "'-- nx.on(\"sensor\", \"change\", fan)',"
        "'-- 8. current L1 / push',"
        "'-- local notified = false',"
        "'-- local function check()',"
        "'--   local a = nx.get(\"meter\", \"current\", 1)',"
        "'--   if a == nil then return end',"
        "'--   if a <= 10 then notified = false',"
        "'--   elseif not notified then notified = nx.notify(\"L1\", \"L1 > 10 A\") end',"
        "'-- end',"
        "'-- nx.on_start(check)',"
        "'-- nx.on(\"meter\", \"change\", check)',"
        "'-- 9. open / timer 30 s',"
        "'-- local function door()',"
        "'--   if nx.get(\"contact\", \"open\") ~= true then nx.cancel(\"door\") return end',"
        "'--   nx.after(\"door\", 30000, function()',"
        "'--     if nx.get(\"contact\", \"open\") == true then nx.log(\"open 30 s\") end',"
        "'--   end)',"
        "'-- end',"
        "'-- nx.on_start(door)',"
        "'-- nx.on(\"contact\", \"change\", door)',"
#ifdef SUPLA_HVAC
        "'-- " S_HVAC_HEAT " / relay',"
        "'-- local function pump()',"
        "'--   local h = nx.get(\"heat\", \"heating\")',"
        "'--   if h ~= nil then nx.action(\"relay\", h and \"on\" or \"off\") end',"
        "'-- end',"
        "'-- nx.on_start(pump)',"
        "'-- nx.on(\"heat\", \"change\", pump)',"
#endif
#ifdef SUPLA_BUTTON
        "'-- " S_FN_BUTTON "',"
        "'-- nx.on(\"button\", \"change\", function()',"
        "'--   if nx.get(\"button\", \"pressed\") then nx.log(\"pressed\") end',"
        "'-- end)',"
        "'-- nx.on(\"button\", \"click\", function() nx.log(\"click\") end)',"
        "'-- nx.on(\"button\", \"double_click\", function() nx.log(\"double click\") end)',"
        "'-- nx.on(\"button\", \"hold\", function() nx.log(\"hold\") end)',"
#endif
        "'-- " S_LUA_EXPORT_TEST "',"
#ifdef SUPLA_HVAC
        "'-- heat heating 0 true',"
#endif
#ifdef SUPLA_BUTTON
        "'-- button pressed 0 false', '-- button double_click 0 true',"
#endif
        "'-- sensor humidity 0 85', '-- meter current 1 10.5', '-- sensor temperature 0 nil');"
        "nxLuaCopy(btn,lines.join('\\n'))}"
        "function nxLuaBinding(btn,insert){"
        "const b=btn.closest('details').querySelector('code').textContent;"
        "if(insert){const e=document.getElementById('nxsource');"
        "if(!e.value.split('\\n').includes(b))e.setRangeText(b+'\\n',0,0,'end');"
        "nxLuaEdit();return}"
        "nxLuaCopy(btn,b)}"
        "let nxLuaPending=null;"
        "async function nxLuaRefresh(response,request){"
        "const status=document.getElementById('lua-status');"
        "try{"
        "const r=await(response||fetch('/lua',{cache:'no-store'}));"
        "const t=await r.text();"
        "if(request&&request!==nxLuaPending)return;"
        "if(!r.ok){status.textContent=t;return}"
        "const d=new DOMParser().parseFromString(t,'text/html');"
        "const incoming=d.getElementById('lua-status');"
        "if(incoming)status.replaceWith(incoming);"
        "const deletion=d.getElementById('lua-delete');"
        "if(deletion)document.getElementById('lua-delete').replaceWith(deletion);"
        "const channels=d.getElementById('lua-channels');"
        "if(channels){const old=document.getElementById('lua-channels');"
        "for(const row of old.querySelectorAll('details[open]')){"
        "const next=channels.querySelector('[data-channel=\"'+row.dataset.channel+'\"]');"
        "if(next)next.open=true}"
        "old.replaceWith(channels);nxLuaFilter()}"
        "return incoming&&incoming.hasAttribute('data-busy');"
        "}catch(e){if(!request||request===nxLuaPending)status.textContent=String(e)}"
        "}"
        "async function nxLuaSubmit(e){"
        "e.preventDefault();"
        "const op=e.submitter?e.submitter.value:'check';"
        "if(nxLuaPending&&(op!=='stop'||nxLuaPending.get('operation')==='stop'))return;"
        "if(op!=='stop'&&!document.getElementById('nxsource').value.trim()){nxLuaEdit();return}"
        "document.getElementById('lua-summary').scrollIntoView();"
        "const body=new URLSearchParams(new FormData(e.target));"
        "body.set('operation',op);"
        "body.set('statusOnly','1');"
        "nxLuaPending=body;"
        "let busy=await nxLuaRefresh(fetch('/lua',{method:'POST',body,cache:'no-store'}),body);"
        "for(const wait of [150,350,750,1000,1500,2000,1500]){"
        "if(!busy)break;"
        "await new Promise(resolve=>setTimeout(resolve,wait));"
        "if(nxLuaPending!==body)return;"
        "busy=await nxLuaRefresh(fetch('/lua?result=1',{cache:'no-store'}),body);"
        "}"
        "if(nxLuaPending===body)nxLuaPending=null;"
        "}"
        "</script>");
    sendEditor(sender);
    sender->tag("div").attr("class", "box lua-card").attr("data-nx-page", "channels").body([&]() {
      sender->tag("h3").body(S_LUA_CHANNELS);
      sender->voidTag("input").attr("type", "search").attr("id", "lua-search")
          .attr("placeholder", S_LUA_SEARCH).attr("aria-label", S_LUA_SEARCH)
          .attr("oninput", "nxLuaFilter()").finish();
      sender->tag("small").attr("id", "lua-count").attr("aria-live", "polite").body("");
      sender->tag("button").attr("type", "button").attr("id", "lua-copy-all")
          .attr("onclick", "nxLuaCopyAll(this)").body(S_LUA_COPY_ALL);
      sender->tag("div").attr("id", "lua-channels").body([&]() { sendChannels(sender); });
    });
    sender->send("<script>nxLuaFilter()</script>");
  }

  void sendResult(Supla::WebSender *sender) {
    sender->tag("div").attr("id", "lua-status").attr("aria-live", "polite")
        .attrIf("data-busy", candidate != nullptr)
        .body([&]() { sendStatus(sender); });
  }

  void sendStatus(Supla::WebSender *sender) {
    sender->tag("p").body(candidate ? S_LUA_BUSY : active ? S_LUA_RUNNING : S_LUA_STOPPED);
    if (!active && !candidate && !report[0] && LittleFS.begin() && LittleFS.exists(SourcePath))
      sender->tag("p").body(S_LUA_RESTART_HINT);
    if (report[0]) sender->tag("pre").body(report);
    if (actionReport[0]) sender->tag("p").body(actionReport);
    if (notificationReport) {
      char age[64];
      snprintf(age, sizeof(age), S_LUA_NOTIFICATION_AGE,
               static_cast<unsigned long>((millis() - notificationReportAt) / 1000));
      sender->tag("strong").body(age);
      sender->tag("p").body(notificationReport);
    }
    if (scriptLog[0]) sender->tag("pre").body(scriptLog);
  }

  void sendEditor(Supla::WebSender *sender) {
    size_t length = 0;
    bool autostart = true;
    auto source = readSource(SourcePath, length, &autostart);
    sender->tag("form").attr("method", "post").attr("action", getUrl())
        .attr("class", "box lua-card").attr("data-nx-page", "script simulation")
        .attr("onsubmit", "return nxLuaSubmit(event)").body([&]() {
      sender->sendCsrfField();
      sender->tag("div").attr("class", "form-field").attr("data-nx-page", "script").body([&]() {
        sender->tag("label").attr("for", "nxsource").body(S_LUA_SOURCE);
        sender->tag("textarea").attr("name", "source").attr("id", "nxsource")
            .attr("spellcheck", "false").attr("placeholder", S_LUA_PLACEHOLDER)
            .attr("rows", 14).attr("maxlength", MaxSourceBytes)
            .body([&]() {
              sender->send("\n");
              if (source) sender->sendSafe(source.get(), static_cast<int>(length));
            });
        sender->tag("label").body([&]() {
          sender->voidTag("input").attr("type", "checkbox").attr("name", "autostart")
              .attr("value", "1").attrIf("checked", autostart).finish();
          sender->sendSafe(S_LUA_AUTOSTART);
        });
        sender->tag("div").attr("class", "lua-actions").body([&]() {
          button(sender, "check", S_LUA_CHECK);
          button(sender, "run", S_LUA_RUN);
        });
      });
      sender->tag("div").attr("class", "form-field").attr("data-nx-page", "simulation").body([&]() {
        sender->tag("p").body(S_LUA_SIM_HELP);
        sender->tag("label").attr("for", "nxsamples").body(S_LUA_DATA_HELP);
        sender->tag("textarea").attr("name", "samples").attr("id", "nxsamples")
            .attr("placeholder", "klimat_53 humidity 0 85")
            .attr("spellcheck", "false").attr("rows", 4).attr("maxlength", 767).body("");
        sender->tag("label").attr("for", "nxadvance").body(S_LUA_DELAY);
        sender->voidTag("input").attr("id", "nxadvance").attr("name", "advance")
            .attr("type", "number").attr("min", 0).attr("max", 86400000).attr("value", 0).finish();
        button(sender, "simulate", S_LUA_SIMULATE);
        sender->tag("p").body(S_LUA_RESULT);
      });
    });
    sender->tag("form").attr("method", "post").attr("action", getUrl())
        .attr("class", "box lua-card").attr("data-nx-page", "script")
        .attr("onsubmit", "return event.submitter && event.submitter.value==='stop'?nxLuaSubmit(event):true").body([&]() {
      sender->sendCsrfField();
      button(sender, "stop", S_LUA_STOP);
      sendDelete(sender);
    });
  }

  void sendDelete(Supla::WebSender *sender) {
    sender->tag("div").attr("id", "lua-delete").body([&]() {
      if (LittleFS.exists(SourcePath) || LittleFS.exists(PreviousPath)) {
        sender->tag("button").attr("type", "submit").attr("name", "operation").attr("value", "delete")
            .attr("onclick", "return confirm('" S_LUA_CONFIRM_DELETE "')").body(S_LUA_DELETE);
      }
    });
  }

  void sendChannels(Supla::WebSender *sender) {
    const auto token = deviceToken();
    for (auto *channel = Supla::Channel::Begin(); channel; channel = channel->next()) {
      const int i = channel->getChannelNumber();
      if (i < 0 || i > UINT8_MAX) continue;
      const auto info = channelInfo(*channel);
      if (!info.name) continue;
      sender->tag("details").attr("class", "lua-channel").attr("data-channel", i).body([&]() {
        const bool writable = canWrite(i);
        char line[112];
        const char *source = isZigbee(i) ? " Zigbee" : "";
#ifdef SUPLA_IO_EXPANDER
        if (expanderPin(i)) source = " · " S_LUA_EXPANDER;
#endif
        snprintf(line, sizeof(line), "#%d · %s%s", i, info.name, source);
        sender->tag("summary").body([&]() {
          sender->sendSafe(line);
          if (channel->getInitialCaption()) sender->tag("span").body(channel->getInitialCaption());
        });
        sender->tag("span").body(writable ? S_LUA_CONTROL : S_LUA_READ_ONLY);
        collect(*channel, [&](Field field, double value, bool valid, uint8_t phase) {
          if ((phase == 2 && (channel->getFlags() & SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED)) ||
              (phase == 3 && (channel->getFlags() & SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED))) return;
          const char *labels[] = {S_STATE, S_LUA_OPEN,
#ifdef SUPLA_HVAC
                                  S_HVAC_HEAT,
#endif
#ifdef SUPLA_BUTTON
                                  S_PRESS,
#endif
                                  S_TEMPERATURE, S_HUMIDITY, S_VALUE, S_CURRENT, S_POWER, S_VOLTAGE};
          const char *units[] = {" °C", " %", "", " A", " W", " V"};
          const auto f = static_cast<size_t>(field);
          char reading[32] = S_NO_DATA " (nil)";
          if (valid) {
            if (isBooleanField(field))
              snprintf(reading, sizeof(reading), "%s (%s)", value ? S_ON : S_OFF, value ? "true" : "false");
            else
              snprintf(reading, sizeof(reading), "%.*f%s", field == Field::Current ? 3 : 2, value,
                       units[f - static_cast<size_t>(Field::Temperature)]);
          }
          char suffix[8] = {};
          if (phase) snprintf(suffix, sizeof(suffix), " L%u", phase);
          snprintf(line, sizeof(line), "%s%s (%s) — %s", labels[f], suffix, FieldNames[f], reading);
          sender->tag("p").body(line);
        });
        snprintf(line, sizeof(line), "nx.bind(\"%s_%d\", %d, %lu, %s)", info.alias, i, i,
                 static_cast<unsigned long>(bindingToken(token, *channel)),
                 writable ? "true" : "false");
        sender->tag("code").body(line);
        sender->tag("div").attr("class", "lua-actions").body([&]() {
          sender->tag("button").attr("type", "button").attr("onclick", "nxLuaBinding(this,false)")
              .body(S_LUA_COPY);
          sender->tag("button").attr("type", "button").attr("onclick", "nxLuaBinding(this,true)")
              .body(S_LUA_INSERT);
        });
      });
    }
  }

  bool handlePost(Supla::EspWebServer *web) override {
    auto *server = web->getServerPtr();
    if (server->args() < 2 || server->argName(0) != "csrf" ||
        !web->isCsrfTokenValid(server->arg(0).c_str())) {
      server->send(400, "text/plain", "Invalid Lua form");
      return true;
    }
    const auto command = server->arg("operation");
    if (command == "stop" || command == "delete") {
      stop();
      snprintf(report, sizeof(report), "%s", S_LUA_STOPPED);
      if (command == "delete" &&
          (!LittleFS.begin() ||
           (LittleFS.exists(PreviousPath) && !LittleFS.remove(PreviousPath)) ||
           (LittleFS.exists(SourcePath) && !LittleFS.remove(SourcePath))))
        snprintf(report, sizeof(report), "%s", S_LUA_STORAGE_ERROR);
    } else if (command == "check" || command == "simulate" || command == "run") {
      if (candidate) {
        snprintf(report, sizeof(report), "%s", S_LUA_BUSY);
      } else {
        const auto source = server->arg("source");
        const auto samples = server->arg("samples");
        const auto advance = server->arg("advance");
        char *end;
        const auto ms = strtoul(advance.c_str(), &end, 10);
        if (!source.length() || source.length() > MaxSourceBytes ||
            samples.length() >= 768 ||
            advance.length() > 8 || *end || ms > 86400000 ||
            memchr(source.c_str(), 0, source.length()) ||
            memchr(samples.c_str(), 0, samples.length())) {
          server->send(400, "text/plain", "Invalid Lua input size or value");
          return true;
        }
        auto *session = new (std::nothrow) Session;
        if (session) {
          session->length = source.length();
          session->autostart = server->arg("autostart") == "1";
          session->operation = command == "run" ? Operation::Run :
                               command == "check" ? Operation::Check : Operation::Simulate;
          session->simulatedAdvance = ms;
          const size_t inputBytes = session->operation == Operation::Simulate ? samples.length() + 1 : 0;
          session->source.reset(static_cast<char *>(allocateBuffer(source.length() + 1 + inputBytes)));
          if (session->source) {
            memcpy(session->source.get(), source.c_str(), source.length() + 1);
            if (inputBytes) memcpy(session->source.get() + source.length() + 1, samples.c_str(), inputBytes);
          }
        }
        queueSession(session);
      }
    } else {
      server->send(400, "text/plain", "Invalid Lua operation");
      return true;
    }
    server->sendHeader("Location", server->arg("statusOnly") == "1" ? "/lua?result=1" : getUrl());
    server->send(303);
    return true;
  }

 private:
  static void button(Supla::WebSender *sender, const char *operation, const char *label) {
    sender->tag("button").attr("type", "submit").attr("name", "operation")
        .attr("value", operation).body(label);
  }
};

}  // namespace

#ifdef SUPLA_LUA_TFT
uint32_t tftSession() {
  if (!active || active->state.load() != State::Running || active->stop.load() || !active->tiles) return 0;
  return active->tftSession.load();
}

bool readTftTiles(TftTiles &out) {
  const uint32_t session = tftSession();
  if (!session || xQueuePeek(active->tiles, &out, 0) != pdTRUE) return false;
  out.session = session;
  return true;
}

bool readCanvas(Canvas &out) {
  return tftSession() && active->canvas && xQueuePeek(active->canvas, &out, 0) == pdTRUE;
}

bool tapTftTile(uint32_t token, Gesture gesture) {
  if (!active || active->state.load() != State::Running || active->stop.load() ||
      !active->tiles || active->tap || (token & ~3U) != active->tftSession.load()) return false;
  active->gesture = gesture;
  active->tap = token;
  active->tappedAt = millis();
  return true;
}

static void invalidateTftTaps() {
  if (!active) return;
  static uint32_t sessionId = 0;
  sessionId += 4;
  if (!sessionId) sessionId = 4;
  active->tap = 0;
  active->tftSession.store(sessionId);
}
#endif

void registerPage() {
  static Page page;
  notificationRegistered = Supla::Notification::RegisterNotification(NotificationContext);
}

void stop() {
  if (candidate) candidate->stop.store(true);
  if (active) active->stop.store(true);
}

void iterate() {
  static bool firstIteration = true;
  if (firstIteration) {
    firstIteration = false;
    if (!candidate && !active && !report[0]) startSavedScript();
  }
  if (active && active->state.load() == State::Done) {
    if (candidate && candidate->state.load() == State::Queued && candidate->operation == Operation::Run)
      releaseTask(active);
    else
      finish(active);
  }
  if (candidate && candidate->state.load() == State::Queued) {
    const uint32_t now = millis();
    if (candidate->stop.load()) {
      delete candidate;
      candidate = nullptr;
    } else if (now - taskFinishedAt >= TaskCleanupInterval &&
               (!waitingForRequest || now - queuedAt >= RequestReleaseInterval)) {
      if (candidate->operation == Operation::Run && active) {
        active->stop.store(true);
      } else {
        if (candidate->operation == Operation::Run && candidate->length > InternalLimits.sourceBytes &&
            now - queuedAt < RegistrationGraceMs) {
          const auto status = SuplaDevice.getCurrentStatus();
          if (status != STATUS_REGISTERED_AND_READY && status != STATUS_OFFLINE_MODE &&
              status != STATUS_SUPLA_PROTOCOL_DISABLED && status != STATUS_CONFIG_MODE) return;
        }
        launch();
      }
    }
  }
  if (candidate) {
    const auto state = candidate->state.load();
    if (state == State::Done) {
      if (!candidate->stop.load() || candidate->report[0]) finish(candidate);
      else releaseTask(candidate);
    } else if ((state == State::Ready || state == State::Prepared) && !candidate->stop.load()) {
      if (!checkBindings(*candidate, deviceToken())) {
        snprintf(report, sizeof(report), "%s", S_LUA_BINDING_ERROR);
        candidate->stop.store(true);
      } else if (state == State::Ready && !allocateSampleBuffers(*candidate)) {
        snprintf(report, sizeof(report), "%s", S_LUA_NO_MEMORY);
        candidate->stop.store(true);
      } else if (state == State::Ready) {
        candidate->state.store(State::Testing);
        if (!enqueueSnapshot(*candidate)) {
          snprintf(report, sizeof(report), "%s", S_LUA_QUEUE_FULL);
          candidate->stop.store(true);
        }
      } else if (!candidate->fromStorage && !saveSource(*candidate)) {
        snprintf(report, sizeof(report), "%s", S_LUA_STORAGE_ERROR);
        candidate->stop.store(true);
      } else {
        active = candidate;
        candidate = nullptr;
#ifdef SUPLA_BUTTON
        buttonListener.listen(*active, true);
#endif
#ifdef SUPLA_LUA_TFT
        invalidateTftTaps();
#endif
        active->source.reset();
        active->state.store(State::Running);
        snprintf(report, sizeof(report), "%s (%s)", S_LUA_RUNNING,
                 active->external ? "PSRAM" : "RAM");
        actionReport[0] = 0;
        scriptLog[0] = 0;
        notificationReport = nullptr;
      }
    }
  }
  if (!active || active->state.load() == State::Done || active->stop.load()) return;

  const uint32_t now = millis();
  Batch batch{};
  const bool hasCommands = xQueueReceive(active->commands, &batch, 0) == pdTRUE;
  if (!hasCommands && now - active->lastSample < SampleInterval) return;
  std::unique_ptr<PushNotification, decltype(&heap_caps_free)> notification(batch.notification, heap_caps_free);
  const auto token = deviceToken();
  if (!checkBindings(*active, token)) {
    snprintf(report, sizeof(report), "%s", S_LUA_BINDING_ERROR);
    active->stop.store(true);
    return;
  }
#ifdef SUPLA_LUA_TFT
  if (batch.number.size) {
    auto cfg = Supla::Storage::ConfigInstance();
    if (cfg && cfg->setBlob(NumberKey, reinterpret_cast<const char *>(batch.number.bytes), batch.number.size))
      cfg->saveWithDelay(1000);
    else
      snprintf(report, sizeof(report), "%s", S_LUA_STORAGE_ERROR);
  }
#endif
  if (batch.log[0]) snprintf(scriptLog, sizeof(scriptLog), "%s", batch.log);
  for (size_t i = 0; i < batch.count; ++i) {
    const auto &action = batch.actions[i];
    bool executed = false;
    auto *relay = relayFor(action.channel);
    auto *channel = Supla::Channel::GetByChannelNumber(action.channel);
    if (relay && channel && channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY &&
        now - action.requestedAt <= ActionExpiry) {
      relay->handleAction(0, action.on ? Supla::TURN_ON : Supla::TURN_OFF);
      executed = channel->getValueBool() == action.on;
    }
    snprintf(actionReport, sizeof(actionReport), "#%u %s: %s", action.channel,
             action.on ? "ON" : "OFF", executed ? S_LUA_ACTION_DONE : S_LUA_ACTION_REJECTED);
  }
  if (notification) sendNotification(*notification, now);
  if (now - active->lastSample < SampleInterval) return;
  active->lastSample = now;
  if (!enqueueSnapshot(*active)) {
    snprintf(report, sizeof(report), "%s", S_LUA_QUEUE_FULL);
    active->stop.store(true);
  }
}

}  // namespace NxLua
#endif
