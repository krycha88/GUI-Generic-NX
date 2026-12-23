// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "io_expander.h"
#include "../language/language.h"
#include <Arduino.h>
#include <supla/log_wrapper.h>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif

#ifdef SUPLA_IO_EXPANDER

#include "../html/web_message.h"
#include "../html/gpio_parameter.h"
#ifdef SUPLA_BUTTON_LOCKS
#include "../html/button_parameter.h"
#endif
#include "../network/flash_web.h"
#include "../template/template_board.h"
#ifdef SUPLA_ADC
#include "../sensor/AdcPin.h"
#endif
#include "pcf8575.h"
#include "pca9535.h"
#include "../device/device_config.h"
#include "../device/channel_manager.h"
#include "../device/storage.h"
#include "../device/output_startup.h"
#include "../device/lighting_settings.h"
#ifdef SUPLA_OUTPUT_PROTECTION
#include "../device/output_protection.h"
#endif

#include <SuplaDevice.h>
#include <Wire.h>
#include <supla/actions.h>
#include <supla/storage/config_tags.h>
#include <supla/control/action_trigger.h>
#include <supla/control/button.h>
#include <supla/control/relay.h>
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
#include <supla/control/group_button_control_rgbw.h>
#endif
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
#include <supla/control/lighting_pwm_leds.h>
#endif
#ifdef SUPLA_ROLLERSHUTTER
#include <supla/control/roller_shutter.h>
#include <supla/io/io_pin.h>
#endif
#include <supla/sensor/binary.h>
#include <supla/storage/storage.h>
#include <memory>
#include <new>
#include <stdlib.h>
#include <ctype.h>

#ifdef SUPLA_PCF8574
#include <supla/io/PCF8574.h>
#endif
#ifdef SUPLA_MCP23017
#include <supla/io/MCP23017.h>
#endif
#ifdef SUPLA_PCA9685
#include <supla/io/PCA9685.h>
#endif

namespace Supla {
namespace IoExpander {
namespace {

#ifdef SUPLA_MCP23017
class MCP23017OutputInit : public Supla::Io::MCP23017 {
 public:
  using Supla::Io::MCP23017::MCP23017;

  void customPinMode(int channelNumber, uint8_t pin, uint8_t mode) override {
    if (pin < 16 && mode == OUTPUT)
      mcp_.write16((outState_ >> 8) | (outState_ << 8));
    Supla::Io::MCP23017::customPinMode(channelNumber, pin, mode);
  }
};
#endif

constexpr char kConfigKey[] = "ioExpanders";
constexpr uint8_t kConfigVersion = 4;
constexpr size_t kJsonLimit = 8192;
constexpr uint8_t BUTTON_TYPE_MASK = 0x06;
constexpr uint8_t BUTTON_TYPE_SHIFT = 1;
constexpr uint8_t BUTTON_FUNCTION_MASK = 0x38;
constexpr uint8_t BUTTON_FUNCTION_SHIFT = 3;
constexpr uint8_t BUTTON_CONFIG_FLAG = 0x40;
uint8_t decodeButtonFunction(uint8_t flags) {
  uint8_t function = (flags & BUTTON_FUNCTION_MASK) >> BUTTON_FUNCTION_SHIFT;
#ifdef SUPLA_DISPLAY
  if (flags & 0x80) function |= 8;
#endif
  return function;
}

uint8_t encodeButtonFunction(uint8_t flags, uint8_t function) {
#ifdef SUPLA_DISPLAY
  flags = (flags & ~0x80) | ((function & 8) ? 0x80 : 0);
#endif
  return (flags & ~BUTTON_FUNCTION_MASK) | ((function & 7) << BUTTON_FUNCTION_SHIFT);
}

static_assert((CHANNEL_STARTUP_MASK &
               (FLAG_INVERTED | BUTTON_TYPE_MASK | BUTTON_FUNCTION_MASK)) == 0,
              "Startup bits overlap expander flags");

DeviceConfig devices[MAX_DEVICES] = {};
PinConfig *pins = nullptr;
uint8_t deviceCount = 0;
int8_t importDeviceCount = -1;
uint8_t pinCount = 0;
uint8_t pinCapacity = 0;
uint8_t nextOutputChannel = 0;
uint8_t nextInputChannel = EXPANDER_OUTPUT_END;
Supla::Io::Base *ioDevices[MAX_DEVICES] = {};
struct ExpanderRelay {
  uint8_t group;
  Supla::Control::Relay *relay;
};
ExpanderRelay expanderRelays[MAX_PINS] = {};
uint8_t expanderRelayCount = 0;
#ifdef SUPLA_ROLLERSHUTTER
Supla::Control::RollerShutter *rollerByGroup[MAX_CONTROL_GROUPS + 1] = {};
#endif
struct ExpanderButton {
  uint8_t group;
  uint8_t function;
  Supla::Control::Button *button;
  Supla::Control::ActionTrigger *actionTrigger;
};
ExpanderButton expanderButtons[MAX_PINS] = {};
#ifdef SUPLA_BUTTON_LOCKS
Supla::Html::ButtonLockForm buttonLocks;
#endif
uint8_t expanderButtonCount = 0;
bool jsonRestartPending = false;
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
Supla::Control::LightingPwmBase *lightingByGroup[MAX_CONTROL_GROUPS + 1][1] = {};
uint8_t lightingCountByGroup[MAX_CONTROL_GROUPS + 1] = {};
Supla::Control::LightingPwmBase::ButtonControlType lightingControlByGroup[MAX_CONTROL_GROUPS + 1] = {};
#endif

bool reservePins(uint8_t count) {
  if (count > MAX_PINS) return false;
  if (count <= pinCapacity) return true;
  auto *allocated = static_cast<PinConfig *>(realloc(pins, count * sizeof(PinConfig)));
  if (!allocated) return false;
  pins = allocated;
  pinCapacity = count;
  return true;
}

std::unique_ptr<uint8_t[]> readConfiguration(int &size) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return nullptr;
  size = cfg->getBlobSize(kConfigKey);
  if (size < 3 || size > static_cast<int>(CONFIG_BUFFER_SIZE)) return nullptr;
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[size]());
  if (!data || !cfg->getBlob(kConfigKey, reinterpret_cast<char *>(data.get()), size)) return nullptr;
  return data;
}

DeviceConfig *findDevice(uint8_t slot) {
  for (uint8_t i = 0; i < deviceCount; ++i)
    if (devices[i].slot == slot) return &devices[i];
  return nullptr;
}

PinConfig *findPin(uint8_t slot, uint8_t pin) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].deviceSlot == slot && pins[i].pin == pin) return &pins[i];
  return nullptr;
}

#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
const PinConfig *findGroupedPin(uint8_t group, PinFunction function) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].group == group && pins[i].function == function) return &pins[i];
  return nullptr;
}
#endif

#ifdef SUPLA_PCA9685
Supla::Io::IoPin makeIoPin(const PinConfig *config) {
  if (!config || config->deviceSlot >= MAX_DEVICES) return {};
  Supla::Io::IoPin pin(config->pin, ioDevices[config->deviceSlot]);
  pin.setActiveHigh(!(config->flags & FLAG_INVERTED));
  return pin;
}
#endif

void removeDevice(uint8_t slot) {
  for (uint8_t i = 0; i < deviceCount; ++i) {
    if (devices[i].slot != slot) continue;
    memmove(&devices[i], &devices[i + 1], (deviceCount - i - 1) * sizeof(devices[0]));
    --deviceCount;
    break;
  }
  for (uint8_t i = 0; i < pinCount;) {
    if (pins[i].deviceSlot != slot) { ++i; continue; }
    memmove(&pins[i], &pins[i + 1], (pinCount - i - 1) * sizeof(pins[0]));
    --pinCount;
  }
}

void rememberChannel(uint8_t channel, uint8_t &nextOutput, uint8_t &nextInput) {
  if (channel >= SUPLA_CHANNELMAXCOUNT) return;
  auto &next = channel < EXPANDER_OUTPUT_END ? nextOutput : nextInput;
  if (channel >= next) next = channel + 1;
}

bool save() {
  const size_t size = 3 + deviceCount * sizeof(DeviceConfig) + pinCount * sizeof(PinConfig) +
      (nextOutputChannel ? 1 : 0) + (nextInputChannel > EXPANDER_OUTPUT_END ? 1 : 0);
  if (deviceCount > MAX_DEVICES || pinCount > MAX_PINS || size > CONFIG_BUFFER_SIZE)
    return false;
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[size]);
  if (!data) return false;
  data[0] = kConfigVersion;
  data[1] = deviceCount;
  data[2] = pinCount;
  size_t offset = 3;
  memcpy(data.get() + offset, devices, deviceCount * sizeof(DeviceConfig));
  offset += deviceCount * sizeof(DeviceConfig);
  if (pinCount)
    memcpy(data.get() + offset, pins, pinCount * sizeof(PinConfig));
  offset += pinCount * sizeof(PinConfig);
  if (nextOutputChannel) data[offset++] = nextOutputChannel;
  if (nextInputChannel > EXPANDER_OUTPUT_END) data[offset++] = nextInputChannel;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !cfg->setBlob(kConfigKey, reinterpret_cast<const char *>(data.get()), offset))
    return false;
  cfg->saveWithDelay(1000);
  return true;
}

const char *deviceName(DeviceType type) {
  if (type == DEVICE_PCA9535) return "PCA9535";
  if (type == DEVICE_PCF8575) return "PCF8575";
  if (type == DEVICE_PCF8574) return "PCF8574";
  if (type == DEVICE_MCP23017) return "MCP23017";
  if (type == DEVICE_PCA9685) return "PCA9685";
  return S_FN_NONE;
}

const char *functionName(PinFunction function) {
#ifdef SUPLA_HVAC
  if (function == PIN_HVAC) return S_FN_HVAC_OUTPUT;
#endif
  if (function == PIN_RELAY) return S_FN_RELAY;
  if (function == PIN_BUTTON) return S_FN_BUTTON;
  if (function == PIN_BINARY_SENSOR) return S_FN_BINARY_SENSOR;
#ifdef SUPLA_ROLLERSHUTTER
  if (function == PIN_ROLLER_SHUTTER_UP) return S_FN_SHUTTER_UP;
  if (function == PIN_ROLLER_SHUTTER_DOWN) return S_FN_SHUTTER_DOWN;
#endif
#ifdef SUPLA_RGBW
  if (function == PIN_RGB_R) return S_FN_RED;
  if (function == PIN_RGB_G) return S_FN_GREEN;
  if (function == PIN_RGB_B) return S_FN_BLUE;
  if (function == PIN_CCT_WARM) return S_FN_WARM_WHITE;
  if (function == PIN_CCT_COLD) return S_FN_COLD_WHITE;
#endif
  return S_FN_NONE;
}

bool isRollerFunction(PinFunction function) {
  return function == PIN_ROLLER_SHUTTER_UP ||
         function == PIN_ROLLER_SHUTTER_DOWN;
}

void reservePinChannels(uint8_t *reserved, const PinConfig &pin) {
  const uint16_t end = static_cast<uint16_t>(pin.suplaChannel) +
                       (isRollerFunction(pin.function) ? 2 : 1);
  for (uint16_t number = pin.suplaChannel; number < end && number < SUPLA_CHANNELMAXCOUNT; ++number)
    reserved[number / 8] |= 1u << (number % 8);
}

bool isRgbFunction(PinFunction function) {
  return function >= PIN_RGB_R && function <= PIN_RGB_B;
}

bool isCctFunction(PinFunction function) {
  return function == PIN_CCT_WARM || function == PIN_CCT_COLD;
}

bool isPwmFunction(PinFunction function) {
  return isRgbFunction(function) || isCctFunction(function);
}

bool isOutputFunction(PinFunction function) {
  return function == PIN_RELAY || function == PIN_HVAC ||
      isRollerFunction(function) || isPwmFunction(function);
}

bool sameChannelCategory(PinFunction a, PinFunction b) {
  return (isOutputFunction(a) && isOutputFunction(b)) ||
      ((a == PIN_BUTTON || a == PIN_BINARY_SENSOR) &&
       (b == PIN_BUTTON || b == PIN_BINARY_SENSOR));
}

SuplaBase baseForFunction(PinFunction function) {
#ifdef SUPLA_HVAC
  if (function == PIN_HVAC) return BASE_THERMOSTAT;
#endif
  if (function == PIN_RELAY) return BASE_RELAY;
  if (function == PIN_BUTTON) return BASE_BUTTON;
  if (function == PIN_BINARY_SENSOR) return BASE_BINARY_SENSOR;
#ifdef SUPLA_ROLLERSHUTTER
  if (isRollerFunction(function)) return BASE_ROLLER_SHUTTER;
#endif
#ifdef SUPLA_RGBW
  if (isPwmFunction(function)) return BASE_RGBW;
#endif
  return BASE_NONE;
}

uint8_t channelForPinGroup(const PinConfig &pin) {
  return (pin.function == PIN_RELAY || pin.function == PIN_BINARY_SENSOR) && pin.group ?
      static_cast<uint8_t>(pin.group - 1) : 0xFF;
}

bool isFunctionEnabled(PinFunction function) {
#ifdef SUPLA_HVAC
  if (function == PIN_HVAC) return true;
#endif
  if (function >= PIN_RELAY && function <= PIN_BINARY_SENSOR) return true;
#ifdef SUPLA_ROLLERSHUTTER
  if (isRollerFunction(function)) return true;
#endif
#ifdef SUPLA_RGBW
  if (isPwmFunction(function)) return true;
#endif
  return false;
}

bool isFunctionAllowed(DeviceType device, PinFunction function) {
  if (!isFunctionEnabled(function)) return false;
  if (device == DEVICE_PCA9685)
    return function == PIN_RELAY || function == PIN_HVAC ||
           isRollerFunction(function) || isPwmFunction(function);
  return !isPwmFunction(function);
}

bool isDeviceTypeEnabled(DeviceType type) {
#ifdef SUPLA_PCA9535
  if (type == DEVICE_PCA9535) return true;
#endif
#ifdef SUPLA_PCF8575
  if (type == DEVICE_PCF8575) return true;
#endif
#ifdef SUPLA_PCF8574
  if (type == DEVICE_PCF8574) return true;
#endif
#ifdef SUPLA_MCP23017
  if (type == DEVICE_MCP23017) return true;
#endif
#ifdef SUPLA_PCA9685
  if (type == DEVICE_PCA9685) return true;
#endif
  return false;
}

