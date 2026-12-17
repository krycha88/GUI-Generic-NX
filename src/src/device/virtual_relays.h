// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_VIRTUAL_RELAY
#include <stdint.h>
namespace Supla { class WebSender; }
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
#define SUPLA_LUA_VIRTUAL_RELAYS
namespace Supla { class ActionHandler; }
#endif
#ifdef SUPLA_BUTTON
namespace Supla { namespace Control { class Button; class ActionTrigger; } }
#endif
class VirtualRelays {
 public:
  static void load();
  static void initialize();
#ifdef SUPLA_LUA_VIRTUAL_RELAYS
  static Supla::ActionHandler *findRelayActionHandler(uint8_t channel);
#endif
#ifdef SUPLA_BUTTON
  static void attachButton(uint8_t group, Supla::Control::Button *button,
                           Supla::Control::ActionTrigger *actionTrigger);
#endif
  static bool isChannelUsed(uint8_t channel);
  static void send(Supla::WebSender *sender);
  static bool handle(const char *key, const char *value);
  static void save();
};
#endif
