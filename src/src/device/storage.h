// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>
#include "device_types.h"
#ifdef SUPLA_BUTTON_LOCKS
#include <supla-common/proto.h>
#endif

bool loadChannels();
bool saveChannels();
void cleanupChannelsAndI2C();
int32_t cfgGetInt32(const char *key, int32_t def = 0, int32_t minVal = 0, int32_t maxVal = 0);
uint32_t cfgGetUInt32(const char *key, uint32_t def = 0, uint32_t minVal = 0, uint32_t maxVal = 0);
void cfgGetString(const char *key, char *value, size_t maxSize, const char *def = "");
uint32_t cfgGetStringAsUInt32(const char *key, uint32_t def = 0);
bool cfgSetUInt32(const char *key, uint32_t value, uint32_t minVal, uint32_t maxVal, uint32_t &varRef);
bool cfgSetInt32(const char *key, int32_t value, int32_t minVal, int32_t maxVal, int32_t &varRef);

#if defined(SUPLA_BUTTON) && defined(SUPLA_RELAY)
#define SUPLA_STAIRCASE_BUTTON
#endif

enum ButtonFunction : uint8_t {
  BUTTON_FUNCTION_LEGACY,
  BUTTON_FUNCTION_HVAC_MINUS,
  BUTTON_FUNCTION_HVAC_PLUS,
  BUTTON_FUNCTION_HVAC_MODE,
  BUTTON_FUNCTION_ROLLER_UP,
  BUTTON_FUNCTION_ROLLER_DOWN,
  BUTTON_FUNCTION_PANEL_MINUS = 6,
  BUTTON_FUNCTION_PANEL_PLUS,
  BUTTON_FUNCTION_PANEL_OK,
#ifdef SUPLA_STAIRCASE_BUTTON
  BUTTON_FUNCTION_STAIRCASE = 9,
#endif
};

constexpr uint8_t BUTTON_CONFIG_DISABLED = 0x80;
constexpr uint8_t BUTTON_TYPE_MASK = 0x03;
constexpr uint8_t BUTTON_FUNCTION_SHIFT = 2;
constexpr uint8_t BUTTON_FUNCTION_MASK = 0x3C;

#ifdef SUPLA_BUTTON_LOCKS
class ButtonLockSelection {
 public:
  bool load();
  bool contains(uint8_t channel) const;
  void set(uint8_t channel, bool selected);
  bool save() const;

 private:
  uint8_t mask[(SUPLA_CHANNELMAXCOUNT + 7) / 8] = {};
};
#endif

#ifdef ESP8266
#define MAX_LADDER_BUTTONS 3
#define MAX_LADDER_INPUTS 1
#else
#define MAX_LADDER_BUTTONS 14
#define MAX_LADDER_INPUTS 4
#endif

struct __attribute__((packed)) LadderButtonConfig {
  uint16_t targetValue;
  uint16_t tolerance;
  uint8_t type;
  uint8_t function;
  uint8_t group;
};

ButtonFunction getButtonFunction(int gpio);
bool setButtonFunction(int gpio, uint8_t function);
uint8_t getButtonFunctionByChannel(uint8_t channel);
bool setButtonFunctionByChannel(uint8_t channel, uint8_t function);
bool isButtonFunctionValid(int32_t value);
uint8_t getLadderButtonCount(int gpio);
LadderButtonConfig getLadderButtonConfig(int gpio, uint8_t button);
bool setLadderButtonCount(int gpio, uint8_t count);
bool setLadderButtonConfig(int gpio, uint8_t button, const LadderButtonConfig &buttonConfig);