bool isAddressAllowed(DeviceType type, uint8_t address) {
  if (type == DEVICE_PCA9535) return address >= 0x20 && address <= 0x27;
  if (type == DEVICE_PCF8575) return address >= 0x20 && address <= 0x27;
  if (type == DEVICE_MCP23017) return address >= 0x20 && address <= 0x27;
  if (type == DEVICE_PCF8574)
    return (address >= 0x20 && address <= 0x27) ||
           (address >= 0x38 && address <= 0x3F);
  if (type == DEVICE_PCA9685)
    return address >= 0x40 && address <= 0x7F && address != 0x70;
  return false;
}

bool validate() {
#ifdef SUPLA_HVAC
  uint8_t totalHvacs = hvacCount();
  for (uint8_t i = 0; i < config.channelCount; ++i)
    if (config.channels[i].type == CHANNEL_HVAC) ++totalHvacs;
  if (totalHvacs > MAX_HVAC_CHANNELS) return false;
#endif
  for (uint8_t i = 0; i < deviceCount; ++i) {
    if (!isDeviceTypeEnabled(devices[i].type) || devices[i].slot >= MAX_DEVICES ||
        !isAddressAllowed(devices[i].type, devices[i].address)) return false;
    if (devices[i].bus > 1) return false;
#ifndef SUPLA_SECOND_I2C
    if (devices[i].bus) return false;
#endif
    const uint8_t sda = getChannelGpio(CHANNEL_I2C_SDA, devices[i].bus + 1);
    const uint8_t scl = getChannelGpio(CHANNEL_I2C_SCL, devices[i].bus + 1);
    if (sda == 255 || scl == 255 || sda == scl) return false;
    if (devices[i].bus && (sda == getChannelGpio(CHANNEL_I2C_SDA, 1) ||
        sda == getChannelGpio(CHANNEL_I2C_SCL, 1) || scl == getChannelGpio(CHANNEL_I2C_SDA, 1) ||
        scl == getChannelGpio(CHANNEL_I2C_SCL, 1))) return false;
    for (uint8_t j = i + 1; j < deviceCount; ++j)
      if (devices[i].slot == devices[j].slot ||
          (devices[i].bus == devices[j].bus && devices[i].address == devices[j].address)) return false;
  }
  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto *device = findDevice(pins[i].deviceSlot);
    if (!device || pins[i].group > MAX_CONTROL_GROUPS ||
        !isFunctionAllowed(device->type, pins[i].function) ||
        pins[i].pin >= (device->type == DEVICE_PCF8574 ? 8 : 16)) return false;
    const uint16_t pinEnd = static_cast<uint16_t>(pins[i].suplaChannel) + 1;
    for (uint8_t j = i + 1; j < pinCount; ++j) {
      if (pins[i].deviceSlot == pins[j].deviceSlot &&
          pins[i].pin == pins[j].pin) return false;
      if (pinEnd <= pins[j].suplaChannel ||
          static_cast<uint16_t>(pins[j].suplaChannel) + 1 <= pins[i].suplaChannel) continue;
      const bool rollerPair = pins[i].group &&
          pins[i].group == pins[j].group &&
          pins[i].suplaChannel == pins[j].suplaChannel &&
          isRollerFunction(pins[i].function) &&
          isRollerFunction(pins[j].function) &&
          pins[i].function != pins[j].function;
      const bool pwmGroup = pins[i].group &&
          pins[i].group == pins[j].group &&
          isPwmFunction(pins[i].function) &&
          isPwmFunction(pins[j].function);
      if (!rollerPair && !pwmGroup) return false;
    }
    if (pinEnd > SUPLA_CHANNELMAXCOUNT) return false;
    for (uint8_t j = 0; j < config.channelCount; ++j) {
      if (config.channels[j].type == CHANNEL_NONE) continue;
      const auto &channel = config.channels[j];
      const uint16_t end = static_cast<uint16_t>(channel.suplaChannelNumber) +
                           getReservedChannelSpan(channel.type);
      if (pins[i].suplaChannel < end && channel.suplaChannelNumber < pinEnd)
        return false;
    }
  }
#ifdef SUPLA_DISPLAY
  uint8_t panelRoles = 0;
  for (uint16_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    const uint8_t function = getButtonFunctionByChannel(channel);
    if (function < BUTTON_FUNCTION_PANEL_MINUS || function > BUTTON_FUNCTION_PANEL_OK) continue;
    const uint8_t role = 1u << (function - BUTTON_FUNCTION_PANEL_MINUS);
    if (panelRoles & role) return false;
    panelRoles |= role;
  }
#endif
  return true;
}

bool rollerSecondaryAvailable(const PinConfig &pin, const uint8_t *replaceable) {
  const uint16_t secondary = static_cast<uint16_t>(pin.suplaChannel) + 1;
  if (secondary >= SUPLA_CHANNELMAXCOUNT ||
      secondary == EXPANDER_OUTPUT_END || secondary == EXPANDER_INPUT_END ||
      (secondary >= EXPANDER_INPUT_END && secondary < EXPANDER_SENSOR_FIRST))
    return false;
  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto &other = pins[i];
    if (other.function == PIN_NONE) continue;
    if (isRollerFunction(other.function) && other.group == pin.group &&
        other.suplaChannel == pin.suplaChannel) continue;
    const uint16_t end = static_cast<uint16_t>(other.suplaChannel) +
                         (isRollerFunction(other.function) ? 2 : 1);
    if (secondary >= other.suplaChannel && secondary < end) return false;
  }
  if (isSuplaChannelConfiguredOutsideExpanders(secondary)) return false;
  if (Supla::Channel::GetByChannelNumber(secondary) &&
      !(replaceable && (replaceable[secondary / 8] & (1u << (secondary % 8)))))
    return false;
  return true;
}

bool validateRollerChannels(const uint8_t *replaceable) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function == PIN_ROLLER_SHUTTER_UP &&
        !rollerSecondaryAvailable(pins[i], replaceable)) return false;
  return true;
}

bool prepareRollerShutters() {
#ifdef SUPLA_ROLLERSHUTTER
  for (uint8_t group = 1; group <= MAX_CONTROL_GROUPS; ++group) {
    PinConfig *up = nullptr;
    PinConfig *down = nullptr;
    for (uint8_t i = 0; i < pinCount; ++i) {
      if (pins[i].group != group || !isRollerFunction(pins[i].function))
        continue;
      PinConfig **target = pins[i].function == PIN_ROLLER_SHUTTER_UP ? &up : &down;
      if (*target) return false;
      *target = &pins[i];
    }
    if (!up && !down) continue;
    if (!up || !down) return false;
    down->suplaChannel = up->suplaChannel;
  }
  for (uint8_t i = 0; i < pinCount; ++i)
    if (isRollerFunction(pins[i].function) && !pins[i].group) return false;
#endif
  return true;
}

bool preparePwmGroups() {
#ifdef SUPLA_PCA9685
  for (uint8_t i = 0; i < pinCount; ++i)
    if (isPwmFunction(pins[i].function) && !pins[i].group) return false;
  for (uint8_t group = 1; group <= MAX_CONTROL_GROUPS; ++group) {
    uint8_t counts[5] = {};
    PinConfig *first = nullptr;
    for (uint8_t i = 0; i < pinCount; ++i) {
      if (pins[i].group != group || !isPwmFunction(pins[i].function)) continue;
      const uint8_t index = isRgbFunction(pins[i].function) ?
          pins[i].function - PIN_RGB_R :
          pins[i].function - PIN_CCT_WARM + 3;
      if (++counts[index] != 1) return false;
      if (!first) first = &pins[i];
    }
    if (!first) continue;
    const uint8_t rgbCount = counts[0] + counts[1] + counts[2];
    const uint8_t whiteCount = counts[3] + counts[4];
    if (rgbCount && rgbCount != 3 && rgbCount + whiteCount != 1) return false;
    for (uint8_t i = 0; i < pinCount; ++i)
      if (pins[i].group == group && isPwmFunction(pins[i].function))
        pins[i].suplaChannel = first->suplaChannel;
  }
#endif
  return true;
}

bool prepareChannels(const uint8_t *replaceable) {
  uint8_t reserved[(SUPLA_CHANNELMAXCOUNT + 7) / 8] = {};
  nextOutputChannel = 0;
  nextInputChannel = EXPANDER_OUTPUT_END;
  for (uint8_t i = 0; i < pinCount; ++i) {
    auto &pin = pins[i];
    if (pin.function == PIN_NONE) continue;
    if (pin.suplaChannel == 0xFF) pin.suplaChannel = channelForPinGroup(pin);
    if (pin.suplaChannel != 0xFF) reservePinChannels(reserved, pin);
  }
  for (uint8_t index = 0; index < pinCount; ++index) {
    auto &pin = pins[index];
    if (pin.function == PIN_NONE) continue;
    if (pin.suplaChannel != 0xFF) continue;
    const auto base = baseForFunction(pin.function);
    const bool grouped = isRollerFunction(pin.function) || isPwmFunction(pin.function);
    uint8_t channel = 0xFF;
    if (grouped && pin.group) {
      for (uint8_t i = 0; i < pinCount; ++i)
        if (pins[i].group == pin.group && baseForFunction(pins[i].function) == base &&
            pins[i].suplaChannel != 0xFF) {
          channel = pins[i].suplaChannel;
          break;
        }
    }
    if (channel == 0xFF)
      channel = findFreeExpanderTemplateChannel(base, reserved, replaceable);
    if (channel == 0xFF) return false;
    pin.suplaChannel = channel;
    reservePinChannels(reserved, pin);
    if (grouped && pin.group)
      for (uint8_t i = 0; i < pinCount; ++i)
        if (pins[i].group == pin.group && baseForFunction(pins[i].function) == base)
          pins[i].suplaChannel = channel;
  }
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function != PIN_NONE)
      rememberChannel(pins[i].suplaChannel, nextOutputChannel, nextInputChannel);
  return true;
}

}  // namespace

const char *configuredDeviceName(uint8_t address, uint8_t bus) {
  for (uint8_t i = 0; i < deviceCount; ++i)
    if (devices[i].bus == bus && devices[i].address == address && isDeviceTypeEnabled(devices[i].type))
      return deviceName(devices[i].type);
  return nullptr;
}

#ifdef SUPLA_HVAC
uint8_t hvacCount() {
  uint8_t count = 0;
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function == PIN_HVAC) ++count;
  return count;
}

#endif

void load() {
  nextOutputChannel = 0;
  nextInputChannel = EXPANDER_OUTPUT_END;
  deviceCount = 0;
  pinCount = 0;
  free(pins);
  pins = nullptr;
  pinCapacity = 0;
  int size = 0;
  auto data = readConfiguration(size);
  if (size > 0) {
    nextOutputChannel = EXPANDER_OUTPUT_END;
    nextInputChannel = SUPLA_CHANNELMAXCOUNT;
  }
  if (!data || (data[0] != 1 && data[0] != 2 && data[0] != 3 && data[0] != kConfigVersion)) return;
  const uint8_t loadedDevices = data[1];
  const uint8_t loadedPins = data[2];
  const size_t deviceSize = data[0] == 1 ? 3 : sizeof(DeviceConfig);
  const size_t expected = 3 + loadedDevices * deviceSize + loadedPins * sizeof(PinConfig);
  if (loadedDevices > MAX_DEVICES || loadedPins > MAX_PINS ||
      expected > static_cast<size_t>(size)) return;
  const size_t historySize = size - expected;
  if ((data[0] < 3 && historySize) || (data[0] == 3 && historySize > 1) || historySize > 2)
    return;
  uint8_t output = 0, input = EXPANDER_OUTPUT_END;
  if (historySize) {
    if (data[0] == 3 || data[expected] <= EXPANDER_OUTPUT_END) output = data[expected];
    else input = data[expected];
  }
  if (historySize == 2) {
    if (data[expected] > EXPANDER_OUTPUT_END || data[expected + 1] <= EXPANDER_OUTPUT_END)
      return;
    input = data[expected + 1];
  }
  if (output > EXPANDER_OUTPUT_END || input > SUPLA_CHANNELMAXCOUNT) return;
  nextOutputChannel = output;
  nextInputChannel = input;
  for (uint8_t i = 0; i < loadedPins; ++i) {
    PinConfig pin;
    memcpy(&pin, data.get() + 3 + loadedDevices * deviceSize + i * sizeof(PinConfig), sizeof(pin));
    rememberChannel(pin.suplaChannel, nextOutputChannel, nextInputChannel);
  }
  if (!reservePins(loadedPins)) {
    SUPLA_LOG_ERROR("Could not allocate expander configuration");
    return;
  }
  deviceCount = loadedDevices;
  pinCount = loadedPins;
  size_t offset = 3;
  for (uint8_t i = 0; i < deviceCount; ++i) {
    devices[i] = {};
    memcpy(&devices[i], data.get() + offset, deviceSize);
    offset += deviceSize;
  }
  if (pinCount)
    memcpy(pins, data.get() + offset, pinCount * sizeof(PinConfig));
  if (!prepareRollerShutters() || !preparePwmGroups() || !validate()) {
    SUPLA_LOG_ERROR("Invalid I/O expander configuration");
    deviceCount = 0;
    pinCount = 0;
    free(pins);
    pins = nullptr;
    pinCapacity = 0;
  }
}

bool isChannelUsed(uint8_t channel) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function != PIN_NONE && channel >= pins[i].suplaChannel &&
        channel < static_cast<uint16_t>(pins[i].suplaChannel) +
                      (isRollerFunction(pins[i].function) ? 2 : 1))
      return true;
  return false;
}

const PinConfig *getPinConfig(uint8_t index) {
  return index < pinCount ? &pins[index] : nullptr;
}

#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
bool isPca9685(uint8_t slot) {
  const auto *device = findDevice(slot);
  return device && device->type == DEVICE_PCA9685;
}
#ifdef SUPLA_LUA
Supla::Control::LightingPwmBase *getDimmer(const PinConfig &pin) {
  if (!isPwmFunction(pin.function) || !pin.group || pin.group > MAX_CONTROL_GROUPS) return nullptr;
  auto *light = lightingByGroup[pin.group][0];
  return light && light->getChannelNumber() == pin.suplaChannel ? light : nullptr;
}
#endif
#endif

