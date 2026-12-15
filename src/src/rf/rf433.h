// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "../device/device_types.h"

#ifdef SUPLA_RF433
class ChannelManager;
namespace Supla {
class EspWebServerAuth;
}

namespace Rf433 {
void load();
bool isChannelUsed(uint8_t number);
bool validGpio(ChannelType type, int gpio);
bool validateConfiguration(const ChannelConfig *channels, uint8_t count);
bool configured();
void startSerialConsole();
void begin(ChannelManager &manager, Supla::EspWebServerAuth &server);
void loop();
}
#endif
