// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/web_sender.h>

namespace OutputStartup {
enum Mode : uint8_t { Restore, Off, On };
Mode get(uint8_t channel);
bool hasOutputs();
void send(Supla::WebSender *sender);
void send(Supla::WebSender *sender, uint8_t channel);
bool handle(const char *key, const char *value);

template <typename Output>
void configure(uint8_t channel, Output *output) {
  switch (get(channel)) {
    case Off: output->setDefaultStateOff(); break;
    case On: output->setDefaultStateOn(); break;
    case Restore: output->setDefaultStateRestore(); break;
  }
}
}  // namespace OutputStartup

