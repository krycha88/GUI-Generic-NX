#include "io_expander.h"
#include <Arduino.h>
#include <supla/log_wrapper.h>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif

#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)

#include "../html/web_message.h"
#include "../html/gpio_parameter.h"
#include "../device/device_config.h"
#include "../device/channel_manager.h"
#include "../device/storage.h"
#include "../device/output_startup.h"
#ifdef SUPLA_OUTPUT_PROTECTION
#include "../device/output_protection.h"
#endif

#include <SuplaDevice.h>
#include <Wire.h>
#include <supla/actions.h>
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

constexpr char kConfigKey[] = "ioExpanders";
constexpr uint8_t kConfigVersion = 1;
constexpr uint8_t BUTTON_TYPE_MASK = 0x06;
constexpr uint8_t BUTTON_TYPE_SHIFT = 1;
constexpr uint8_t BUTTON_FUNCTION_MASK = 0x38;
constexpr uint8_t BUTTON_FUNCTION_SHIFT = 3;
static_assert((CHANNEL_STARTUP_MASK &
               (FLAG_INVERTED | BUTTON_TYPE_MASK | BUTTON_FUNCTION_MASK)) == 0,
              "Startup bits overlap expander flags");

DeviceConfig devices[MAX_DEVICES] = {};
PinConfig pins[MAX_PINS] = {};
uint8_t deviceCount = 0;
uint8_t pinCount = 0;
Supla::Io::Base *ioDevices[MAX_DEVICES] = {};
struct ExpanderRelay {
  uint8_t group;
  Supla::Control::Relay *relay;
};
ExpanderRelay expanderRelays[MAX_PINS] = {};
uint8_t expanderRelayCount = 0;
#ifdef SUPLA_ROLLERSHUTTER
Supla::Control::RollerShutter *rollerByGroup[33] = {};
#endif
struct ExpanderButton {
  uint8_t group;
  uint8_t function;
  Supla::Control::Button *button;
  Supla::Control::ActionTrigger *actionTrigger;
};
ExpanderButton expanderButtons[MAX_PINS] = {};
uint8_t expanderButtonCount = 0;
bool buttonParametersChanged = false;
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
Supla::Control::LightingPwmBase *lightingByGroup[33][1] = {};
uint8_t lightingCountByGroup[33] = {};
Supla::Control::LightingPwmBase::ButtonControlType lightingControlByGroup[33] = {};
#endif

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

const PinConfig *findGroupedPin(uint8_t group, PinFunction function) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].group == group && pins[i].function == function) return &pins[i];
  return nullptr;
}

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

bool save() {
  uint8_t data[3 + MAX_DEVICES * sizeof(DeviceConfig) + MAX_PINS * sizeof(PinConfig)] = {
      kConfigVersion, deviceCount, pinCount};
  size_t offset = 3;
  memcpy(data + offset, devices, deviceCount * sizeof(DeviceConfig));
  offset += deviceCount * sizeof(DeviceConfig);
  memcpy(data + offset, pins, pinCount * sizeof(PinConfig));
  offset += pinCount * sizeof(PinConfig);
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !cfg->setBlob(kConfigKey, reinterpret_cast<const char *>(data), offset))
    return false;
  cfg->saveWithDelay(1000);
  return true;
}

const char *deviceName(DeviceType type) {
  if (type == DEVICE_PCF8574) return "PCF8574";
  if (type == DEVICE_MCP23017) return "MCP23017";
  if (type == DEVICE_PCA9685) return "PCA9685";
  return "None";
}

const char *functionName(PinFunction function) {
#ifdef SUPLA_HVAC
  if (function == PIN_HVAC) return "HVAC thermostat output";
#endif
  if (function == PIN_RELAY) return "Relay";
  if (function == PIN_BUTTON) return "Button";
  if (function == PIN_BINARY_SENSOR) return "Binary sensor";
#ifdef SUPLA_ROLLERSHUTTER
  if (function == PIN_ROLLER_SHUTTER_UP) return "Roller shutter motor UP";
  if (function == PIN_ROLLER_SHUTTER_DOWN) return "Roller shutter motor DOWN";
#endif
#ifdef SUPLA_RGBW
  if (function == PIN_RGB_R) return "Red";
  if (function == PIN_RGB_G) return "Green";
  if (function == PIN_RGB_B) return "Blue";
  if (function == PIN_CCT_WARM) return "Warm white";
  if (function == PIN_CCT_COLD) return "Cold white";
#endif
  return "None";
}