unsigned outputNumber(const PinConfig &pin) {
  unsigned number = 1;
  for (uint8_t i = 0; i < pinCount; ++i)
    if (isOutputFunction(pins[i].function) &&
        (pins[i].suplaChannel < pin.suplaChannel ||
         (pins[i].suplaChannel == pin.suplaChannel &&
          (pins[i].function < pin.function ||
           (pins[i].function == pin.function &&
            (pins[i].deviceSlot < pin.deviceSlot ||
             (pins[i].deviceSlot == pin.deviceSlot && pins[i].pin < pin.pin)))))))
      ++number;
  return number;
}

bool hasDevices() {
  return (importDeviceCount >= 0 ? importDeviceCount : deviceCount) != 0;
}

uint8_t firstUnusedChannel(SuplaBase base) {
  return base == BASE_BUTTON || base == BASE_BINARY_SENSOR ? nextInputChannel : nextOutputChannel;
}

uint8_t *getOutputFlags(uint8_t channel) {
  for (uint8_t i = 0; i < pinCount; ++i) {
    auto &pin = pins[i];
    if (pin.suplaChannel == channel &&
        (pin.function == PIN_RELAY || pin.function == PIN_RGB_R ||
         pin.function == PIN_RGB_G || pin.function == PIN_RGB_B ||
         pin.function == PIN_CCT_WARM || pin.function == PIN_CCT_COLD))
      return &pin.flags;
  }
  return nullptr;
}

bool saveOutputParameters() {
  return save();
}

void setup() {
  expanderRelayCount = 0;
  expanderButtonCount = 0;
#ifdef SUPLA_SECOND_I2C
  bool needsSecondBus = false;
  for (uint8_t i = 0; i < deviceCount; ++i) needsSecondBus |= devices[i].bus == 1;
  if (needsSecondBus) {
    const uint8_t sda = getChannelGpio(CHANNEL_I2C_SDA, 2);
    const uint8_t scl = getChannelGpio(CHANNEL_I2C_SCL, 2);
    if (sda == 255 || scl == 255 || !Wire1.begin(sda, scl)) {
      SUPLA_LOG_ERROR("Second I2C bus unavailable");
      return;
    }
    Wire1.setClock(100000);
  }
#endif
  for (uint8_t i = 0; i < deviceCount; ++i) {
    const auto &device = devices[i];
    if (device.slot >= MAX_DEVICES) continue;
    TwoWire *wire = &Wire;
#ifdef SUPLA_SECOND_I2C
    if (device.bus == 1) wire = &Wire1;
#else
    if (device.bus) continue;
#endif
#ifdef SUPLA_PCF8575
    if (device.type == DEVICE_PCF8575) {
      uint16_t initial = 0xFFFF;
      for (uint8_t p = 0; p < pinCount; ++p) {
        const auto &pin = pins[p];
        if (pin.deviceSlot == device.slot &&
            (pin.function == PIN_RELAY || pin.function == PIN_HVAC || isRollerFunction(pin.function)) &&
            !(pin.flags & FLAG_INVERTED)) initial &= ~(uint16_t(1) << pin.pin);
      }
      ioDevices[device.slot] = new Supla::Io::PCF8575(device.address, wire, initial);
    }
#endif
#ifdef SUPLA_PCF8574
    if (device.type == DEVICE_PCF8574) {
      uint8_t initial = 0xFF;
      for (uint8_t p = 0; p < pinCount; ++p) {
        const auto &pin = pins[p];
        if (pin.deviceSlot == device.slot && pin.function == PIN_RELAY &&
            !(pin.flags & FLAG_INVERTED)) initial &= ~(1u << pin.pin);
      }
      ioDevices[device.slot] = new Supla::Io::PCF8574(device.address, nullptr, initial, wire);
    }
#endif
#ifdef SUPLA_MCP23017
    if (device.type == DEVICE_MCP23017)
      ioDevices[device.slot] = new MCP23017OutputInit(device.address, nullptr, wire, true);
#endif
#ifdef SUPLA_PCA9535
    if (device.type == DEVICE_PCA9535) {
      uint16_t initial = 0xFFFF;
      for (uint8_t p = 0; p < pinCount; ++p) {
        const auto &pin = pins[p];
        if (pin.deviceSlot == device.slot &&
            (pin.function == PIN_RELAY || pin.function == PIN_HVAC || isRollerFunction(pin.function)) &&
            !(pin.flags & FLAG_INVERTED)) initial &= ~(uint16_t(1) << pin.pin);
      }
      ioDevices[device.slot] = new Supla::Io::PCA9535(device.address, wire, initial);
    }
#endif
#ifdef SUPLA_PCA9685
    if (device.type == DEVICE_PCA9685) {
      auto *pca = new Supla::Io::PCA9685(device.address, nullptr, wire);
#ifdef SUPLA_RGBW
      pca->setPWMFrequency(LightingSettings::frequency(device.slot));
#else
      pca->setPWMFrequency(1000);
#endif
      ioDevices[device.slot] = pca;
    }
#endif
  }

#ifdef SUPLA_ROLLERSHUTTER
  for (uint16_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    const PinConfig *up = nullptr;
    const PinConfig *down = nullptr;
    uint8_t group = 0;
    for (uint8_t i = 0; i < pinCount; ++i) {
      if (pins[i].suplaChannel != channel) continue;
      if (pins[i].function == PIN_ROLLER_SHUTTER_UP) {
        up = &pins[i];
        group = pins[i].group;
      }
      else if (pins[i].function == PIN_ROLLER_SHUTTER_DOWN) {
        down = &pins[i];
        group = pins[i].group;
      }
    }
    if (!up || !down) continue;
    const auto upPin = DeviceIo::resolveIoPin(up->pin, !(up->flags & FLAG_INVERTED), up->deviceSlot);
    const auto downPin = DeviceIo::resolveIoPin(down->pin, !(down->flags & FLAG_INVERTED), down->deviceSlot);
    if (!upPin.isSet() || !downPin.isSet()) {
      SUPLA_LOG_ERROR("Roller shutter channel %u: output unavailable; disabled", up->suplaChannel);
      continue;
    }
    if (Supla::Channel::GetByChannelNumber(channel)) {
      SUPLA_LOG_ERROR("Roller shutter channel %u: channel unavailable; disabled", up->suplaChannel);
      continue;
    }
    auto *roller = new Supla::Control::RollerShutter(upPin, downPin);
    roller->addTiltFunctions();
    roller->getChannel()->setChannelNumber(up->suplaChannel);
    char caption[64];
    snprintf(caption, sizeof(caption), "OUT_%02u ↑ (EX%u.P%u) / OUT_%02u ↓ (EX%u.P%u)",
             outputNumber(*up),
             static_cast<unsigned>(up->deviceSlot) + 1u, up->pin,
             outputNumber(*down),
             static_cast<unsigned>(down->deviceSlot) + 1u, down->pin);
    roller->setInitialCaption(caption);
    rollerByGroup[group] = roller;
  }
#endif

#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
  for (uint16_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    const PinConfig *channelConfig = nullptr;
    for (uint8_t i = 0; i < pinCount; ++i)
      if (pins[i].suplaChannel == channel && isPwmFunction(pins[i].function)) {
        channelConfig = &pins[i];
        break;
      }
    if (!channelConfig) continue;
    const uint8_t group = channelConfig->group;
    Supla::Io::IoPin outputs[5] = {};
    uint8_t outputCount = 0;
    const PinFunction functions[] = {
        PIN_RGB_R, PIN_RGB_G, PIN_RGB_B, PIN_CCT_WARM, PIN_CCT_COLD};
    for (const auto function : functions) {
      const auto *pin = findGroupedPin(group, function);
      if (pin) {
        outputs[outputCount++] = makeIoPin(pin);
      }
    }
    if (outputCount) {
      auto *lighting = new Supla::Control::LightingPwmLeds(
          nullptr, outputs[0], outputs[1], outputs[2], outputs[3], outputs[4]);
      lighting->getChannel()->setChannelNumber(channelConfig->suplaChannel);
      LightingSettings::configure(channelConfig->suplaChannel, lighting, outputCount, false);
      OutputStartup::configure(channelConfig->suplaChannel, lighting);
#ifdef SUPLA_OUTPUT_PROTECTION
      OutputProtection::registerOutput(channelConfig->suplaChannel, lighting);
#endif
      lightingByGroup[group][0] = lighting;
      lightingCountByGroup[group] = 1;
    }
    lightingControlByGroup[group] = outputCount < 3 ?
        Supla::Control::LightingPwmBase::BUTTON_FOR_W :
        Supla::Control::LightingPwmBase::BUTTON_FOR_RGBW;
  }
#endif

  for (uint16_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    for (uint8_t i = 0; i < pinCount; ++i) {
      const auto &pin = pins[i];
      if (pin.function != PIN_RELAY || pin.suplaChannel != channel) continue;
      const auto output = DeviceIo::resolveIoPin(pin.pin, !(pin.flags & FLAG_INVERTED), pin.deviceSlot);
      if (!output.isSet()) {
        SUPLA_LOG_ERROR("Relay channel %u: output unavailable; disabled", pin.suplaChannel);
        continue;
      }
      auto *relay = new Supla::Control::Relay(output);
      relay->keepTurnOnDuration();
      relay->setDefaultStateRestore();
      relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
      relay->getChannel()->setChannelNumber(pin.suplaChannel);
      char caption[24];
      snprintf(caption, sizeof(caption), "OUT_%02u (EX%u.P%u)",
               outputNumber(pin),
               static_cast<unsigned>(pin.deviceSlot) + 1u, pin.pin);
      relay->setInitialCaption(caption);
      OutputStartup::configure(pin.suplaChannel, relay);
      relay->setPreloadStateOnSoftReset(true);
#ifdef SUPLA_OUTPUT_PROTECTION
      OutputProtection::registerOutput(pin.suplaChannel, relay);
#endif
      if (expanderRelayCount < MAX_PINS)
        expanderRelays[expanderRelayCount++] = {pin.group, relay};
    }
  }
  for (uint16_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    for (uint8_t i = 0; i < pinCount; ++i) {
      const auto &pin = pins[i];
      if (pin.suplaChannel != channel) continue;
      auto *io = pin.deviceSlot < MAX_DEVICES ? ioDevices[pin.deviceSlot] : nullptr;
      if (!io) continue;
      unsigned inputNumber = 0;
      for (uint8_t j = 0; j <= i; ++j)
        if (pins[j].function == PIN_BUTTON || pins[j].function == PIN_BINARY_SENSOR) ++inputNumber;
      if (pin.function == PIN_BUTTON) {
        auto *button = new Supla::Control::Button(io, pin.pin, true, pin.flags & FLAG_INVERTED);
        button->setButtonType(static_cast<Supla::Control::Button::ButtonType>(
            (pin.flags & BUTTON_TYPE_MASK) >> BUTTON_TYPE_SHIFT));
        button->setHoldTime(400);
        button->setMulticlickTime(350);
        button->dontUseOnLoadConfig();
        auto cfg = Supla::Storage::ConfigInstance();
        bool configHold = false;
        if (pin.flags & BUTTON_CONFIG_FLAG) {
          uint8_t hold = 0;
          if (!button->isCentral()) {
            if (cfg && cfg->getUInt8("cfg_hold", &hold) && hold == 1) {
              configHold = true;
              button->setHoldTime(5000);
              button->addAction(Supla::ENTER_CONFIG_MODE,
                                &SuplaDevice, Supla::ON_HOLD, true);
              button->repeatOnHoldEvery(0);
            } else {
              button->addAction(Supla::ENTER_CONFIG_MODE,
                                &SuplaDevice, Supla::ON_CLICK_10, true);
            }
            button->addAction(Supla::LEAVE_CONFIG_MODE_AND_RESET,
                              &SuplaDevice, Supla::ON_CLICK_1, true);
            button->addAction(Supla::LEAVE_CONFIG_MODE_AND_RESET,
                              &SuplaDevice, Supla::ON_LONG_CLICK_1, true);
          }
        }
        if (cfg) {
          uint32_t timing = 0;
          if (cfg->getUInt32(Supla::ConfigTag::BtnMulticlickTag, &timing))
            button->setMulticlickTime(constrain(timing, 200u, 10000u), button->isBistable());
          if (!configHold && cfg->getUInt32(Supla::ConfigTag::BtnHoldTag, &timing))
            button->setHoldTime(constrain(timing, 200u, 10000u));
        }
        auto *trigger = new Supla::Control::ActionTrigger;
        trigger->getChannel()->setChannelNumber(pin.suplaChannel);
        trigger->attach(button);
        const uint8_t buttonFunction =
            decodeButtonFunction(pin.flags);
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
        if (buttonFunction != BUTTON_FUNCTION_LEGACY && !configHold &&
            button->isMonostable() && pin.group <= MAX_CONTROL_GROUPS &&
            lightingCountByGroup[pin.group])
          button->repeatOnHoldEvery(35);
#endif
        const char *direction = "";
#ifdef SUPLA_ROLLERSHUTTER
        if (buttonFunction == BUTTON_FUNCTION_ROLLER_UP) direction = " ↑";
        else if (buttonFunction == BUTTON_FUNCTION_ROLLER_DOWN) direction = " ↓";
#endif
        char caption[24];
        snprintf(caption, sizeof(caption), "IN_%02u%s (EX%u.P%u)",
                 inputNumber,
                 direction, static_cast<unsigned>(pin.deviceSlot) + 1u, pin.pin);
        trigger->setInitialCaption(caption);
        attachButtonToTargets(pin.group, buttonFunction,
                              button, trigger);
        if (expanderButtonCount < MAX_PINS)
          expanderButtons[expanderButtonCount++] = {
              pin.group, buttonFunction, button, trigger};
      } else if (pin.function == PIN_BINARY_SENSOR) {
        auto *sensor = new Supla::Sensor::Binary(io, pin.pin, true, pin.flags & FLAG_INVERTED);
        sensor->getChannel()->setChannelNumber(pin.suplaChannel);
        char caption[24];
        snprintf(caption, sizeof(caption), "IN_%02u (EX%u.P%u)",
                 inputNumber,
                 static_cast<unsigned>(pin.deviceSlot) + 1u, pin.pin);
        sensor->setInitialCaption(caption);
      }
    }
  }
}

