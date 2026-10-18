// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_OUTPUT_PROTECTION

#include <stdint.h>
#include <supla/action_handler.h>

namespace Supla { class WebSender; }

namespace OutputProtection {
struct Target {
  uint8_t channel;
  Supla::ActionHandler *output;
};

namespace Basic {
#ifdef SUPLA_VIRTUAL_RELAY
bool reserveOutputs(uint8_t additional);
#endif
void load();
void bind();
void registerOutput(uint8_t channel, Supla::ActionHandler *output);
bool hasOutputs();
void send(Supla::WebSender *sender);
bool handle(const char *key, const char *value);
bool save();
Target *findTarget(uint8_t channel);
#ifdef SUPLA_OUTPUT_CONDITIONS
Target *&targetsRef();
uint8_t &targetCountRef();
#endif
}  // namespace Basic

void load();
void bind();
void registerOutput(uint8_t channel, Supla::ActionHandler *output);
bool hasOutputs();
void send(Supla::WebSender *sender);
bool handle(const char *key, const char *value);
bool save();
}  // namespace OutputProtection

#endif
