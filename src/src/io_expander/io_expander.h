// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/io/io_pin.h>
#include "../device/device_types.h"

namespace DeviceIo {
Supla::Io::IoPin resolveIoPin(int pin, bool activeHigh, int device = -1);
}

#ifdef SUPLA_IO_EXPANDER

#include "../network/custom_html_element.h"

#include <stdint.h>
#include <stddef.h>
#include <memory>

class ChannelManager;
#ifdef SUPLA_BUTTON_LOCKS
class ButtonLockSelection;
#endif

namespace Supla {
class ActionHandler;
namespace Control {
class ActionTrigger;
class Button;
class LightingPwmBase;
}
namespace IoExpander {

enum DeviceType : uint8_t {
  DEVICE_NONE = 0,
  DEVICE_PCF8574,
  DEVICE_MCP23017,
  DEVICE_PCA9685,
  DEVICE_PCF8575,
  DEVICE_PCA9535,
};

enum PinFunction : uint8_t {
  PIN_NONE = 0,
  PIN_RELAY,
  PIN_BUTTON,
  PIN_BINARY_SENSOR,
  PIN_ROLLER_SHUTTER_UP,
  PIN_ROLLER_SHUTTER_DOWN,
  PIN_DIMMER,
  PIN_RGB_R,
  PIN_RGB_G,
  PIN_RGB_B,
  PIN_RGBW_R,
  PIN_RGBW_G,
  PIN_RGBW_B,
  PIN_RGBW_W,
  PIN_CCT_WARM,
  PIN_CCT_COLD,
  PIN_HVAC,
};

struct __attribute__((packed)) DeviceConfig {
  uint8_t slot;
  DeviceType type;
  uint8_t address;
  uint8_t bus;
};

struct __attribute__((packed)) PinConfig {
  uint8_t deviceSlot;
  uint8_t pin;
  PinFunction function;
  uint8_t group;
  uint8_t suplaChannel;
  uint8_t flags;
};

constexpr uint8_t FLAG_INVERTED = 0x01;

constexpr uint8_t MAX_DEVICES = 5;
constexpr uint8_t MAX_PINS = 68;

constexpr size_t CONFIG_BUFFER_SIZE = 5 + MAX_DEVICES * sizeof(DeviceConfig) + MAX_PINS * sizeof(PinConfig);
static_assert(sizeof(DeviceConfig) == 4 && sizeof(PinConfig) == 6, "Expander blob record size changed");
static_assert(MAX_DEVICES < 255 && MAX_PINS < 255, "Expander counts must fit uint8_t loops");

void load();
bool importJson(const char *json);
bool sendJson(Supla::WebSender *sender, bool embedded = false);
bool isJsonRestartPending();
const char *configuredDeviceName(uint8_t address, uint8_t bus = 0);
#ifdef SUPLA_HVAC
uint8_t hvacCount();
#endif
const PinConfig *getPinConfig(uint8_t index);
unsigned outputNumber(const PinConfig &pin);
bool hasDevices();
#if defined(SUPLA_PCA9685) && defined(SUPLA_RGBW)
bool isPca9685(uint8_t slot);
#ifdef SUPLA_LUA
Supla::Control::LightingPwmBase *getDimmer(const PinConfig &pin);
#endif
#endif
uint8_t firstUnusedChannel(SuplaBase base);
uint8_t *getOutputFlags(uint8_t channel);
bool saveOutputParameters();
void setup();
void connectButtons(ChannelManager &manager);
#ifdef SUPLA_BUTTON_LOCKS
Supla::Control::Button *nextGroupButton(uint8_t group, uint8_t &index, const ButtonLockSelection *selection = nullptr);
#endif
#if (defined(SUPLA_OUTPUT_PROTECTION) && defined(SUPLA_OUTPUT_CONDITIONS)) || defined(SUPLA_DISPLAY)
Supla::Control::Button *getButtonByChannelNumber(uint8_t channel);
bool usesConfigHold(Supla::Control::Button *button);
#endif
bool isChannelUsed(uint8_t channel);
Supla::ActionHandler *getRelayByChannelNumber(uint8_t channel);
bool attachButtonToTargets(uint8_t group,
                           uint8_t function,
                           Supla::Control::Button *button,
                           Supla::Control::ActionTrigger *actionTrigger);
uint8_t getButtonFunction(uint8_t channel);
bool setButtonFunction(uint8_t channel, uint8_t function);
bool hasButtons();
void sendButtonParameters(Supla::WebSender *sender);
bool handleButtonParameter(const char *key, const char *value);

class Parameter : public Supla::CustomHtmlElement {
 public:
  Parameter();
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  std::unique_ptr<uint8_t[]> previous;
  uint8_t previousOutputChannel = 0;
  uint8_t previousInputChannel = EXPANDER_OUTPUT_END;
  bool changed = false;
  bool invalid = false;
  const char *invalidReason = nullptr;
};

}  // namespace IoExpander
}  // namespace Supla

#endif