Supla::ActionHandler *getRelayByChannelNumber(uint8_t channel) {
  for (uint8_t i = 0; i < expanderRelayCount; ++i) {
    auto *relay = expanderRelays[i].relay;
    if (relay->getChannel()->getChannelNumber() == channel) return relay;
  }
  return nullptr;
}

bool attachButtonToTargets(uint8_t group,
                           uint8_t function,
                           Supla::Control::Button *button,
                           Supla::Control::ActionTrigger *actionTrigger) {
#ifndef SUPLA_ROLLERSHUTTER
  (void)function;
#endif
#ifdef SUPLA_DISPLAY
  if (function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK) return false;
#endif
  if (!group || group > MAX_CONTROL_GROUPS || !button || !actionTrigger) return false;
  bool attached = false;
  for (uint8_t i = 0; i < expanderRelayCount; ++i) {
    if (expanderRelays[i].group == group && expanderRelays[i].relay) {
      expanderRelays[i].relay->attach(button);
      actionTrigger->setRelatedChannel(expanderRelays[i].relay);
      attached = true;
    }
  }
#ifdef SUPLA_ROLLERSHUTTER
  if (rollerByGroup[group] &&
      (function == BUTTON_FUNCTION_ROLLER_UP || function == BUTTON_FUNCTION_ROLLER_DOWN)) {
    attachRollerButton(rollerByGroup[group], button, function == BUTTON_FUNCTION_ROLLER_UP);
    actionTrigger->setRelatedChannel(rollerByGroup[group]);
    attached = true;
  }
#endif
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
  if (lightingCountByGroup[group]) {
    if (function == BUTTON_FUNCTION_LEGACY) LightingSettings::configureButton(button);
    auto *control = new Supla::Control::GroupButtonControlRgbw;
    for (uint8_t i = 0; i < lightingCountByGroup[group]; ++i) {
      control->addToGroup(lightingByGroup[group][i]);
      control->setButtonControlType(i, lightingControlByGroup[group]);
    }
    control->attach(button);
    actionTrigger->setRelatedChannel(lightingByGroup[group][0]);
    attached = true;
  }
#endif
  return attached;
}

#ifdef SUPLA_BUTTON_LOCKS
Supla::Control::Button *nextGroupButton(uint8_t group, uint8_t &index, const ButtonLockSelection *selection) {
  for (; index < expanderButtonCount;) {
    const auto &entry = expanderButtons[index++];
    if (entry.group != group || entry.function != BUTTON_FUNCTION_LEGACY) continue;
    if (selection && !selection->contains(entry.actionTrigger->getChannel()->getChannelNumber())) continue;
    return entry.button;
  }
  return nullptr;
}
#endif

void connectButtons(ChannelManager &manager) {
#ifdef SUPLA_BUTTON
  for (uint8_t i = 0; i < expanderButtonCount; ++i) {
#ifdef SUPLA_DISPLAY
    if (expanderButtons[i].function >= BUTTON_FUNCTION_PANEL_MINUS &&
        expanderButtons[i].function <= BUTTON_FUNCTION_PANEL_OK) continue;
#endif
    manager.attachButtonToTargets(
        expanderButtons[i].group, expanderButtons[i].function,
        expanderButtons[i].button, expanderButtons[i].actionTrigger);
  }
#else
  (void)manager;
#endif
}

#if (defined(SUPLA_OUTPUT_PROTECTION) && defined(SUPLA_OUTPUT_CONDITIONS)) || defined(SUPLA_DISPLAY)
Supla::Control::Button *getButtonByChannelNumber(uint8_t channel) {
  for (uint8_t i = 0; i < expanderButtonCount; ++i)
    if (expanderButtons[i].actionTrigger->getChannel()->getChannelNumber() == channel)
      return expanderButtons[i].button;
  return nullptr;
}

bool usesConfigHold(Supla::Control::Button *button) {
  if (!button || button->isCentral()) return false;
  auto cfg = Supla::Storage::ConfigInstance();
  uint8_t hold = 0;
  if (!cfg || !cfg->getUInt8("cfg_hold", &hold) || hold != 1) return false;
  for (uint8_t i = 0; i < pinCount; ++i) {
    if (pins[i].function == PIN_BUTTON && (pins[i].flags & BUTTON_CONFIG_FLAG) &&
        getButtonByChannelNumber(pins[i].suplaChannel) == button)
      return true;
  }
  return false;
}
#endif

uint8_t getButtonFunction(uint8_t channel) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function == PIN_BUTTON && pins[i].suplaChannel == channel)
      return decodeButtonFunction(pins[i].flags);
  return BUTTON_FUNCTION_LEGACY;
}

bool setButtonFunction(uint8_t channel, uint8_t function) {
  for (uint8_t i = 0; i < pinCount; ++i) {
    if (pins[i].function != PIN_BUTTON || pins[i].suplaChannel != channel) continue;
    pins[i].flags = encodeButtonFunction(pins[i].flags, function);
    return save();
  }
  return false;
}
bool hasButtons() {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function == PIN_BUTTON) return true;
  return false;
}

static void sendButtonPinParameters(Supla::WebSender *sender, const PinConfig &pin) {
  char key[20];
  snprintf(key, sizeof(key), "xb%u_%u_t", pin.deviceSlot, pin.pin);
  labeledFieldP(sender, key, PSTR(S_TYPE), [&]() {
    sender->selectInput(key, key, [&]() {
      const uint8_t selected =
          (pin.flags & BUTTON_TYPE_MASK) >> BUTTON_TYPE_SHIFT;
      selectOptionP(sender, 0, PSTR(S_MONOSTABLE), selected == 0);
      selectOptionP(sender, 1, PSTR(S_BISTABLE), selected == 1);
      selectOptionP(sender, 2, PSTR(S_MOTION_SENSOR), selected == 2);
    });
  }, "form-field button-settings-field");
#ifdef SUPLA_BUTTON_LOCKS
  if (pin.group && !(pin.flags & BUTTON_TYPE_MASK) && decodeButtonFunction(pin.flags) == BUTTON_FUNCTION_LEGACY) {
    snprintf(key, sizeof(key), "xb%u_%u_l", pin.deviceSlot, pin.pin);
    buttonLocks.sendChoice(sender, key, pin.suplaChannel);
  }
#endif
  snprintf(key, sizeof(key), "xb%u_%u_c", pin.deviceSlot, pin.pin);
  labeledFieldP(sender, key, PSTR(S_CONFIG_MODE), [&]() {
    sender->selectInput(key, key, [&]() {
      selectOptionP(sender, 1, PSTR(S_ENABLED), pin.flags & BUTTON_CONFIG_FLAG);
      selectOptionP(sender, 0, PSTR(S_DISABLED), !(pin.flags & BUTTON_CONFIG_FLAG));
    });
  }, "form-field button-settings-field");
  snprintf(key, sizeof(key), "xb%u_%u_f", pin.deviceSlot, pin.pin);
#if defined(SUPLA_ROLLERSHUTTER) || defined(SUPLA_DISPLAY)
  labeledFieldP(sender, key, PSTR(S_FUNCTION), [&]() {
    sender->selectInput(key, key, [&]() {
      const uint8_t selected =
          decodeButtonFunction(pin.flags);
      selectOptionP(sender, BUTTON_FUNCTION_LEGACY,
                           PSTR(S_LIGHTING_GROUP_ACTIONS),
                           selected == BUTTON_FUNCTION_LEGACY);
#ifdef SUPLA_ROLLERSHUTTER
      selectOptionP(sender, BUTTON_FUNCTION_ROLLER_UP,
                           PSTR(S_BUTTON_ROLLER_UP),
                           selected == BUTTON_FUNCTION_ROLLER_UP);
      selectOptionP(sender, BUTTON_FUNCTION_ROLLER_DOWN,
                           PSTR(S_BUTTON_ROLLER_DOWN),
                           selected == BUTTON_FUNCTION_ROLLER_DOWN);
#endif
#ifdef SUPLA_DISPLAY
      selectOptionP(sender, BUTTON_FUNCTION_PANEL_MINUS, PSTR(S_DISPLAY ": " S_PANEL_MINUS), selected == BUTTON_FUNCTION_PANEL_MINUS);
      selectOptionP(sender, BUTTON_FUNCTION_PANEL_PLUS, PSTR(S_DISPLAY ": " S_PANEL_PLUS), selected == BUTTON_FUNCTION_PANEL_PLUS);
      selectOptionP(sender, BUTTON_FUNCTION_PANEL_OK, PSTR(S_DISPLAY ": Menu / OK"), selected == BUTTON_FUNCTION_PANEL_OK);
#endif
    });
  }, "form-field button-settings-field");
#else
  sender->voidTag("input").attr("type", "hidden").attr("name", key)
      .attr("value", BUTTON_FUNCTION_LEGACY);
#endif
}

void sendButtonParameters(Supla::WebSender *sender) {
  if (!sender || !hasButtons()) return;
#ifdef SUPLA_BUTTON_LOCKS
  buttonLocks.begin();
#endif
  auto box = sender->tag("div");
  box.attr("class", "box").close();
  sender->tag("h3").body(flashText(sender, PSTR(S_EXP_BUTTON_PARAMS)));
  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto &pin = pins[i];
    if (pin.function != PIN_BUTTON) continue;
    const auto *device = findDevice(pin.deviceSlot);
    if (!device) continue;
    auto buttonSettings = sender->tag("div");
    buttonSettings.attr("class", "button-settings");
    buttonSettings.attr("style", "margin:0 -10px;padding:0 10px").close();
    char key[20], label[48];
    snprintf(label, sizeof(label), "%s 0x%02X P%u", deviceName(device->type),
             device->address, pin.pin);
    snprintf(key, sizeof(key), "expander-%u-%u", pin.deviceSlot, pin.pin);
    sender->tag("h4").attr("id", key).body(label);
    sendButtonPinParameters(sender, pin);
    buttonSettings.end();
  }
  box.end();
}

bool handleButtonParameter(const char *key, const char *value) {
  unsigned slot = 0, pin = 0;
  char field = 0;
  if (sscanf(key, "xb%u_%u_%c", &slot, &pin, &field) != 3 ||
      slot >= MAX_DEVICES || pin >= 16) return false;
  auto *config = findPin(slot, pin);
  if (!config || config->function != PIN_BUTTON) return true;
#ifdef SUPLA_BUTTON_LOCKS
  if (field == 'l') {
    buttonLocks.update(config->suplaChannel, value);
    return true;
  }
#endif
  const uint8_t input = atoi(value);
  if (field == 't' && input <= 2) {
    config->flags = (config->flags & ~BUTTON_TYPE_MASK) |
                    (input << BUTTON_TYPE_SHIFT);
  } else if (field == 'f' && input <= BUTTON_FUNCTION_PANEL_OK && isButtonFunctionValid(input)) {
    config->flags = encodeButtonFunction(config->flags, input);
  } else if (field == 'c' && input <= 1) {
    config->flags = (config->flags & ~BUTTON_CONFIG_FLAG) |
                    (input ? BUTTON_CONFIG_FLAG : 0);
  }
  return true;
}


Parameter::Parameter() : CustomHtmlElement("/expanders", HTML_SECTION_BUTTON_AFTER) {}

void Parameter::send(Supla::WebSender *sender) {
  sender->tag("button").attr("type", "button").attr("onclick", "location.href='/expanders'").body("I/O Expanders");
}

