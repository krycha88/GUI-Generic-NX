// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>

namespace DirectLinks {
#ifdef ARDUINO_ARCH_ESP8266
constexpr uint8_t SlotCount = 1;
constexpr uint8_t BackupSlotCount = 6;
#else
constexpr uint8_t SlotCount = 10;
constexpr uint8_t BackupSlotCount = SlotCount;
#endif

constexpr uint8_t channelForSlot(uint8_t slot) {
  return slot < 6 ? 122 + slot : 118 + (slot - 6);
}
}  // namespace DirectLinks

#ifdef SUPLA_DIRECT_LINKS
void setupDirectLinks();
#endif