bool isRollerFunction(PinFunction function) {
  return function == PIN_ROLLER_SHUTTER_UP ||
         function == PIN_ROLLER_SHUTTER_DOWN;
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
  return device == DEVICE_PCA9685 ? isPwmFunction(function)
                                  : !isPwmFunction(function);
}

bool isDeviceTypeEnabled(DeviceType type) {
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
  if (type == DEVICE_MCP23017) return address >= 0x20 && address <= 0x27;
  if (type == DEVICE_PCF8574)
    return (address >= 0x20 && address <= 0x27) ||
           (address >= 0x38 && address <= 0x3F);
  if (type == DEVICE_PCA9685)
    return address >= 0x40 && address <= 0x7F && address != 0x70;
  return false;
}

bool validate() {
#if defined(SUPLA_HVAC) && (defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017))
  uint8_t totalHvacs = hvacCount();
  for (uint8_t i = 0; i < config.channelCount; ++i)
    if (channelBase(config.channels[i].type) == CHANNEL_HVAC) ++totalHvacs;
  if (totalHvacs > MAX_HVAC_CHANNELS) return false;
#endif
  for (uint8_t i = 0; i < deviceCount; ++i) {
    if (!isDeviceTypeEnabled(devices[i].type) || devices[i].slot >= MAX_DEVICES ||
        !isAddressAllowed(devices[i].type, devices[i].address)) return false;
    for (uint8_t j = i + 1; j < deviceCount; ++j)
      if (devices[i].slot == devices[j].slot ||
          devices[i].address == devices[j].address) return false;
  }
  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto *device = findDevice(pins[i].deviceSlot);
    if (!device || pins[i].group > 32 ||
        !isFunctionAllowed(device->type, pins[i].function) ||
        pins[i].pin >= (device->type == DEVICE_PCF8574 ? 8 : 16)) return false;
#if defined(SUPLA_HVAC) && (defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017))
    if (pins[i].function == PIN_HVAC &&
        (pins[i].suplaChannel < BASE_THERMOSTAT ||
         pins[i].suplaChannel >= BASE_ELECTRICITY_METER)) return false;
#endif
    for (uint8_t j = i + 1; j < pinCount; ++j) {
      if (pins[i].deviceSlot == pins[j].deviceSlot &&
          pins[i].pin == pins[j].pin) return false;
      if (pins[i].suplaChannel != pins[j].suplaChannel) continue;
      const bool rollerPair = pins[i].group &&
          pins[i].group == pins[j].group &&
          isRollerFunction(pins[i].function) &&
          isRollerFunction(pins[j].function) &&
          pins[i].function != pins[j].function;
      const bool pwmGroup = pins[i].group &&
          pins[i].group == pins[j].group &&
          isPwmFunction(pins[i].function) &&
          isPwmFunction(pins[j].function);
      if (!rollerPair && !pwmGroup) return false;
    }
    if (pins[i].suplaChannel >= SUPLA_CHANNELMAXCOUNT) return false;
    for (uint8_t j = 0; j < config.channelCount; ++j) {
      if (config.channels[j].type == CHANNEL_NONE) continue;
      if (pins[i].suplaChannel == config.channels[j].suplaChannelNumber)
        return false;
    }
  }
  return true;
}

bool prepareRollerShutters() {
#ifdef SUPLA_ROLLERSHUTTER
  for (uint8_t group = 1; group <= 32; ++group) {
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
  for (uint8_t group = 1; group <= 32; ++group) {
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
    const bool anyRgb = counts[0] || counts[1] || counts[2];
    const bool completeRgb = counts[0] && counts[1] && counts[2];
    const bool hasWarm = counts[3];
    const bool hasCold = counts[4];
    const bool complete = (!anyRgb || completeRgb) &&
                          (!hasCold || hasWarm) &&
                          (completeRgb || hasWarm);
    if (!complete) return false;
    for (uint8_t i = 0; i < pinCount; ++i)
      if (pins[i].group == group && isPwmFunction(pins[i].function))
        pins[i].suplaChannel = first->suplaChannel;
  }
#endif
  return true;
}

uint8_t findChannelForGroup(uint8_t group,
                            PinFunction function,
                            const PinConfig *excluded) {
  const auto base = baseForFunction(function);
  for (uint8_t i = 0; i < pinCount; ++i) {
    if (&pins[i] != excluded && pins[i].group == group &&
        baseForFunction(pins[i].function) == base)
      return pins[i].suplaChannel;
  }
  return findLowestFreeSuplaChannel(base);
}

}  // namespace