void Parameter::sendCustom(Supla::WebSender *sender) {
  Supla::sendPageTabs(sender, {
      {"devices", PSTR(S_TAB_DEVICES)},
      {"pins", deviceCount ? PSTR(S_TAB_PINS) : nullptr},
      {"buttons", hasButtons() ? PSTR(S_TAB_BUTTONS) : nullptr}});
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/expanders")
      .attr("id", "expander-config")
      .attrStatic("data-limit-error", PSTR(S_EXP_ERR_TOO_MANY_CHANGES)).close();
  auto devicesBox = sender->tag("div");
  devicesBox.attr("class", "box").attr("data-nx-page", "devices").close();
  sender->tag("h3").body(flashText(sender, PSTR(S_EXP_DEVICES)));
  sender->tag("p").body(flashText(sender, PSTR(S_EXP_CONFIGURE_I2C)));
  for (uint8_t slot = 0; slot < MAX_DEVICES; ++slot) {
    const auto *device = findDevice(slot);
    char key[16], label[32];
    SUPLA_WEB_SNPRINTF(label, sizeof(label), S_EXPANDER_FMT, slot + 1);
    sender->tag("h3").body(label);
    snprintf(key, sizeof(key), "ex%u_type", slot);
    labeledFieldP(sender, key, PSTR(S_TYPE), [&]() {
      sender->selectInput(key, key, [&]() {
        selectOptionP(sender, DEVICE_NONE, PSTR(S_FN_NONE), !device);
#ifdef SUPLA_PCF8574
        sender->selectOption(DEVICE_PCF8574, "PCF8574", device && device->type == DEVICE_PCF8574);
#endif
#ifdef SUPLA_PCF8575
        sender->selectOption(DEVICE_PCF8575, "PCF8575", device && device->type == DEVICE_PCF8575);
#endif
#ifdef SUPLA_MCP23017
        sender->selectOption(DEVICE_MCP23017, "MCP23017", device && device->type == DEVICE_MCP23017);
#endif
#ifdef SUPLA_PCA9535
        sender->selectOption(DEVICE_PCA9535, "XL9535 / PCA9535", device && device->type == DEVICE_PCA9535);
#endif
#ifdef SUPLA_PCA9685
        sender->selectOption(DEVICE_PCA9685, "PCA9685", device && device->type == DEVICE_PCA9685);
#endif
      });
    });
#ifdef SUPLA_SECOND_I2C
    snprintf(key, sizeof(key), "ex%u_bus", slot);
    labeledFieldP(sender, key, PSTR(S_I2C_BUS), [&]() {
      sender->selectInput(key, key, [&]() {
        sender->selectOption(0, "I2C 1", !device || device->bus == 0);
        sender->selectOption(1, "I2C 2", device && device->bus == 1);
      });
    });
#endif
    snprintf(key, sizeof(key), "ex%u_addr", slot);
    labeledFieldP(sender, key, PSTR(S_I2C_ADDRESS), [&]() {
      sender->selectInput(key, key, [&]() {
        char addressLabel[8];
        for (uint8_t address = 0x20; address <= 0x7F; ++address) {
          const bool listed = (address <= 0x27) ||
              (address >= 0x38 && address <= 0x3F) ||
              (address >= 0x40 && address != 0x70);
          if (!listed) continue;
          snprintf(addressLabel, sizeof(addressLabel), "0x%02X", address);
          sender->selectOption(address, addressLabel,
                               device && device->address == address);
        }
      });
    });
  }
  devicesBox.end();

  sender->tag("style").body(
      "#expander-config.hide-unused .unused-pin{display:none}"
      "#expander-config.hide-used .expander-pin:not(.unused-pin){display:none}"
      ".expander-group>summary{cursor:pointer;font-weight:bold;padding:12px;color:#17212b;background:#e8edf1;border-radius:8px}"
      ".expander-group[open]>summary{margin-bottom:8px}"
      "#expander-config.hide-unused .expander-group:not(:has(.expander-pin:not(.unused-pin))){display:none}"
      "#expander-config.hide-used .expander-group:not(:has(.unused-pin)){display:none}");
  Supla::sendFlash(sender, PSTR("<script>"
      "function rememberExpanderPins(f){Array.from(f.querySelectorAll('.expander-pin')).forEach(function(p,i){"
      "if(!p.expanderOrigin){p.expanderOrigin=p.parentNode;p.expanderRank=i;}});}"
      "function expanderPinGroup(p){var g=p.querySelector('input[name$=\"_g\"]');"
      "var n=g&&!g.disabled&&g.value!==''?Number(g.value):Infinity;"
      "return isFinite(n)?n:Infinity;}"
      "function expanderGroupCompare(enabled){return function(a,b){"
      "return (enabled?(expanderPinGroup(a)-expanderPinGroup(b)):0)||a.expanderRank-b.expanderRank;};}"
      "function sortExpanderPins(enabled){"
      "var scrollX=window.scrollX,scrollY=window.scrollY;"
      "var f=document.getElementById('expander-config'),sorted=document.getElementById('expander-sorted-pins');"
      "var pins=Array.from(f.querySelectorAll('.expander-pin'));rememberExpanderPins(f);"
      "var opened={},active=document.activeElement;"
      "sorted.querySelectorAll('details').forEach(function(d){opened[d.dataset.group]=d.open;});"
      "sorted.replaceChildren();var previousGroup=null,section;"
      "pins.sort(expanderGroupCompare(enabled)).forEach(function(p){"
      "var group=expanderPinGroup(p);"
      "if(enabled&&group!==previousGroup){"
      "section=document.createElement('details');section.className='box expander-group';"
      "section.dataset.group=group;section.open=!!opened[group];"
      "var h=document.createElement('summary');"
      "h.textContent='" S_DEVICE_GROUP ": '+(isFinite(group)?group:'" S_FN_NONE "');"
      "section.appendChild(h);sorted.appendChild(section);previousGroup=group;}"
      "(enabled?section:p.expanderOrigin).appendChild(p);"
      "if(enabled&&p.contains(active))section.open=true;});"
      "sorted.querySelectorAll('details').forEach(function(d){d.firstElementChild.textContent+=' ('+(d.children.length-1)+')';});"
      "f.querySelectorAll('details.expander-pins').forEach(function(d){d.hidden=enabled;});"
      "sorted.hidden=!enabled;"
      "if(!enabled)f.querySelectorAll('.expander-local-sort:checked').forEach(sortExpanderDevice);"
      "if(active&&active.isConnected&&active.closest('.expander-pin')){"
      "active.focus({preventScroll:true});active.scrollIntoView({block:'center'});}"
      "else window.scrollTo(scrollX,scrollY);"
      "}"
      "function sortExpanderDevice(checkbox){"
      "var scrollX=window.scrollX,scrollY=window.scrollY;"
      "var d=checkbox.closest('details'),f=document.getElementById('expander-config');"
      "rememberExpanderPins(f);var pins=Array.from(d.children).filter(function(e){"
      "return e.classList.contains('expander-pin');});"
      "pins.sort(expanderGroupCompare(checkbox.checked)).forEach(function(p){d.appendChild(p);});"
      "window.scrollTo(scrollX,scrollY);"
      "}"
      "var expanderForm=document.getElementById('expander-config');"
      "expanderForm.addEventListener('change',function(event){"
      "var target=event.target;"
      "if(target.id==='expander-sort-group'||target.classList.contains('expander-local-sort'))return;"
      "if(!target.name)return;"
      "if(target.name.startsWith('ep')&&target.name.endsWith('_f')){"
      "var row=target.closest('.expander-pin'),group=row&&row.querySelector('input[type=number]');"
      "if(group){group.disabled=target.value==='0';if(group.disabled)group.value='';}"
#ifdef SUPLA_ROLLERSHUTTER
      "var button=expanderForm.elements['xb'+target.name.slice(2)];"
      "var role=target.options[target.selectedIndex].dataset.button;"
      "if(button&&role!==undefined)button.value=role;"
#endif
      "}"
#ifdef SUPLA_ROLLERSHUTTER
      "if(target.name.startsWith('xb')&&target.name.endsWith('_f')){"
      "var functionSelect=expanderForm.elements['ep'+target.name.slice(2)];"
      "if(!functionSelect)return;"
      "var option=functionSelect.querySelector('option[data-button=\"'+target.value+'\"]')||functionSelect.querySelector('option[data-button=\"0\"]');"
      "if(option)functionSelect.value=option.value;target=functionSelect;}"
#endif
      "if(!/_(f|g)$/.test(target.name))return;"
      "var globalSort=document.getElementById('expander-sort-group');"
      "if(globalSort.checked){sortExpanderPins(true);return;}"
      "var pin=target.closest('.expander-pin');"
      "var device=pin&&(pin.expanderOrigin||pin.closest('details'));"
      "var localSort=device&&device.querySelector('.expander-local-sort');"
      "if(localSort&&localSort.checked)sortExpanderDevice(localSort);"
      "});"
      "</script>"));
  Supla::sendFlash(sender, PSTR("<div data-nx-page='pins' hidden>"));
  sender->tag("label").body([&]() {
    sender->voidTag("input").attr("type", "checkbox").attr("checked", "checked")
        .attr("onchange", "this.form.classList.toggle('hide-used',!this.checked)");
    Supla::sendFlash(sender, PSTR(" " S_SHOW_USED));
  });
  sender->tag("label").body([&]() {
    sender->voidTag("input").attr("type", "checkbox").attr("checked", "checked")
        .attr("onchange", "this.form.classList.toggle('hide-unused',!this.checked)");
    Supla::sendFlash(sender, PSTR(" " S_SHOW_UNUSED));
  });
  sender->tag("label").body([&]() {
    sender->voidTag("input").attr("type", "checkbox").attr("id", "expander-sort-group")
        .attr("onchange", "sortExpanderPins(this.checked)");
    Supla::sendFlash(sender, PSTR(" " S_SORT_BY_DEVICE_GROUP));
  });
  sender->tag("div").attr("id", "expander-sorted-pins")
      .attr("hidden", "hidden").body("");
  for (uint8_t slot = 0; slot < MAX_DEVICES; ++slot) {
    const auto *device = findDevice(slot);
    if (!device) continue;
    auto pinsBox = sender->tag("details");
    pinsBox.attr("class", "box expander-pins").close();
    char key[16], label[32];
    SUPLA_WEB_SNPRINTF(label, sizeof(label), S_EXPANDER_DEV_FMT, slot + 1,
             deviceName(device->type), device->address);
    sender->tag("summary").attr("style", "cursor:pointer;font-weight:bold").body(label);
    sender->tag("label").body([&]() {
      sender->voidTag("input").attr("type", "checkbox").attr("class", "expander-local-sort")
          .attr("onchange", "sortExpanderDevice(this)");
      Supla::sendFlash(sender, PSTR(" " S_SORT_BY_DEVICE_GROUP));
    });
    const uint8_t count = device->type == DEVICE_PCF8574 ? 8 : 16;
    for (uint8_t pin = 0; pin < count; ++pin) {
      const auto *pinCfg = findPin(slot, pin);
      auto pinBox = sender->tag("div");
      pinBox.attr("class", pinCfg ? "expander-pin" : "expander-pin unused-pin")
          .close();
      snprintf(label, sizeof(label), "%s #%u P%u", deviceName(device->type), slot + 1, pin);
      sender->tag("h4").body([&]() {
#if defined(SUPLA_IO_PARAMETERS) || defined(SUPLA_HVAC)
        char href[48] = {};
        const char *linkTitle = "I/O Parameters";
#ifdef SUPLA_HVAC
        if (pinCfg && pinCfg->function == PIN_HVAC && pinCfg->suplaChannel != 0xFF) {
          snprintf(href, sizeof(href), "/hvac?channel=%u", pinCfg->suplaChannel);
          linkTitle = "HVAC";
        }
#endif
        if (href[0]) {
          sender->tag("a").attr("href", href).attr("title", linkTitle).body(label);
          return;
        }
#endif
        sender->send(label);
      });
      snprintf(key, sizeof(key), "ep%u_%u_g", slot, pin);
      labeledFieldP(sender, key, PSTR(S_DEVICE_GROUP), [&]() {
        if (pinCfg) {
          sender->numberInput(
              key, {Supla::fixed(0, 0), Supla::fixed(MAX_CONTROL_GROUPS, 0),
                    Supla::fixed(pinCfg->group, 0), Supla::fixed(1, 0)});
        } else {
          sender->voidTag("input").attr("type", "number").attr("name", key)
              .attr("id", key).attr("min", 0).attr("max", MAX_CONTROL_GROUPS)
              .attr("step", 1).attr("value", "").attr("disabled", "disabled");
        }
      });
      snprintf(key, sizeof(key), "ep%u_%u_f", slot, pin);
      labeledFieldP(sender, key, PSTR(S_FUNCTION), [&]() {
        sender->selectInput(key, key, [&]() {
          sender->selectOption(PIN_NONE, functionName(PIN_NONE), !pinCfg);
#ifdef SUPLA_ROLLERSHUTTER
          const uint8_t buttonFunction = pinCfg && pinCfg->function == PIN_BUTTON ?
              decodeButtonFunction(pinCfg->flags) : BUTTON_FUNCTION_LEGACY;
#endif
          for (uint8_t f = PIN_RELAY; f <= PIN_HVAC; ++f) {
            const auto function = static_cast<PinFunction>(f);
            if (!isFunctionAllowed(device->type, function)) continue;
            bool selected = pinCfg && pinCfg->function == f;
#ifdef SUPLA_ROLLERSHUTTER
            if (function == PIN_BUTTON &&
                (buttonFunction == BUTTON_FUNCTION_ROLLER_UP || buttonFunction == BUTTON_FUNCTION_ROLLER_DOWN))
              selected = false;
#endif
            auto option = sender->tag("option");
            option.attr("value", f).attrIf("selected", selected);
#ifdef SUPLA_ROLLERSHUTTER
            if (function == PIN_BUTTON) option.attr("data-button", BUTTON_FUNCTION_LEGACY);
#endif
            option.body(functionName(function));
            option.end();
#ifdef SUPLA_ROLLERSHUTTER
            if (function == PIN_ROLLER_SHUTTER_DOWN && isFunctionAllowed(device->type, PIN_BUTTON)) {
              sender->tag("option").attr("value", "roller-up").attr("data-button", BUTTON_FUNCTION_ROLLER_UP)
                  .attrIf("selected", pinCfg && pinCfg->function == PIN_BUTTON && buttonFunction == BUTTON_FUNCTION_ROLLER_UP)
                  .body(flashText(sender, PSTR(S_FN_ROLLER_BUTTON_UP)));
              sender->tag("option").attr("value", "roller-down").attr("data-button", BUTTON_FUNCTION_ROLLER_DOWN)
                  .attrIf("selected", pinCfg && pinCfg->function == PIN_BUTTON && buttonFunction == BUTTON_FUNCTION_ROLLER_DOWN)
                  .body(flashText(sender, PSTR(S_FN_ROLLER_BUTTON_DOWN)));
            }
#endif
          }
        });
      });
      snprintf(key, sizeof(key), "ep%u_%u_i", slot, pin);
      if (!pinCfg || pinCfg->function == PIN_RELAY ||
          isRollerFunction(pinCfg->function) || isPwmFunction(pinCfg->function)) {
        const bool activeLow = pinCfg && (pinCfg->flags & FLAG_INVERTED);
        labeledFieldP(sender, key, PSTR(S_ACTIVE_LEVEL), [&]() {
          sender->selectInput(key, key, [&]() {
            sender->selectOption(0, "HIGH", !activeLow);
            sender->selectOption(1, "LOW", activeLow);
          });
        });
      } else {
        labeledFieldP(sender, key, PSTR(S_INVERTED), [&]() {
          sender->voidTag("input").attr("type", "hidden").attr("name", key).attr("value", 0);
          sender->checkboxInput(key, key, pinCfg->flags & FLAG_INVERTED, "1");
        });
      }
      if (pinCfg && pinCfg->function == PIN_RELAY &&
          getOutputFlags(pinCfg->suplaChannel) == &pinCfg->flags) {
        snprintf(key, sizeof(key), "ep%u_%u_s", slot, pin);
        const auto mode = OutputStartup::get(pinCfg->suplaChannel);
        labeledFieldP(sender, key, PSTR(S_STARTUP_STATE), [&]() {
          sender->selectInput(key, key, [&]() {
            sender->selectOption(OutputStartup::Off, "OFF", mode == OutputStartup::Off);
            sender->selectOption(OutputStartup::On, "ON", mode == OutputStartup::On);
            selectOptionP(sender, OutputStartup::Restore, PSTR(S_RESTORE), mode == OutputStartup::Restore);
          });
        });
      }
      pinBox.end();
    }
    pinsBox.end();
  }
  Supla::sendFlash(sender, PSTR("</div>"));
  if (hasButtons()) {
    Supla::sendFlash(sender, PSTR("<div data-nx-page='buttons' hidden>"));
    sendButtonParameters(sender);
    Supla::sendFlash(sender, PSTR("</div>"));
  }
  sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
  form.end();
  Supla::sendFlash(sender, PSTR("<script>(function(){"
      "var f=document.getElementById('expander-config');"
      "var initial=new FormData(f);"
      "f.addEventListener('submit',function(event){"
      "var current=new FormData(f);"
      "function changed(name){return JSON.stringify(initial.getAll(name))!=="
      "JSON.stringify(current.getAll(name));}"
      "function keep(name){var pin=/^(ep|xb)([0-9]+_[0-9]+)_/.exec(name);"
      "if(!pin)return true;"
      "var prefix='ep'+pin[2]+'_';"
      "return changed(name)||changed(prefix+'f')||changed(prefix+'g');}"
      "var count=current.has('csrf')?0:1;"
      "current.forEach(function(value,name){if(keep(name))++count;});"
      "if(count>256){event.preventDefault();"
      "WebMessage.error(f.getAttribute('data-limit-error'));return;}"
      "Array.from(f.elements).forEach(function(e){"
      "if(!keep(e.name))e.disabled=true;"
      "});});})();</script>"));
}

