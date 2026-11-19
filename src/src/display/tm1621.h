// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_TM1621
#include "../device/device_types.h"

namespace Tm1621 {
bool validAssignment(ChannelType type, int pin);
void begin();
}
#endif
