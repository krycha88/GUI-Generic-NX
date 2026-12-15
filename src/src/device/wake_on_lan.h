// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_WAKE_ON_LAN
#include <stdint.h>

namespace Supla { class HtmlElement; }

namespace WakeOnLan {
Supla::HtmlElement* settingsElement();
void load();
void initialize();
bool isChannelUsed(uint8_t channel);
}
#endif