bool Parameter::handleResponse(const char *key, const char *value) {
  if (strncmp(key, "ex", 2) && strncmp(key, "ep", 2) && strncmp(key, "xb", 2)) return false;
  if (!previous && !invalid) {
    const size_t size = 2 + sizeof(devices) + pinCount * sizeof(PinConfig);
    previous.reset(new (std::nothrow) uint8_t[size]);
    if (!previous) {
      invalid = true;
      WebMessage::error(PSTR(S_EXP_ERR_MEMORY));
    } else {
      previous[0] = deviceCount;
      previous[1] = pinCount;
      previousOutputChannel = nextOutputChannel;
      previousInputChannel = nextInputChannel;
      memcpy(previous.get() + 2, devices, sizeof(devices));
      if (pinCount) memcpy(previous.get() + 2 + sizeof(devices), pins, pinCount * sizeof(PinConfig));
    }
  }
  if (!previous) return true;
  if (invalid) return true;
  if (handleButtonParameter(key, value)) {
    changed = true;
    return true;
  }
  unsigned slot = 0, pin = 0;
  char field = 0;
  if (sscanf(key, "ex%u_%c", &slot, &field) == 2 && slot < MAX_DEVICES) {
    if (field == 't') {
      const auto type = static_cast<DeviceType>(atoi(value));
      if (type == DEVICE_NONE) removeDevice(slot);
      else {
        auto *device = findDevice(slot);
        if (!device && deviceCount < MAX_DEVICES) {
          device = &devices[deviceCount++];
          *device = {};
        }
        if (device) { device->slot = slot; device->type = type; if (!device->address) device->address = 0x20 + slot; }
      }
    } else if (field == 'b') {
      auto *device = findDevice(slot);
      const int bus = atoi(value);
      if (device) {
        if (bus >= 0 && bus <= 1) device->bus = bus;
        else invalid = true;
      }
    } else if (field == 'a') {
      auto *device = findDevice(slot);
      const unsigned long address = strtoul(value, nullptr, 0);
      if (device) {
        const uint8_t parsed = address <= 0x7F ? address : 0xFF;
        device->address = isAddressAllowed(device->type, parsed)
            ? parsed
            : (device->type == DEVICE_PCA9685 ? 0x40 : 0x20 + slot);
      }
    }
    changed = true;
    return true;
  }
  if (sscanf(key, "ep%u_%u_%c", &slot, &pin, &field) != 3 || slot >= MAX_DEVICES || pin >= 16) return false;
  if (!findDevice(slot)) return true;
  auto *cfg = findPin(slot, pin);
  auto function = static_cast<PinFunction>(atoi(value));
#ifdef SUPLA_ROLLERSHUTTER
  int buttonFunction = -1;
  if (field == 'f' && (strcmp(value, "roller-up") == 0 || strcmp(value, "roller-down") == 0)) {
    function = PIN_BUTTON;
    buttonFunction = strcmp(value, "roller-up") == 0 ? BUTTON_FUNCTION_ROLLER_UP : BUTTON_FUNCTION_ROLLER_DOWN;
  }
#endif
  if (!cfg && (field == 'g' || (field == 'f' && function != PIN_NONE))) {
    if (pinCount >= MAX_PINS || !reservePins(pinCount + 1)) {
      changed = true;
      invalid = true;
      return true;
    }
    cfg = &pins[pinCount++];
    *cfg = {static_cast<uint8_t>(slot), static_cast<uint8_t>(pin), PIN_NONE, 0, 0xFF, 0};
  }
  if (!cfg) return true;
  if (field == 'f') {
#ifdef SUPLA_ROLLERSHUTTER
    if (function == PIN_BUTTON && buttonFunction < 0 && cfg->function == PIN_BUTTON &&
        (decodeButtonFunction(cfg->flags) == BUTTON_FUNCTION_ROLLER_UP ||
         decodeButtonFunction(cfg->flags) == BUTTON_FUNCTION_ROLLER_DOWN))
      buttonFunction = BUTTON_FUNCTION_LEGACY;
#endif
    if (function != cfg->function) {
      const bool groupedTransition = isRollerFunction(function) || isPwmFunction(function) ||
          isRollerFunction(cfg->function) || isPwmFunction(cfg->function);
      if (!sameChannelCategory(function, cfg->function) || groupedTransition)
        cfg->suplaChannel = 0xFF;
      cfg->flags &= ~CHANNEL_STARTUP_MASK;
      cfg->function = function;
    }
#ifdef SUPLA_ROLLERSHUTTER
    if (buttonFunction >= 0) cfg->flags = encodeButtonFunction(cfg->flags, buttonFunction);
#endif
  }
  else if (field == 'g') {
    const int group = atoi(value);
    if (group < 0 || group > MAX_CONTROL_GROUPS)
      invalid = true;
    else {
      if (group != cfg->group && ((group && (cfg->function == PIN_RELAY || cfg->function == PIN_BINARY_SENSOR)) ||
          isRollerFunction(cfg->function) || isPwmFunction(cfg->function)))
        cfg->suplaChannel = 0xFF;
      cfg->group = group;
    }
  }
  else if (field == 'i') {
    if (atoi(value)) cfg->flags |= FLAG_INVERTED;
    else cfg->flags &= ~FLAG_INVERTED;
  }
  else if (field == 's') {
    if (cfg->function != PIN_RELAY && !isPwmFunction(cfg->function)) return true;
    char *end = nullptr;
    const long mode = strtol(value, &end, 10);
    if (end == value || *end || mode < OutputStartup::Restore || mode > OutputStartup::On) {
      invalid = true;
    } else {
      const uint8_t encoded = mode == OutputStartup::On ? CHANNEL_STARTUP_MASK :
          mode == OutputStartup::Off ? 0x40 : 0;
      cfg->flags = (cfg->flags & ~CHANNEL_STARTUP_MASK) | encoded;
    }
  }
  changed = true;
  return true;
}

void Parameter::onProcessingEnd() {
  if (invalid) {
#ifdef SUPLA_BUTTON_LOCKS
    buttonLocks.finish(false);
#endif
    if (previous) {
      nextOutputChannel = previousOutputChannel;
      nextInputChannel = previousInputChannel;
      deviceCount = previous[0];
      pinCount = previous[1];
      memcpy(devices, previous.get() + 2, sizeof(devices));
      if (pinCount) memcpy(pins, previous.get() + 2 + sizeof(devices), pinCount * sizeof(PinConfig));
      WebMessage::error(invalidReason ? invalidReason :
          PSTR(S_EXP_ERR_INVALID_DISCARD));
    }
    previous.reset();
    changed = false;
    invalid = false;
    invalidReason = nullptr;
    return;
  }
  for (uint8_t i = 0; i < pinCount;) {
    const auto *device = findDevice(pins[i].deviceSlot);
    const uint8_t devicePinCount =
        device && device->type == DEVICE_PCF8574 ? 8 : 16;
    if (device && pins[i].function != PIN_NONE &&
        pins[i].pin < devicePinCount) {
      ++i;
      continue;
    }
    memmove(&pins[i], &pins[i + 1], (pinCount - i - 1) * sizeof(pins[0]));
    --pinCount;
  }
  if (changed && previous && deviceCount == previous[0] && pinCount == previous[1] &&
      memcmp(devices, previous.get() + 2, sizeof(devices)) == 0 &&
      (!pinCount || memcmp(pins, previous.get() + 2 + sizeof(devices),
                           pinCount * sizeof(PinConfig)) == 0)) {
    changed = false;
  }
  const char *error = nullptr;
  if (changed) {
    uint8_t replaceable[(SUPLA_CHANNELMAXCOUNT + 7) / 8] = {};
    if (previous) {
      const uint8_t oldPinCount = previous[1];
      const auto *oldPins = reinterpret_cast<const PinConfig *>(
          previous.get() + 2 + sizeof(devices));
      for (uint8_t i = 0; i < oldPinCount; ++i)
        if (oldPins[i].function != PIN_NONE && oldPins[i].suplaChannel < SUPLA_CHANNELMAXCOUNT)
          replaceable[oldPins[i].suplaChannel / 8] |= 1u << (oldPins[i].suplaChannel % 8);
    }
    for (uint8_t i = 0; i < deviceCount && !error; ++i) {
      const auto bus = devices[i].bus;
#ifndef SUPLA_SECOND_I2C
      if (bus) {
        error = PSTR(S_EXP_ERR_NO_I2C2);
        break;
      }
#endif
      const uint8_t sda = getChannelGpio(CHANNEL_I2C_SDA, bus + 1);
      const uint8_t scl = getChannelGpio(CHANNEL_I2C_SCL, bus + 1);
      if (sda == 255 || scl == 255)
        error = bus ? PSTR(S_EXP_ERR_I2C_G2) :
                      PSTR(S_EXP_ERR_I2C_G1);
      else if (sda == scl)
        error = PSTR(S_EXP_ERR_SAME_PINS);
    }
    if (invalid)
      error = PSTR(S_EXP_ERR_INVALID);
    else if (!error && !prepareChannels(replaceable))
      error = PSTR(S_EXP_ERR_NO_CH);
    else if (!error && !prepareRollerShutters())
      error = PSTR(S_EXP_ERR_ROLLER);
    else if (!error && !preparePwmGroups())
      error = PSTR(S_EXP_ERR_INVALID);
    else if (!error && !validate())
      error = PSTR(S_EXP_ERR_IN_USE);
    else if (!error && !validateRollerChannels(replaceable))
      error = PSTR(S_EXP_ERR_IN_USE);

    if (error) {
      WebMessage::error(error);
    } else if (save()) {
      WebMessage::requireRestart();
    } else {
      error = PSTR(S_EXP_ERR_SAVE);
      WebMessage::error(error);
    }
    if (error && previous) {
      nextOutputChannel = previousOutputChannel;
      nextInputChannel = previousInputChannel;
      deviceCount = previous[0];
      pinCount = previous[1];
      memcpy(devices, previous.get() + 2, sizeof(devices));
      if (pinCount) memcpy(pins, previous.get() + 2 + sizeof(devices), pinCount * sizeof(PinConfig));
    }
  }
  bool saved = !error;
#ifdef SUPLA_BUTTON_LOCKS
  saved = buttonLocks.finish(saved);
#endif
  if (previous && saved) WebMessage::success(PSTR(S_EXP_SAVED));
  previous.reset();
  changed = false;
  invalid = false;
  invalidReason = nullptr;
}

