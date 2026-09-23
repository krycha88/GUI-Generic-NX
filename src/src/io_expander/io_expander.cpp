#include "io_expander.h"

#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)

#include "../html/web_message.h"
#include "../device/device_config.h"
#include "../device/channel_manager.h"
#include "../device/storage.h"

#include <SuplaDevice.h>
#include <supla/actions.h>
#include <supla/control/action_trigger.h>
#include <supla/control/button.h>
#include <supla/control/relay.h>
#if defined(SUPLA_PCA9685) && (defined(SUPLA_RGBW) || defined(SUPLA_CCT))
#include <supla/control/group_button_control_rgbw.h>
#endif
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
#include <supla/control/dimmer_leds.h>
#include <supla/control/rgb_leds.h>
#include <supla/control/rgbw_leds.h>
#endif
#if defined(SUPLA_PCA9685) && defined(SUPLA_CCT)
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
constexpr uint8_t FLAG_INVERTED = 0x01;
constexpr uint8_t BUTTON_TYPE_MASK = 0x06;
constexpr uint8_t BUTTON_TYPE_SHIFT = 1;
constexpr uint8_t BUTTON_FUNCTION_MASK = 0x38;
constexpr uint8_t BUTTON_FUNCTION_SHIFT = 3;

DeviceConfig devices[MAX_DEVICES] = {};
PinConfig pins[MAX_PINS] = {};
uint8_t deviceCount = 0;
uint8_t pinCount = 0;
Supla::Io::Base *ioDevices[MAX_DEVICES] = {};
Supla::Control::Relay *relayByGroup[33] = {};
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
#if defined(SUPLA_PCA9685) && (defined(SUPLA_RGBW) || defined(SUPLA_CCT))
Supla::Control::LightingPwmBase *lightingByGroup[33] = {};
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
  if (function == PIN_RELAY) return "Relay";
  if (function == PIN_BUTTON) return "Button";
  if (function == PIN_BINARY_SENSOR) return "Binary sensor";
#ifdef SUPLA_ROLLERSHUTTER
  if (function == PIN_ROLLER_SHUTTER_UP) return "Roller shutter motor UP";
  if (function == PIN_ROLLER_SHUTTER_DOWN) return "Roller shutter motor DOWN";
#endif
#ifdef SUPLA_RGBW
  if (function == PIN_DIMMER) return "Dimmer";
  if (function == PIN_RGB_R) return "RGB Red";
  if (function == PIN_RGB_G) return "RGB Green";
  if (function == PIN_RGB_B) return "RGB Blue";
  if (function == PIN_RGBW_R) return "RGBW Red";
  if (function == PIN_RGBW_G) return "RGBW Green";
  if (function == PIN_RGBW_B) return "RGBW Blue";
  if (function == PIN_RGBW_W) return "RGBW White";
#endif
#ifdef SUPLA_CCT
  if (function == PIN_CCT_WARM) return "CCT Warm";
  if (function == PIN_CCT_COLD) return "CCT Cold";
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

bool isRgbwFunction(PinFunction function) {
  return function >= PIN_RGBW_R && function <= PIN_RGBW_W;
}

bool isCctFunction(PinFunction function) {
  return function == PIN_CCT_WARM || function == PIN_CCT_COLD;
}

bool isPwmFunction(PinFunction function) {
  return function == PIN_DIMMER || isRgbFunction(function) ||
         isRgbwFunction(function) || isCctFunction(function);
}

uint8_t pwmGroupType(PinFunction function) {
  if (function == PIN_DIMMER) return 1;
  if (isRgbFunction(function)) return 2;
  if (isRgbwFunction(function)) return 3;
  if (isCctFunction(function)) return 4;
  return 0;
}

SuplaBase baseForFunction(PinFunction function) {
  if (function == PIN_RELAY) return BASE_RELAY;
  if (function == PIN_BUTTON) return BASE_BUTTON;
  if (function == PIN_BINARY_SENSOR) return BASE_BINARY_SENSOR;
#ifdef SUPLA_ROLLERSHUTTER
  if (isRollerFunction(function)) return BASE_ROLLER_SHUTTER;
#endif
#ifdef SUPLA_RGBW
  if (function == PIN_DIMMER) return BASE_DIMMER;
  if (isRgbFunction(function)) return BASE_RGB;
  if (isRgbwFunction(function)) return BASE_RGBW;
#endif
#ifdef SUPLA_CCT
  if (isCctFunction(function)) return BASE_CCT;
#endif
  return BASE_NONE;
}

