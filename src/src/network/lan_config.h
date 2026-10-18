// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_LAN_W5500
#ifndef SUPLA_LAN_CS
#define SUPLA_LAN_CS 5
#endif
#ifndef SUPLA_LAN_IRQ
#define SUPLA_LAN_IRQ 4
#endif
#ifndef SUPLA_LAN_RST
#define SUPLA_LAN_RST -1
#endif
#ifndef SUPLA_LAN_SCK
#define SUPLA_LAN_SCK 18
#endif
#ifndef SUPLA_LAN_MISO
#define SUPLA_LAN_MISO 19
#endif
#ifndef SUPLA_LAN_MOSI
#define SUPLA_LAN_MOSI 23
#endif
#endif

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
#include "lan_rmii.h"
#endif

namespace Supla {
namespace Html {
static inline const char* lanPinFunction(int gpio) {
  if (gpio < 0) {
    return nullptr;
  }
#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_LAN_W5500)
  if (gpio == SUPLA_LAN_CS) return "LAN W5500 CS";
  if (gpio == SUPLA_LAN_IRQ) return "LAN W5500 IRQ";
  if (gpio == SUPLA_LAN_RST) return "LAN W5500 RST";
  if (gpio == SUPLA_LAN_SCK) return "LAN W5500 SCK";
  if (gpio == SUPLA_LAN_MISO) return "LAN W5500 MISO";
  if (gpio == SUPLA_LAN_MOSI) return "LAN W5500 MOSI";
#elif defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
  return Supla::Lan::pinFunction(gpio);
#endif
  return nullptr;
}
}  // namespace Html
}  // namespace Supla