namespace {
const char *const buttonTypeCodes[] = {
    "monostable", "bistable", "motion_sensor", "reserved"};
const char *const buttonFunctionCodes[] = {
    "lighting", "hvac_minus", "hvac_plus", "hvac_mode", "roller_up",
    "roller_down", "panel_minus", "panel_plus", "panel_ok"};

const char *functionCode(PinFunction function) {
  switch (function) {
    case PIN_RELAY: return "relay";
    case PIN_BUTTON: return "button";
    case PIN_BINARY_SENSOR: return "binary";
    case PIN_ROLLER_SHUTTER_UP: return "roller_up";
    case PIN_ROLLER_SHUTTER_DOWN: return "roller_down";
    case PIN_RGB_R: return "rgb_r";
    case PIN_RGB_G: return "rgb_g";
    case PIN_RGB_B: return "rgb_b";
    case PIN_CCT_WARM: return "cct_warm";
    case PIN_CCT_COLD: return "cct_cold";
    case PIN_HVAC: return "hvac";
    default: return nullptr;
  }
}

const char kInvalidExpanderJson[] PROGMEM = S_EJ_INVALID;

class JsonReader {
 public:
  explicit JsonReader(const char *text) : cursor(text) {}
  const char *error = kInvalidExpanderJson;
#ifdef SUPLA_ADC
  bool adc() {
    spaces();
    return Adc::readJson(cursor, false) || fail(PSTR(S_EJ_ADC));
  }
#endif
  bool fail(const char *message) { error = message; return false; }
  bool take(char value) {
    spaces();
    if (*cursor != value) return false;
    ++cursor;
    return true;
  }
  bool expect(char value) { return take(value) || fail(PSTR(S_EJ_SYNTAX)); }
  bool string(char *text, size_t capacity) {
    if (!expect('"')) return false;
    size_t count = 0;
    for (; *cursor && *cursor != '"'; ++cursor) {
      if (static_cast<unsigned char>(*cursor) < 32 || *cursor == '\\' || count + 1 >= capacity)
        return fail(PSTR(S_EJ_STRING));
      text[count++] = *cursor;
    }
    if (*cursor != '"') return fail(PSTR(S_EJ_UNTERMINATED));
    ++cursor;
    text[count] = 0;
    return true;
  }
  bool number(uint32_t &value) {
    spaces();
    if (*cursor < '0' || *cursor > '9') return fail(PSTR(S_EJ_UINT));
    const bool zero = *cursor == '0';
    uint8_t digits = 0;
    value = 0;
    for (; *cursor >= '0' && *cursor <= '9'; ++cursor) {
      const uint8_t digit = *cursor - '0';
      if ((zero && digits) || value > (UINT32_MAX - digit) / 10) return fail(PSTR(S_EJ_RANGE));
      value = value * 10 + digit;
      ++digits;
    }
    return true;
  }
  bool boolean(bool &value) {
    spaces();
    if (!strncmp(cursor, "true", 4)) { cursor += 4; value = true; return true; }
    if (!strncmp(cursor, "false", 5)) { cursor += 5; value = false; return true; }
    return fail(PSTR(S_EJ_BOOL));
  }
  bool namedNumber(uint32_t &value, const char *const *codes, size_t count) {
    spaces();
    if (*cursor != '"') return number(value);
    char text[20];
    if (!string(text, sizeof(text))) return false;
    for (size_t i = 0; i < count; ++i) {
      if (!strcmp(text, codes[i])) { value = i; return true; }
    }
    return fail(PSTR(S_EJ_BUTTON_PARAM));
  }
  bool mark(uint16_t &mask, uint8_t bit) {
    if (mask & (1u << bit)) return fail(PSTR(S_EJ_DUP_FIELD));
    mask |= 1u << bit;
    return true;
  }
  template <typename F> bool object(F field) {
    if (!expect('{')) return false;
    if (take('}')) return true;
    for (;;) {
      char key[24];
      if (!string(key, sizeof(key)) || !expect(':') || !field(key)) return false;
      if (take('}')) return true;
      if (!expect(',')) return false;
    }
  }
  template <typename F> bool array(F item) {
    if (!expect('[')) return false;
    if (take(']')) return true;
    for (;;) {
      if (!item()) return false;
      if (take(']')) return true;
      if (!expect(',')) return false;
    }
  }
  bool done() {
    for (; *cursor && strchr(" \t\r\n", *cursor); ++cursor) {}
    return !*cursor || fail(PSTR(S_EJ_TRAILING));
  }
 private:
  const char *cursor;
  void spaces() { for (; *cursor && strchr(" \t\r\n", *cursor); ++cursor) {} }
};

struct ImportConfig {
  DeviceConfig devices[MAX_DEVICES] = {};
  std::unique_ptr<PinConfig[]> pins{new (std::nothrow) PinConfig[MAX_PINS]()};
  uint8_t deviceCount = 0;
  uint8_t pinCount = 0;
  uint8_t nextOutput = 0;
  uint8_t nextInput = EXPANDER_OUTPUT_END;
};

bool parsePin(JsonReader &reader, PinConfig &pin) {
  uint16_t mask = 0;
  bool activeLow = false;
  bool configButton = false;
  uint8_t startup = 0, buttonType = 0, buttonFunction = 0;
  pin.suplaChannel = 255;
  if (!reader.object([&](const char *key) {
    uint32_t number;
    char text[20];
    if (!strcmp(key, "config_button")) {
      return reader.mark(mask, 9) && reader.boolean(configButton);
    }
    if (!strcmp(key, "function")) {
      if (!reader.mark(mask, 1) || !reader.string(text, sizeof(text))) return false;
      for (uint8_t function = PIN_RELAY; function <= PIN_HVAC; ++function) {
        const char *code = functionCode(static_cast<PinFunction>(function));
        if (code && !strcmp(text, code)) { pin.function = static_cast<PinFunction>(function); return true; }
      }
      return reader.fail(PSTR(S_EJ_PIN_FUNCTION));
    }
    if (!strcmp(key, "active_level")) {
      if (!reader.mark(mask, 5) || !reader.string(text, sizeof(text))) return false;
      if (!strcmp(text, "LOW")) activeLow = true;
      else if (!strcmp(text, "HIGH")) activeLow = false;
      else return reader.fail(PSTR(S_EJ_ACTIVE_LEVEL));
      return true;
    }
    if (!strcmp(key, "startup")) {
      if (!reader.mark(mask, 6) || !reader.string(text, sizeof(text))) return false;
      if (!strcmp(text, "restore")) startup = 0;
      else if (!strcmp(text, "off")) startup = 0x40;
      else if (!strcmp(text, "on")) startup = 0xC0;
      else return reader.fail(PSTR(S_EJ_STARTUP));
      return true;
    }
    const int bit = !strcmp(key, "pin") ? 0 : !strcmp(key, "group") ? 2 :
        !strcmp(key, "channel") ? 3 :
        !strcmp(key, "button_type") ? 7 : !strcmp(key, "button_function") ? 8 : -1;
    if (bit < 0) return reader.fail(PSTR(S_EJ_PIN_FIELD));
    if (!reader.mark(mask, bit)) return false;
    if (bit == 7) {
      if (!reader.namedNumber(number, buttonTypeCodes, 4)) return false;
    } else if (bit == 8) {
      if (!reader.namedNumber(number, buttonFunctionCodes, 9)) return false;
    } else if (!reader.number(number)) return false;
#ifdef SUPLA_DISPLAY
    constexpr uint8_t maxButtonFunction = BUTTON_FUNCTION_PANEL_OK;
#else
    constexpr uint8_t maxButtonFunction = 7;
#endif
    const uint32_t limit = bit == 0 ? 15 : bit == 2 ? MAX_CONTROL_GROUPS :
        bit == 3 ? SUPLA_CHANNELMAXCOUNT - 1 : bit == 7 ? 3 : bit == 8 ? maxButtonFunction : 255;
    if (number > limit) return reader.fail(PSTR(S_EJ_PIN_LIMIT));
    switch (bit) {
      case 0: pin.pin = number; break;
      case 2: pin.group = number; break;
      case 3: pin.suplaChannel = number; break;
      case 7: buttonType = number; break;
      case 8: buttonFunction = number; break;
    }
    return true;
  })) return false;
  if ((mask & 3) != 3 || !(mask & (1u << 5)))
    return reader.fail(PSTR(S_EJ_PIN_NEEDS));
  if (mask & (1u << 5)) pin.flags = (pin.flags & ~FLAG_INVERTED) | (activeLow ? FLAG_INVERTED : 0);
  if (mask & (1u << 6)) {
    if (pin.function != PIN_RELAY && !isPwmFunction(pin.function)) return reader.fail(PSTR(S_EJ_NO_STARTUP));
    pin.flags = (pin.flags & ~CHANNEL_STARTUP_MASK) | startup;
  }
  if ((mask & ((1u << 7) | (1u << 8))) && pin.function != PIN_BUTTON)
    return reader.fail(PSTR(S_EJ_BUTTON_PIN));
  if ((mask & (1u << 9)) && pin.function != PIN_BUTTON)
    return reader.fail(PSTR(S_EJ_CONFIG_PIN));
  if (mask & (1u << 9))
    pin.flags = (pin.flags & ~BUTTON_CONFIG_FLAG) | (configButton ? BUTTON_CONFIG_FLAG : 0);
  if (mask & (1u << 7)) pin.flags = (pin.flags & ~BUTTON_TYPE_MASK) | (buttonType << BUTTON_TYPE_SHIFT);
  if (mask & (1u << 8)) pin.flags = encodeButtonFunction(pin.flags, buttonFunction);
  if ((pin.function == PIN_RELAY || isPwmFunction(pin.function)) && !(mask & (1u << 6)))
    return reader.fail(PSTR(S_EJ_OUTPUT_STARTUP));
  return true;
}

bool parseDevice(JsonReader &reader, ImportConfig &config) {
  if (config.deviceCount >= MAX_DEVICES) return reader.fail(PSTR(S_EJ_TOO_MANY));
  auto &device = config.devices[config.deviceCount++];
  const uint8_t firstPin = config.pinCount;
  uint16_t mask = 0;
  if (!reader.object([&](const char *key) {
    uint32_t number;
    char text[16];
    if (!strcmp(key, "slot")) {
      if (!reader.mark(mask, 0) || !reader.number(number) || number >= MAX_DEVICES)
        return reader.fail(PSTR(S_EJ_SLOT));
      device.slot = number; return true;
    }
    if (!strcmp(key, "type")) {
      if (!reader.mark(mask, 1) || !reader.string(text, sizeof(text))) return false;
      if (!strcmp(text, "PCF8574")) device.type = DEVICE_PCF8574;
      else if (!strcmp(text, "MCP23017")) device.type = DEVICE_MCP23017;
      else if (!strcmp(text, "PCA9685")) device.type = DEVICE_PCA9685;
      else if (!strcmp(text, "PCF8575")) device.type = DEVICE_PCF8575;
      else if (!strcmp(text, "PCA9535") || !strcmp(text, "XL9535")) device.type = DEVICE_PCA9535;
      else return reader.fail(PSTR(S_EJ_DRIVER));
      return true;
    }
    if (!strcmp(key, "address")) {
      if (!reader.mark(mask, 2) || !reader.string(text, sizeof(text))) return false;
      if (strlen(text) != 4 || strncmp(text, "0x", 2) ||
          !isxdigit(static_cast<unsigned char>(text[2])) || !isxdigit(static_cast<unsigned char>(text[3])))
        return reader.fail(PSTR(S_EJ_ADDRESS));
      device.address = strtoul(text + 2, nullptr, 16); return true;
    }
    if (!strcmp(key, "bus")) {
      if (!reader.mark(mask, 4) || !reader.number(number) || number > 1)
        return reader.fail(PSTR(S_EJ_BUS));
      device.bus = number;
      return true;
    }
    if (!strcmp(key, "pins")) return reader.mark(mask, 3) && reader.array([&]() {
      if (config.pinCount >= MAX_PINS) return reader.fail(PSTR(S_EJ_TOO_MANY_PINS));
      return parsePin(reader, config.pins[config.pinCount++]);
    });
    return reader.fail(PSTR(S_EJ_FIELD));
  })) return false;
  if ((mask & 15) != 15) return reader.fail(PSTR(S_EJ_NEEDS));
  for (uint8_t i = firstPin; i < config.pinCount; ++i) config.pins[i].deviceSlot = device.slot;
  return true;
}

bool grouped(const PinConfig &pin) { return isRollerFunction(pin.function) || isPwmFunction(pin.function); }
bool sameGroup(const PinConfig &a, const PinConfig &b) {
  return grouped(a) && grouped(b) && a.group && a.group == b.group &&
         baseForFunction(a.function) == baseForFunction(b.function);
}
bool planChannels(JsonReader &reader, ImportConfig &config) {
  uint8_t reserved[(SUPLA_CHANNELMAXCOUNT + 7) / 8] = {};
  uint8_t replaceable[(SUPLA_CHANNELMAXCOUNT + 7) / 8] = {};
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function != PIN_NONE && pins[i].suplaChannel < SUPLA_CHANNELMAXCOUNT)
      replaceable[pins[i].suplaChannel / 8] |= 1u << (pins[i].suplaChannel % 8);
  for (uint8_t i = 0; i < ::config.channelCount; ++i) {
    const auto &channel = ::config.channels[i];
    if (channel.type == CHANNEL_NONE) continue;
    const uint16_t end = static_cast<uint16_t>(channel.suplaChannelNumber) +
                         getReservedChannelSpan(channel.type);
    for (uint16_t number = channel.suplaChannelNumber;
         number < end && number < SUPLA_CHANNELMAXCOUNT; ++number)
      reserved[number / 8] |= 1u << (number % 8);
  }
  for (uint8_t i = 0; i < config.deviceCount; ++i) {
    const auto &device = config.devices[i];
    if (!isDeviceTypeEnabled(device.type)) {
      if (device.type == DEVICE_PCA9535) return reader.fail(PSTR(S_EJ_PCA9535));
      if (device.type == DEVICE_PCF8575) return reader.fail(PSTR(S_EJ_PCF8575));
      if (device.type == DEVICE_PCF8574) return reader.fail(PSTR(S_EJ_PCF8574));
      if (device.type == DEVICE_MCP23017) return reader.fail(PSTR(S_EJ_MCP23017));
      return reader.fail(PSTR(S_EJ_PCA9685));
    }
#ifndef SUPLA_SECOND_I2C
    if (device.bus) return reader.fail(PSTR(S_EXP_ERR_NO_I2C2));
#endif
    if (!isAddressAllowed(device.type, device.address))
      return reader.fail(PSTR(S_EJ_ADDR_UNAVAILABLE));
    for (uint8_t j = 0; j < i; ++j)
      if (device.slot == config.devices[j].slot ||
          (device.bus == config.devices[j].bus && device.address == config.devices[j].address))
        return reader.fail(PSTR(S_EJ_DUP_SLOT));
  }
  for (uint8_t i = 0; i < config.pinCount; ++i) {
    auto &pin = config.pins[i];
    const DeviceConfig *device = nullptr;
    for (uint8_t j = 0; j < config.deviceCount; ++j)
      if (config.devices[j].slot == pin.deviceSlot) device = &config.devices[j];
    if (!device) return reader.fail(PSTR(S_EJ_NO_DEVICE));
#ifndef SUPLA_ROLLERSHUTTER
    if (isRollerFunction(pin.function))
      return reader.fail(PSTR(S_EJ_ROLLER));
#endif
    if (!isFunctionAllowed(device->type, pin.function))
      return reader.fail(PSTR(S_EJ_FUNCTION_UNAVAILABLE));
    if (pin.pin >= (device->type == DEVICE_PCF8574 ? 8 : 16))
      return reader.fail(PSTR(S_EJ_CAPACITY));
    if (grouped(pin) && !pin.group)
      return reader.fail(PSTR(S_EJ_GROUP_ZERO));
    const uint8_t groupChannel = channelForPinGroup(pin);
    if (groupChannel != 0xFF) {
      if (pin.suplaChannel != 0xFF && pin.suplaChannel != groupChannel)
        return reader.fail(PSTR(S_EJ_CH_CONFLICT));
      pin.suplaChannel = groupChannel;
    }
    for (uint8_t j = 0; j < i; ++j)
      if (pin.deviceSlot == config.pins[j].deviceSlot && pin.pin == config.pins[j].pin)
        return reader.fail(PSTR(S_EJ_DUP_PIN));
    if (pin.suplaChannel != 255 &&
        pin.suplaChannel >= EXPANDER_INPUT_END && pin.suplaChannel < EXPANDER_SENSOR_FIRST)
      return reader.fail(PSTR(S_EJ_CH_CONFLICT));
    if (pin.suplaChannel != 255) {
      const uint16_t end = static_cast<uint16_t>(pin.suplaChannel) + 1;
      if (end > SUPLA_CHANNELMAXCOUNT) return reader.fail(PSTR(S_EJ_CH_CONFLICT));
      for (uint16_t number = pin.suplaChannel; number < end; ++number)
        if (!isSuplaChannelRangeAvailable(number, 1) &&
            !(replaceable[number / 8] & (1u << (number % 8))))
          return reader.fail(PSTR(S_EJ_CH_CONFLICT));
    }
  }
  for (uint8_t i = 0; i < config.pinCount; ++i) {
    auto &pin = config.pins[i];
    if (!grouped(pin)) continue;
    for (uint8_t j = 0; j < config.pinCount; ++j) if (sameGroup(pin, config.pins[j])) {
      const uint8_t channel = config.pins[j].suplaChannel;
      if (channel == 255) continue;
      if (pin.suplaChannel != 255 && pin.suplaChannel != channel)
        return reader.fail(PSTR(S_EJ_SHARE_CHANNEL));
      pin.suplaChannel = channel;
    }
  }
  for (uint8_t i = 0; i < config.pinCount; ++i) {
    const auto &pin = config.pins[i];
    if (pin.suplaChannel == 255) continue;
    for (uint8_t j = 0; j < i; ++j)
      if (pin.suplaChannel == config.pins[j].suplaChannel && !sameGroup(pin, config.pins[j]))
        return reader.fail(PSTR(S_EJ_DUP_CHANNEL));
    reservePinChannels(reserved, pin);
  }
  for (uint8_t i = 0; i < config.pinCount; ++i) {
    auto &pin = config.pins[i];
    if (pin.suplaChannel != 255) continue;
    pin.suplaChannel = findFreeExpanderTemplateChannel(
        baseForFunction(pin.function), reserved, replaceable);
    if (pin.suplaChannel == 255) return reader.fail(PSTR(S_EJ_NO_CHANNEL));
    reservePinChannels(reserved, pin);
    for (uint8_t j = i + 1; j < config.pinCount; ++j)
      if (sameGroup(pin, config.pins[j])) config.pins[j].suplaChannel = pin.suplaChannel;
  }
  for (uint8_t i = 0; i < config.pinCount; ++i) {
    const auto &pin = config.pins[i];
    rememberChannel(pin.suplaChannel, config.nextOutput, config.nextInput);
  }
  return true;
}