#if defined(SUPLA_HVAC) && (defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017))
uint8_t hvacCount() {
  uint8_t count = 0;
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function == PIN_HVAC) ++count;
  return count;
}

#endif

void load() {
  deviceCount = 0;
  pinCount = 0;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  const int size = cfg->getBlobSize(kConfigKey);
  uint8_t data[3 + MAX_DEVICES * sizeof(DeviceConfig) + MAX_PINS * sizeof(PinConfig)] = {};
  if (size < 3 || size > static_cast<int>(sizeof(data)) ||
      !cfg->getBlob(kConfigKey, reinterpret_cast<char *>(data), size) || data[0] != kConfigVersion)
    return;
  const uint8_t loadedDevices = data[1];
  const uint8_t loadedPins = data[2];
  const size_t expected = 3 + loadedDevices * sizeof(DeviceConfig) + loadedPins * sizeof(PinConfig);
  if (loadedDevices > MAX_DEVICES || loadedPins > MAX_PINS || expected != static_cast<size_t>(size)) return;
  deviceCount = loadedDevices;
  pinCount = loadedPins;
  size_t offset = 3;
  memcpy(devices, data + offset, deviceCount * sizeof(DeviceConfig));
  offset += deviceCount * sizeof(DeviceConfig);
  memcpy(pins, data + offset, pinCount * sizeof(PinConfig));
  if (!prepareRollerShutters() || !preparePwmGroups() || !validate()) {
    SUPLA_LOG_ERROR("Invalid I/O expander configuration");
    deviceCount = 0;
    pinCount = 0;
  }
}

bool isChannelUsed(uint8_t channel) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function != PIN_NONE && pins[i].suplaChannel == channel)
      return true;
  return false;
}

