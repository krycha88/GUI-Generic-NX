// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_config.h"
#include "../device/gpio_board_profiles.h"
#include "tasmota_functions.h"

#include <Arduino.h>
#include <supla/network/web_sender.h>

namespace Supla {
namespace Html {

class TemplateParameter {
 public:
  static int getOrCreateTemplateGroup(int base, int gpioJSON);
  static int getFunctionIndexFromEnum(int id);
  static uint8_t getGPIO(uint8_t gpio);
  static GpioFunction mapTemplateToFunction(int id, uint8_t &flags);
  static int mapFunctionToTemplate(const ChannelConfig &channel);
  static void configureDefaultLadder(int gpio);
  static bool sendTemplateJson(Supla::WebSender *sender);
  static void applyTemplateToChannels(const char *board);
#ifdef SUPLA_IO_EXPANDER
  static bool prepareGpioImport(const uint16_t *values, uint8_t count, const ConfigData &previous);
#endif
  static int convertOldToNew(int oldId);
  static void send(Supla::WebSender *sender);
  static bool handleResponse(const char *key, const char *value);
};

}  // namespace Html
}  // namespace Supla