bool validateImport(ImportConfig &config) {
  DeviceConfig oldDevices[MAX_DEVICES];
  uint8_t replaceable[(SUPLA_CHANNELMAXCOUNT + 7) / 8] = {};
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function != PIN_NONE && pins[i].suplaChannel < SUPLA_CHANNELMAXCOUNT)
      replaceable[pins[i].suplaChannel / 8] |= 1u << (pins[i].suplaChannel % 8);
  memcpy(oldDevices, devices, sizeof(devices));
  auto *oldPins = pins;
  const uint8_t oldDeviceCount = deviceCount, oldPinCount = pinCount;
  memcpy(devices, config.devices, sizeof(devices));
  pins = config.pins.get();
  deviceCount = config.deviceCount;
  pinCount = config.pinCount;
  const bool valid = prepareRollerShutters() && preparePwmGroups() && validate() &&
                     validateRollerChannels(replaceable);
  memcpy(devices, oldDevices, sizeof(devices));
  pins = oldPins;
  deviceCount = oldDeviceCount;
  pinCount = oldPinCount;
  return valid;
}

bool commitImport(const ImportConfig &config) {
  const size_t payloadSize = 3 + config.deviceCount * sizeof(DeviceConfig) + config.pinCount * sizeof(PinConfig);
  const size_t size = payloadSize + (config.nextOutput ? 1 : 0) +
      (config.nextInput > EXPANDER_OUTPUT_END ? 1 : 0);
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[size]);
  if (!data) return false;
  data[0] = kConfigVersion; data[1] = config.deviceCount; data[2] = config.pinCount;
  memcpy(data.get() + 3, config.devices, config.deviceCount * sizeof(DeviceConfig));
  memcpy(data.get() + 3 + config.deviceCount * sizeof(DeviceConfig), config.pins.get(),
         config.pinCount * sizeof(PinConfig));
  size_t offset = payloadSize;
  if (config.nextOutput) data[offset++] = config.nextOutput;
  if (config.nextInput > EXPANDER_OUTPUT_END) data[offset++] = config.nextInput;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !cfg->setBlob(kConfigKey, reinterpret_cast<const char *>(data.get()), size))
    return false;
  nextOutputChannel = config.nextOutput;
  nextInputChannel = config.nextInput;
  cfg->saveWithDelay(1000);
  return true;
}
}  // namespace

bool importJson(const char *json) {
  if (jsonRestartPending) { WebMessage::error(PSTR(S_RESTART_PENDING)); return false; }
  size_t length = 0, contentLength = 0;
  bool inString = false;
  if (json) for (; length <= 4 * kJsonLimit && json[length]; ++length) {
    const char value = json[length];
    if (value == '"') inString = !inString;
    if (inString || !strchr(" \t\r\n", value)) ++contentLength;
  }
  if (!contentLength || contentLength > kJsonLimit || length > 4 * kJsonLimit) {
    WebMessage::error(PSTR(S_EJ_SIZE));
    return false;
  }
  ImportConfig candidate;
  if (!candidate.pins) { WebMessage::error(PSTR(S_EJ_MEMORY)); return false; }
  JsonReader reader(json);
  uint16_t gpioValues[64] = {};
  uint8_t gpioCount = 0;
  char name[SUPLA_DEVICE_NAME_MAXSIZE] = {};
  uint16_t mask = 0;
  const bool parsed = reader.object([&](const char *key) {
    const bool inputHistory = !strcmp(key, "EXPANDER_NEXT_INPUT");
    if (inputHistory || !strcmp(key, "EXPANDER_NEXT_OUTPUT")) {
      uint32_t value;
      if (!reader.mark(mask, inputHistory ? 5 : 4) || !reader.number(value) ||
          value > (inputHistory ? SUPLA_CHANNELMAXCOUNT : EXPANDER_OUTPUT_END) ||
          (inputHistory && value < EXPANDER_OUTPUT_END))
        return reader.fail(PSTR(S_EJ_CH_CONFLICT));
      // Legacy allocation history is accepted, but rebuilt from the imported pins.
      return true;
    }
    if (!strcmp(key, "NAME")) return reader.mark(mask, 1) && reader.string(name, sizeof(name)) &&
        (name[0] || reader.fail(PSTR(S_EJ_NAME_EMPTY)));
    if (!strcmp(key, "GPIO")) return reader.mark(mask, 2) && reader.array([&]() {
      uint32_t value;
      if (gpioCount >= sizeof(gpioValues) / sizeof(gpioValues[0]) || !reader.number(value) || value > UINT16_MAX)
        return reader.fail(PSTR(S_EJ_GPIO_VALUE));
      gpioValues[gpioCount++] = value;
      return true;
    });
#ifdef SUPLA_ADC
    if (!strcmp(key, "ADC")) return reader.mark(mask, 3) && reader.adc();
#endif
    if (strcmp(key, "EXPANDERS")) return reader.fail(PSTR(S_EJ_SECTION));
    return reader.mark(mask, 0) && reader.array([&]() { return parseDevice(reader, candidate); });
  }) && reader.done();
  if (parsed && !(mask & 1)) { WebMessage::error(PSTR(S_EJ_REQUIRES_EXPANDERS)); return false; }
  if (!parsed) { WebMessage::error(reader.error); return false; }
#ifdef SUPLA_ADC
  if (!Adc::importJson(json, false)) { WebMessage::error(PSTR(S_EJ_ADC_GPIO)); return false; }
#endif
  std::unique_ptr<ConfigData> previous;
  if (mask & 4) {
    previous.reset(new (std::nothrow) ConfigData(config));
    if (!previous) { WebMessage::error(PSTR(S_EJ_GPIO_MEMORY)); return false; }
  }
  struct RestoreConfig {
    const ConfigData *previous;
    ~RestoreConfig() {
      if (previous) config = *previous;
      importDeviceCount = -1;
    }
  } restore{previous.get()};
  importDeviceCount = candidate.deviceCount;
  if (previous && !Supla::Html::TemplateParameter::prepareGpioImport(gpioValues, gpioCount, *previous)) {
    return false;
  }
  if (!planChannels(reader, candidate)) { WebMessage::error(reader.error); return false; }
  for (uint8_t i = 0; i < candidate.pinCount; ++i) {
    for (uint8_t j = 0; j < config.channelCount; ++j) {
      const auto &channel = config.channels[j];
      if (getFunctionByType(channel.type).base == BASE_NONE) continue;
      const uint16_t end = static_cast<uint16_t>(channel.suplaChannelNumber) + getReservedChannelSpan(channel.type);
      if (candidate.pins[i].suplaChannel >= channel.suplaChannelNumber && candidate.pins[i].suplaChannel < end) {
        WebMessage::error(PSTR(S_EJ_OVERLAP)); return false;
      }
    }
  }
  if (!validateImport(candidate)) { WebMessage::error(PSTR(S_EJ_PAIRS)); return false; }
  auto storage = Supla::Storage::ConfigInstance();
  if (!storage) { WebMessage::error(PSTR(S_EJ_STORAGE)); return false; }
  const bool saved = commitImport(candidate);
  if (!saved) { WebMessage::error(PSTR(S_EJ_SAVE)); return false; }
#ifdef SUPLA_ADC
  if (previous) {
    Adc::clear();
    if (!Adc::importJson(json, true) || !Adc::syncAndSave()) {
      WebMessage::error(PSTR(S_EJ_ADC_SAVE)); return false;
    }
  }
#endif
  if (previous && !storage->setBlob("cfg", reinterpret_cast<const char *>(&config), sizeof(config))) {
    WebMessage::error(PSTR(S_EJ_GPIO_SAVE)); return false;
  }
  if ((mask & 2) && !storage->setDeviceName(name)) {
    WebMessage::error(PSTR(S_EJ_NAME_SAVE)); return false;
  }
  storage->saveWithDelay(1000);
  jsonRestartPending = true;
  WebMessage::success(PSTR(S_EJ_SAVED));
  WebMessage::requireRestart();
  return true;
}

bool isJsonRestartPending() { return jsonRestartPending; }

bool sendJson(Supla::WebSender *sender, bool embedded) {
  if (!deviceCount && !nextOutputChannel && nextInputChannel == EXPANDER_OUTPUT_END) return false;
  if (embedded) sender->send(",\"EXPANDERS\":[");
  else {
  sender->tag("h3").body(flashText(sender, PSTR(S_EJ_CURRENT)));
  Supla::sendFlash(sender, PSTR("<p>" S_EJ_PASTE_HINT "</p>"
      "<textarea rows='8' readonly style='width:100%;font-family:monospace'>{\"EXPANDERS\":["));
  }
  char text[160];
  for (uint8_t i = 0; i < deviceCount; ++i) {
    const auto &device = devices[i];
    snprintf(text, sizeof(text), "%s{\"slot\":%u,\"type\":\"%s\",\"address\":\"0x%02x\",\"bus\":%u,\"pins\":[",
             i ? "," : "", device.slot, deviceName(device.type), device.address, device.bus);
    sender->send(text);
    bool comma = false;
    for (uint8_t j = 0; j < pinCount; ++j) {
      const auto &pin = pins[j];
      if (pin.deviceSlot != device.slot) continue;
      snprintf(text, sizeof(text), "%s{\"pin\":%u,\"function\":\"%s\",\"group\":%u,\"active_level\":\"%s\"",
               comma ? "," : "", pin.pin, functionCode(pin.function), pin.group,
               pin.flags & FLAG_INVERTED ? "LOW" : "HIGH");
      sender->send(text);
      if (pin.function == PIN_RELAY || isPwmFunction(pin.function)) {
        const auto mode = OutputStartup::get(pin.suplaChannel);
        snprintf(text, sizeof(text), ",\"startup\":\"%s\"",
                 mode == OutputStartup::On ? "on" : mode == OutputStartup::Off ? "off" : "restore");
        sender->send(text);
      }
      if (pin.function == PIN_BUTTON) {
        snprintf(text, sizeof(text), ",\"button_type\":\"%s\",\"button_function\":\"%s\",\"config_button\":%s",
                 buttonTypeCodes[(pin.flags & BUTTON_TYPE_MASK) >> BUTTON_TYPE_SHIFT],
                 buttonFunctionCodes[decodeButtonFunction(pin.flags)],
                 pin.flags & BUTTON_CONFIG_FLAG ? "true" : "false");
        sender->send(text);
      }
      sender->send("}");
      comma = true;
    }
    sender->send("]}");
  }
  sender->send("]");
  if (!embedded) Supla::sendFlash(sender, PSTR("}</textarea>"));
  return true;
}

}  // namespace IoExpander
}  // namespace Supla

#endif

namespace DeviceIo {

Supla::Io::IoPin resolveIoPin(int pin, bool activeHigh, int deviceSlot) {
  Supla::Io::Base *io = nullptr;
  bool valid = pin >= 0;
  if (deviceSlot == -1) {
#ifdef ARDUINO_ARCH_ESP32
    valid = valid && GPIO_IS_VALID_OUTPUT_GPIO(pin);
#else
    valid = valid && pin <= 16;
#endif
  } else {
#ifdef SUPLA_IO_EXPANDER
    using namespace Supla::IoExpander;
    const auto *device = deviceSlot >= 0 && deviceSlot < MAX_DEVICES ? findDevice(deviceSlot) : nullptr;
    valid = valid && device && isDeviceTypeEnabled(device->type) &&
            (device->type == DEVICE_PCF8574 || device->type == DEVICE_PCF8575 ||
             device->type == DEVICE_MCP23017 || device->type == DEVICE_PCA9535 ||
             device->type == DEVICE_PCA9685) &&
            pin < (device->type == DEVICE_PCF8574 ? 8 : 16);
    if (valid) {
      io = ioDevices[deviceSlot];
      valid = io != nullptr;
      if (valid) {
        TwoWire *wire = &Wire;
#ifdef SUPLA_SECOND_I2C
        if (device->bus == 1) wire = &Wire1;
#endif
        wire->beginTransmission(device->address);
        valid = wire->endTransmission() == 0;
      }
    }
#else
    valid = false;
#endif
  }
  if (!valid) {
    SUPLA_LOG_ERROR("I/O output unavailable: device %d, pin %d", deviceSlot, pin);
    return {};
  }
  Supla::Io::IoPin output(pin, io);
  output.setActiveHigh(activeHigh);
  output.setMode(OUTPUT);
  return output;
}

}  // namespace DeviceIo