const PinConfig *getPinConfig(uint8_t index) {
  return index < pinCount ? &pins[index] : nullptr;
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
  for (uint8_t i = 0; i < deviceCount; ++i) {
    const auto &device = devices[i];
    if (device.slot >= MAX_DEVICES) continue;
#ifdef SUPLA_PCF8574
    if (device.type == DEVICE_PCF8574) {
      uint8_t initial = 0xFF;
      for (uint8_t p = 0; p < pinCount; ++p) {
        const auto &pin = pins[p];
        if (pin.deviceSlot == device.slot && pin.function == PIN_RELAY &&
            !(pin.flags & FLAG_INVERTED)) initial &= ~(1u << pin.pin);
      }
      ioDevices[device.slot] = new Supla::Io::PCF8574(device.address, nullptr, initial);
    }
#endif
#ifdef SUPLA_MCP23017
    if (device.type == DEVICE_MCP23017)
      ioDevices[device.slot] = new Supla::Io::MCP23017(device.address);
#endif
#ifdef SUPLA_PCA9685
    if (device.type == DEVICE_PCA9685) {
      auto *pca = new Supla::Io::PCA9685(device.address);
      pca->setPWMFrequency(1000);
      ioDevices[device.slot] = pca;
    }
#endif
  }

#ifdef SUPLA_ROLLERSHUTTER
  for (uint8_t group = 1; group <= 32; ++group) {
    const PinConfig *up = nullptr;
    const PinConfig *down = nullptr;
    for (uint8_t i = 0; i < pinCount; ++i) {
      if (pins[i].group != group) continue;
      if (pins[i].function == PIN_ROLLER_SHUTTER_UP) up = &pins[i];
      else if (pins[i].function == PIN_ROLLER_SHUTTER_DOWN) down = &pins[i];
    }
    if (!up || !down) continue;
    const auto upPin = DeviceIo::resolveIoPin(up->pin, !(up->flags & FLAG_INVERTED), up->deviceSlot);
    const auto downPin = DeviceIo::resolveIoPin(down->pin, !(down->flags & FLAG_INVERTED), down->deviceSlot);
    if (!upPin.isSet() || !downPin.isSet()) {
      SUPLA_LOG_ERROR("Roller shutter channel %u: output unavailable; disabled", up->suplaChannel);
      continue;
    }
    auto *roller = new Supla::Control::RollerShutter(upPin, downPin, true);
    roller->getChannel()->setChannelNumber(up->suplaChannel);
    rollerByGroup[group] = roller;
  }
#endif

#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
  for (uint8_t group = 1; group <= 32; ++group) {
    Supla::Io::IoPin outputs[5] = {};
    uint8_t outputCount = 0;
    const PinConfig *channelConfig = nullptr;
    const PinFunction functions[] = {
        PIN_RGB_R, PIN_RGB_G, PIN_RGB_B, PIN_CCT_WARM, PIN_CCT_COLD};
    for (const auto function : functions) {
      const auto *pin = findGroupedPin(group, function);
      if (pin) {
        if (!channelConfig) channelConfig = pin;
        outputs[outputCount++] = makeIoPin(pin);
      }
    }
    if (outputCount) {
      auto *lighting = new Supla::Control::LightingPwmLeds(
          nullptr, outputs[0], outputs[1], outputs[2], outputs[3], outputs[4]);
      lighting->setStep(1);
      lighting->getChannel()->setChannelNumber(channelConfig->suplaChannel);
      OutputStartup::configure(channelConfig->suplaChannel, lighting);
#ifdef SUPLA_OUTPUT_PROTECTION
      OutputProtection::registerOutput(channelConfig->suplaChannel, lighting);
#endif
      lightingByGroup[group][0] = lighting;
      lightingCountByGroup[group] = 1;
    }
    lightingControlByGroup[group] =
        Supla::Control::LightingPwmBase::BUTTON_FOR_RGBW;
  }
#endif

  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto &pin = pins[i];
    if (pin.function != PIN_RELAY) continue;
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
    OutputStartup::configure(pin.suplaChannel, relay);
    relay->setPreloadStateOnSoftReset(true);
#ifdef SUPLA_OUTPUT_PROTECTION
    OutputProtection::registerOutput(pin.suplaChannel, relay);
#endif
    if (pin.group && pin.group < 33 && expanderRelayCount < MAX_PINS)
      expanderRelays[expanderRelayCount++] = {pin.group, relay};
  }
  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto &pin = pins[i];
    auto *io = pin.deviceSlot < MAX_DEVICES ? ioDevices[pin.deviceSlot] : nullptr;
    if (!io) continue;
    if (pin.function == PIN_BUTTON) {
      auto *button = new Supla::Control::Button(io, pin.pin, true, !(pin.flags & FLAG_INVERTED));
      button->setButtonType(static_cast<Supla::Control::Button::ButtonType>(
          (pin.flags & BUTTON_TYPE_MASK) >> BUTTON_TYPE_SHIFT));
      button->setHoldTime(400);
      button->setMulticlickTime(350);
      auto *trigger = new Supla::Control::ActionTrigger;
      trigger->getChannel()->setChannelNumber(pin.suplaChannel);
      trigger->attach(button);
      const uint8_t buttonFunction =
          (pin.flags & BUTTON_FUNCTION_MASK) >> BUTTON_FUNCTION_SHIFT;
      attachButtonToTargets(pin.group, buttonFunction,
                            button, trigger);
      if (expanderButtonCount < MAX_PINS)
        expanderButtons[expanderButtonCount++] = {
            pin.group, buttonFunction, button, trigger};
    } else if (pin.function == PIN_BINARY_SENSOR) {
      auto *sensor = new Supla::Sensor::Binary(io, pin.pin, true, pin.flags & FLAG_INVERTED);
      sensor->getChannel()->setChannelNumber(pin.suplaChannel);
    }
  }
}

