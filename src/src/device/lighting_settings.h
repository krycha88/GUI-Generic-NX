// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "device_types.h"

#ifdef SUPLA_RGBW
#include <supla/network/web_sender.h>

namespace Supla {
namespace Control {
class Button;
class LightingPwmBase;
}
}

namespace LightingSettings {
bool available();
void send(Supla::WebSender *sender);
bool handle(const char *key, const char *value);
void save();
void configure(uint8_t channel, Supla::Control::LightingPwmBase *lighting,
               uint8_t outputCount, bool gpio);
void configureButton(Supla::Control::Button *button);
void loadForStartup();
void release();
#ifdef SUPLA_PCA9685
uint16_t frequency(uint8_t slot);
#endif
}
#endif