bool isFunctionEnabled(PinFunction function) {
  if (function >= PIN_RELAY && function <= PIN_BINARY_SENSOR) return true;
#ifdef SUPLA_ROLLERSHUTTER
  if (isRollerFunction(function)) return true;
#endif
#ifdef SUPLA_RGBW
  if (function == PIN_DIMMER || isRgbFunction(function) ||
      isRgbwFunction(function)) return true;
#endif
#ifdef SUPLA_CCT
  if (isCctFunction(function)) return true;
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
  for (uint8_t i = 0; i < deviceCount; ++i) {
    if (!isDeviceTypeEnabled(devices[i].type) || devices[i].slot >= MAX_DEVICES ||
        !isAddressAllowed(devices[i].type, devices[i].address)) return false;
    for (uint8_t j = i + 1; j < deviceCount; ++j)
      if (devices[i].address == devices[j].address) return false;
  }
  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto *device = findDevice(pins[i].deviceSlot);
    if (!device || !isFunctionAllowed(device->type, pins[i].function) ||
        pins[i].pin >= (device->type == DEVICE_PCF8574 ? 8 : 16)) return false;
    for (uint8_t j = i + 1; j < pinCount; ++j) {
      if (pins[i].suplaChannel != pins[j].suplaChannel) continue;
      const bool rollerPair = pins[i].group &&
          pins[i].group == pins[j].group &&
          isRollerFunction(pins[i].function) &&
          isRollerFunction(pins[j].function) &&
          pins[i].function != pins[j].function;
      const bool pwmGroup = pins[i].group &&
          pins[i].group == pins[j].group &&
          pwmGroupType(pins[i].function) &&
          pwmGroupType(pins[j].function);
      if (!rollerPair && !pwmGroup) return false;
    }
    if (pins[i].suplaChannel >= SUPLA_CHANNELMAXCOUNT) return false;
    for (uint8_t j = 0; j < config.channelCount; ++j)
      if (config.channels[j].type != CHANNEL_NONE &&
          pins[i].suplaChannel == config.channels[j].suplaChannelNumber) return false;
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
    uint8_t typeMask = 0;
    uint8_t counts[10] = {};
    PinConfig *first = nullptr;
    for (uint8_t i = 0; i < pinCount; ++i) {
      if (pins[i].group != group || !isPwmFunction(pins[i].function)) continue;
      const uint8_t currentType = pwmGroupType(pins[i].function);
      typeMask |= 1 << (currentType - 1);
      const uint8_t index = pins[i].function - PIN_DIMMER;
      if (index >= sizeof(counts) || ++counts[index] != 1) return false;
      if (!first) first = &pins[i];
    }
    if (!typeMask) continue;
    bool complete = typeMask == 0x01 && counts[0] == 1;
    if (typeMask == 0x02)
      complete = counts[1] == 1 && counts[2] == 1 && counts[3] == 1;
    if (typeMask == 0x04)
      complete = counts[4] == 1 && counts[5] == 1 &&
                 counts[6] == 1 && counts[7] == 1;
    if (typeMask == 0x08)
      complete = counts[8] == 1 && counts[9] == 1;
    if (typeMask == 0x0A)
      complete = counts[1] == 1 && counts[2] == 1 &&
                 counts[3] == 1 && counts[8] == 1 && counts[9] == 1;
    if (!complete) return false;
    for (uint8_t i = 0; i < pinCount; ++i)
      if (pins[i].group == group && isPwmFunction(pins[i].function))
        pins[i].suplaChannel = first->suplaChannel;
  }
#endif
  return true;
}

}  // namespace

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
}

bool isChannelUsed(uint8_t channel) {
  for (uint8_t i = 0; i < pinCount; ++i)
    if (pins[i].function != PIN_NONE && pins[i].suplaChannel == channel) return true;
  return false;
}