bool attachButtonToTargets(uint8_t group,
                           uint8_t function,
                           Supla::Control::Button *button,
                           Supla::Control::ActionTrigger *actionTrigger) {
  if (!group || group > 32 || !button || !actionTrigger) return false;
  bool attached = false;
  for (uint8_t i = 0; i < expanderRelayCount; ++i) {
    if (expanderRelays[i].group == group && expanderRelays[i].relay) {
      expanderRelays[i].relay->attach(button);
      actionTrigger->setRelatedChannel(expanderRelays[i].relay);
      attached = true;
    }
  }
#ifdef SUPLA_ROLLERSHUTTER
  if (rollerByGroup[group] && function == BUTTON_FUNCTION_ROLLER_UP) {
    rollerByGroup[group]->attach(button, true, true);
    actionTrigger->setRelatedChannel(rollerByGroup[group]);
    attached = true;
  } else if (rollerByGroup[group] && function == BUTTON_FUNCTION_ROLLER_DOWN) {
    rollerByGroup[group]->attach(button, false, true);
    actionTrigger->setRelatedChannel(rollerByGroup[group]);
    attached = true;
  }
#endif
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
  if (lightingCountByGroup[group]) {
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

void connectButtons(ChannelManager &manager) {
#ifdef SUPLA_BUTTON
  for (uint8_t i = 0; i < expanderButtonCount; ++i)
    manager.attachButtonToTargets(
        expanderButtons[i].group, expanderButtons[i].function,
        expanderButtons[i].button, expanderButtons[i].actionTrigger);
#else
  (void)manager;
#endif
}

#if defined(SUPLA_OUTPUT_PROTECTION) && defined(SUPLA_OUTPUT_CONDITIONS)
Supla::Control::Button *getButtonByChannelNumber(uint8_t channel) {
  for (uint8_t i = 0; i < expanderButtonCount; ++i)
    if (expanderButtons[i].actionTrigger->getChannel()->getChannelNumber() == channel)
      return expanderButtons[i].button;
  return nullptr;
}
#endif

bool hasButtons() {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function == PIN_BUTTON) return true;
  return false;
}

void sendButtonParameters(Supla::WebSender *sender) {
  if (!sender || !hasButtons()) return;
  auto box = sender->tag("div");
  box.attr("class", "box").close();
  sender->tag("h3").body("Expander Button Parameters");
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
    snprintf(key, sizeof(key), "xb%u_%u_t", pin.deviceSlot, pin.pin);
    sender->labeledField(key, "Type", [&]() {
      sender->selectInput(key, key, [&]() {
        const uint8_t selected =
            (pin.flags & BUTTON_TYPE_MASK) >> BUTTON_TYPE_SHIFT;
        sender->selectOption(0, "Monostable", selected == 0);
        sender->selectOption(1, "Bistable", selected == 1);
        sender->selectOption(2, "Motion sensor", selected == 2);
      });
    }, "form-field button-settings-field");
    snprintf(key, sizeof(key), "xb%u_%u_f", pin.deviceSlot, pin.pin);
    sender->labeledField(key, "Function", [&]() {
      sender->selectInput(key, key, [&]() {
        const uint8_t selected =
            (pin.flags & BUTTON_FUNCTION_MASK) >> BUTTON_FUNCTION_SHIFT;
        sender->selectOption(BUTTON_FUNCTION_LEGACY,
                             "Lighting group actions",
                             selected == BUTTON_FUNCTION_LEGACY);
#ifdef SUPLA_ROLLERSHUTTER
        sender->selectOption(BUTTON_FUNCTION_ROLLER_UP,
                             "Roller shutter: Up",
                             selected == BUTTON_FUNCTION_ROLLER_UP);
        sender->selectOption(BUTTON_FUNCTION_ROLLER_DOWN,
                             "Roller shutter: Down",
                             selected == BUTTON_FUNCTION_ROLLER_DOWN);
#endif
      });
    }, "form-field button-settings-field");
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
  const uint8_t input = atoi(value);
  if (field == 't' && input <= 2) {
    config->flags = (config->flags & ~BUTTON_TYPE_MASK) |
                    (input << BUTTON_TYPE_SHIFT);
  } else if (field == 'f' && isButtonFunctionValid(input)) {
    config->flags = (config->flags & ~BUTTON_FUNCTION_MASK) |
                    (input << BUTTON_FUNCTION_SHIFT);
  }
  buttonParametersChanged = true;
  return true;
}

bool saveButtonParameters() {
  if (buttonParametersChanged && !save()) {
    load();
    buttonParametersChanged = false;
    return false;
  }
  buttonParametersChanged = false;
  return true;
}

Parameter::Parameter() : CustomHtmlElement("/expanders", HTML_SECTION_BUTTON_AFTER) {}

void Parameter::send(Supla::WebSender *sender) {
  sender->tag("button").attr("type", "button").attr("onclick", "location.href='/expanders'").body("I/O Expanders");
}

void Parameter::sendCustom(Supla::WebSender *sender) {
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/expanders").close();
  auto devicesBox = sender->tag("div");
  devicesBox.attr("class", "box").close();
  sender->tag("h3").body("Expander devices");
  sender->tag("p").body("Configure I2C SDA and SCL on the GPIO page first.");
  for (uint8_t slot = 0; slot < MAX_DEVICES; ++slot) {
    const auto *device = findDevice(slot);
    char key[16], label[32];
    snprintf(label, sizeof(label), "Expander %u", slot + 1);
    sender->tag("h3").body(label);
    snprintf(key, sizeof(key), "ex%u_type", slot);
    sender->labeledField(key, "Type", [&]() {
      sender->selectInput(key, key, [&]() {
        sender->selectOption(DEVICE_NONE, "None", !device);
#ifdef SUPLA_PCF8574
        sender->selectOption(DEVICE_PCF8574, "PCF8574", device && device->type == DEVICE_PCF8574);
#endif
#ifdef SUPLA_MCP23017
        sender->selectOption(DEVICE_MCP23017, "MCP23017", device && device->type == DEVICE_MCP23017);
#endif
#ifdef SUPLA_PCA9685
        sender->selectOption(DEVICE_PCA9685, "PCA9685", device && device->type == DEVICE_PCA9685);
#endif
      });
    });
    snprintf(key, sizeof(key), "ex%u_addr", slot);
    sender->labeledField(key, "I2C address", [&]() {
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

  for (uint8_t slot = 0; slot < MAX_DEVICES; ++slot) {
    const auto *device = findDevice(slot);
    if (!device) continue;
    auto pinsBox = sender->tag("div");
    pinsBox.attr("class", "box").close();
    char key[16], label[32];
    snprintf(label, sizeof(label), "Expander %u — %s 0x%02X", slot + 1,
             deviceName(device->type), device->address);
    sender->tag("h3").body(label);
    const uint8_t count = device->type == DEVICE_PCF8574 ? 8 : 16;
    for (uint8_t pin = 0; pin < count; ++pin) {
      const auto *pinCfg = findPin(slot, pin);
      snprintf(label, sizeof(label), "%s P%u", deviceName(device->type), pin);
      sender->tag("h4").body([&]() {
#if defined(SUPLA_IO_PARAMETERS) || defined(SUPLA_HVAC)
        char href[48] = {};
        const char *linkTitle = "I/O Parameters";
        if (pinCfg && getOutputFlags(pinCfg->suplaChannel))
          snprintf(href, sizeof(href), "/io-parameters#startup%u", pinCfg->suplaChannel);
#ifdef SUPLA_BUTTON
        else if (pinCfg && pinCfg->function == PIN_BUTTON)
          snprintf(href, sizeof(href), "/io-parameters#expander-%u-%u", slot, pin);
#endif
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
      snprintf(key, sizeof(key), "ep%u_%u_f", slot, pin);
      sender->labeledField(key, "Function", [&]() {
        sender->selectInput(key, key, [&]() {
          sender->selectOption(PIN_NONE, functionName(PIN_NONE), !pinCfg);
          for (uint8_t f = PIN_RELAY; f <= PIN_HVAC; ++f) {
            const auto function = static_cast<PinFunction>(f);
            if (isFunctionAllowed(device->type, function))
              sender->selectOption(f, functionName(function),
                                   pinCfg && pinCfg->function == f);
          }
        });
      });
      snprintf(key, sizeof(key), "ep%u_%u_g", slot, pin);
      sender->labeledField(key, "Device group", [&]() {
        const uint8_t group = pinCfg ? pinCfg->group :
            (device->type == DEVICE_PCA9685 ? 1 : pin + 1);
        sender->numberInput(
            key, {Supla::fixed(0, 0), Supla::fixed(32, 0),
                  Supla::fixed(group, 0), Supla::fixed(1, 0)});
      });
      snprintf(key, sizeof(key), "ep%u_%u_i", slot, pin);
      sender->labeledField(key, "Inverted", [&]() {
        sender->voidTag("input").attr("type", "hidden").attr("name", key).attr("value", 0);
        sender->checkboxInput(key, key, pinCfg && (pinCfg->flags & FLAG_INVERTED), "1");
      });
    }
    pinsBox.end();
  }
  sender->tag("button").attr("type", "submit").body("Save");
  form.end();
}

bool Parameter::handleResponse(const char *key, const char *value) {
  unsigned slot = 0, pin = 0;
  char field = 0;
  if (sscanf(key, "ex%u_%c", &slot, &field) == 2 && slot < MAX_DEVICES) {
    if (field == 't') {
      const auto type = static_cast<DeviceType>(atoi(value));
      if (type == DEVICE_NONE) removeDevice(slot);
      else {
        auto *device = findDevice(slot);
        if (!device && deviceCount < MAX_DEVICES) device = &devices[deviceCount++];
        if (device) { device->slot = slot; device->type = type; if (!device->address) device->address = 0x20 + slot; }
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
  if (!cfg && field == 'f' && atoi(value) != PIN_NONE && pinCount < MAX_PINS) {
    cfg = &pins[pinCount++];
    *cfg = {static_cast<uint8_t>(slot), static_cast<uint8_t>(pin), PIN_NONE, 0, 0, 0};
  }
  if (!cfg) return true;
  if (field == 'f') {
    const auto function = static_cast<PinFunction>(atoi(value));
    if (function != cfg->function) {
      cfg->function = PIN_NONE;
      const bool grouped = isRollerFunction(function) || isPwmFunction(function);
      const uint8_t channel = grouped && !cfg->group ? 0xFF :
          (grouped ? findChannelForGroup(cfg->group, function, cfg) :
                     findLowestFreeSuplaChannel(baseForFunction(function)));
      if (function != PIN_NONE && channel == 0xFF) {
        if (!grouped || cfg->group) invalid = true;
      } else {
        cfg->flags &= ~CHANNEL_STARTUP_MASK;
        cfg->function = function;
        cfg->suplaChannel = channel;
      }
      if (grouped && !cfg->group) cfg->function = function;
    }
  }
  else if (field == 'g') {
    const int group = atoi(value);
    if (group < 0 || group > 32)
      invalid = true;
    else {
      cfg->group = group;
      if (isRollerFunction(cfg->function) || isPwmFunction(cfg->function)) {
        const auto function = cfg->function;
        cfg->function = PIN_NONE;
        const uint8_t channel = group ?
            findChannelForGroup(group, function, cfg) : 0xFF;
        cfg->flags &= ~CHANNEL_STARTUP_MASK;
        cfg->function = function;
        cfg->suplaChannel = channel;
        if (channel == 0xFF && group) invalid = true;
      }
    }
  }
  else if (field == 'i') {
    if (atoi(value)) cfg->flags |= FLAG_INVERTED;
    else cfg->flags &= ~FLAG_INVERTED;
  }
  changed = true;
  return true;
}

void Parameter::onProcessingEnd() {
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
  if (changed) {
    const char *error = nullptr;
    if (invalid)
      error = "Invalid value or no free SUPLA channel";
    else if (!prepareRollerShutters())
      error = "Roller shutter group requires one UP and one DOWN output";
    else if (!preparePwmGroups())
      error = "PWM group requires RGB and/or Warm with optional Cold";
    else if (!validate())
      error = "Address, pin, group, or SUPLA channel is already in use";

    if (error) {
      WebMessage::error(error);
      load();
    } else if (save()) {
      WebMessage::success(
          "Expander configuration saved. Rebooting...", true, "/expanders");
      SuplaDevice.scheduleSoftRestart(5000);
    } else {
      WebMessage::error("Could not save expander configuration");
      load();
    }
  }
  changed = false;
  invalid = false;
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
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
    using namespace Supla::IoExpander;
    const auto *device = deviceSlot >= 0 && deviceSlot < MAX_DEVICES ? findDevice(deviceSlot) : nullptr;
    valid = valid && device && isDeviceTypeEnabled(device->type) &&
            (device->type == DEVICE_PCF8574 || device->type == DEVICE_MCP23017) &&
            pin < (device->type == DEVICE_PCF8574 ? 8 : 16);
    if (valid) {
      io = ioDevices[deviceSlot];
      valid = io != nullptr;
      if (valid) {
        Wire.beginTransmission(device->address);
        valid = Wire.endTransmission() == 0;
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
