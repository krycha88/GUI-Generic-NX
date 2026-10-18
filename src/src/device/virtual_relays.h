// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_VIRTUAL_RELAY
#include <stdint.h>
namespace Supla { class WebSender; }
class VirtualRelays {
 public:
  static void load();
  static void initialize();
  static bool isChannelUsed(uint8_t channel);
  static void send(Supla::WebSender *sender);
  static bool handle(const char *key, const char *value);
  static void save();
};
#endif