void setup() {
  for (uint8_t i = 0; i < deviceCount; ++i) {
    const auto &device = devices[i];
    if (device.slot >= MAX_DEVICES) continue;
#ifdef SUPLA_PCF8574
    if (device.type == DEVICE_PCF8574)
      ioDevices[device.slot] = new Supla::Io::PCF8574(device.address);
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
    if (!up || !down || up->deviceSlot >= MAX_DEVICES ||
        down->deviceSlot >= MAX_DEVICES) continue;
    auto *upIo = ioDevices[up->deviceSlot];
    auto *downIo = ioDevices[down->deviceSlot];
    if (!upIo || !downIo) continue;
    Supla::Io::IoPin upPin(up->pin, upIo);
    Supla::Io::IoPin downPin(down->pin, downIo);
    upPin.setActiveHigh(!(up->flags & FLAG_INVERTED));
    downPin.setActiveHigh(!(down->flags & FLAG_INVERTED));
    auto *roller = new Supla::Control::RollerShutter(upPin, downPin, true);
    roller->getChannel()->setChannelNumber(up->suplaChannel);
    rollerByGroup[group] = roller;
  }
#endif

#if defined(SUPLA_PCA9685) && (defined(SUPLA_RGBW) || defined(SUPLA_CCT))
  for (uint8_t group = 1; group <= 32; ++group) {
    Supla::Control::LightingPwmBase *lighting = nullptr;
    const PinConfig *channelConfig = nullptr;
#ifdef SUPLA_CCT
    const auto *warm = findGroupedPin(group, PIN_CCT_WARM);
#endif
#ifdef SUPLA_RGBW
    const auto *dimmer = findGroupedPin(group, PIN_DIMMER);
    const auto *rgbR = findGroupedPin(group, PIN_RGB_R);
    const auto *rgbwR = findGroupedPin(group, PIN_RGBW_R);
    if (dimmer) {
      lighting = new Supla::Control::DimmerLeds(makeIoPin(dimmer));
      channelConfig = dimmer;
    }
#ifdef SUPLA_CCT
    else if (rgbR && warm) {
      lighting = new Supla::Control::LightingPwmLeds(
          nullptr, makeIoPin(rgbR),
          makeIoPin(findGroupedPin(group, PIN_RGB_G)),
          makeIoPin(findGroupedPin(group, PIN_RGB_B)), makeIoPin(warm),
          makeIoPin(findGroupedPin(group, PIN_CCT_COLD)));
      channelConfig = rgbR;
    }
#endif
    else if (rgbR) {
      lighting = new Supla::Control::RGBLeds(
          makeIoPin(rgbR), makeIoPin(findGroupedPin(group, PIN_RGB_G)),
          makeIoPin(findGroupedPin(group, PIN_RGB_B)));
      channelConfig = rgbR;
    } else if (rgbwR) {
      lighting = new Supla::Control::RGBWLeds(
          makeIoPin(rgbwR), makeIoPin(findGroupedPin(group, PIN_RGBW_G)),
          makeIoPin(findGroupedPin(group, PIN_RGBW_B)),
          makeIoPin(findGroupedPin(group, PIN_RGBW_W)));
      channelConfig = rgbwR;
    }
#endif
#ifdef SUPLA_CCT
    if (!lighting && warm) {
      lighting = new Supla::Control::LightingPwmLeds(
          nullptr, makeIoPin(warm),
          makeIoPin(findGroupedPin(group, PIN_CCT_COLD)));
      channelConfig = warm;
    }
#endif
    if (lighting && channelConfig) {
      lighting->setStep(1);
      lighting->getChannel()->setChannelNumber(channelConfig->suplaChannel);
      lightingByGroup[group] = lighting;
      const bool hasRgb = findGroupedPin(group, PIN_RGB_R);
      const bool hasRgbw = findGroupedPin(group, PIN_RGBW_R);
      const bool hasCct = findGroupedPin(group, PIN_CCT_WARM);
      lightingControlByGroup[group] = hasRgbw || (hasRgb && hasCct)
          ? Supla::Control::LightingPwmBase::BUTTON_FOR_RGBW
          : hasRgb ? Supla::Control::LightingPwmBase::BUTTON_FOR_RGB
                   : Supla::Control::LightingPwmBase::BUTTON_FOR_W;
    }
  }
#endif

  for (uint8_t i = 0; i < pinCount; ++i) {
    const auto &pin = pins[i];
    auto *io = pin.deviceSlot < MAX_DEVICES ? ioDevices[pin.deviceSlot] : nullptr;
    if (!io || pin.function != PIN_RELAY) continue;
    auto *relay = new Supla::Control::Relay(io, pin.pin, !(pin.flags & FLAG_INVERTED));
    relay->keepTurnOnDuration();
    relay->setDefaultStateRestore();
    relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
    relay->getChannel()->setChannelNumber(pin.suplaChannel);
    if (pin.group && pin.group < 33) relayByGroup[pin.group] = relay;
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
  if (relayByGroup[group]) {
    button->addAction(Supla::TOGGLE, relayByGroup[group], Supla::ON_CLICK_1);
    actionTrigger->setRelatedChannel(relayByGroup[group]);
    attached = true;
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
#if defined(SUPLA_PCA9685) && (defined(SUPLA_RGBW) || defined(SUPLA_CCT))
  if (lightingByGroup[group]) {
    auto *control = new Supla::Control::GroupButtonControlRgbw;
    control->addToGroup(lightingByGroup[group]);
    control->setButtonControlType(0, lightingControlByGroup[group]);
    control->attach(button);
    actionTrigger->setRelatedChannel(lightingByGroup[group]);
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
    char key[20], label[48];
    snprintf(label, sizeof(label), "%s 0x%02X P%u", deviceName(device->type),
             device->address, pin.pin);
    sender->tag("h4").body(label);
    snprintf(key, sizeof(key), "xb%u_%u_t", pin.deviceSlot, pin.pin);
    sender->labeledField(key, "Type", [&]() {
      sender->selectInput(key, key, [&]() {
        const uint8_t selected =
            (pin.flags & BUTTON_TYPE_MASK) >> BUTTON_TYPE_SHIFT;
        sender->selectOption(0, "Monostable", selected == 0);
        sender->selectOption(1, "Bistable", selected == 1);
        sender->selectOption(2, "Motion sensor", selected == 2);
      });
    });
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
    });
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

void saveButtonParameters() {
  if (buttonParametersChanged) save();
  buttonParametersChanged = false;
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
      sender->tag("h4").body(label);
      snprintf(key, sizeof(key), "ep%u_%u_f", slot, pin);
      sender->labeledField(key, "Function", [&]() {
        sender->selectInput(key, key, [&]() {
          sender->selectOption(PIN_NONE, functionName(PIN_NONE), !pinCfg);
          for (uint8_t f = PIN_RELAY; f <= PIN_CCT_COLD; ++f) {
            const auto function = static_cast<PinFunction>(f);
            if (isFunctionAllowed(device->type, function))
              sender->selectOption(f, functionName(function),
                                   pinCfg && pinCfg->function == f);
          }
        });
      });
      snprintf(key, sizeof(key), "ep%u_%u_g", slot, pin);
      sender->labeledField(key, "Device group", [&]() {
        sender->selectInput(key, key, [&]() {
          sender->selectOption(0, "None", !pinCfg || !pinCfg->group);
          char groupLabel[12];
          for (uint8_t group = 1; group <= 32; ++group) {
            snprintf(groupLabel, sizeof(groupLabel), "Group %u", group);
            sender->selectOption(group, groupLabel,
                                 pinCfg && pinCfg->group == group);
          }
        });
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
      const uint8_t channel = findLowestFreeSuplaChannel(baseForFunction(function));
      if (function != PIN_NONE && channel == 0xFF) {
        invalid = true;
      } else {
        cfg->function = function;
        cfg->suplaChannel = channel;
      }
    }
  }
  else if (field == 'g') cfg->group = atoi(value);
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
  if (changed && (invalid || !prepareRollerShutters() ||
                  !preparePwmGroups() || !validate())) {
    WebMessage::error("Invalid expander configuration");
  } else if (changed && save()) {
    WebMessage::success("Expander configuration saved. Rebooting...", true, "/expanders");
    SuplaDevice.scheduleSoftRestart(5000);
  } else if (changed) {
    WebMessage::error("Expander configuration save failed");
  }
  changed = false;
  invalid = false;
}

}  // namespace IoExpander
}  // namespace Supla

#endif
