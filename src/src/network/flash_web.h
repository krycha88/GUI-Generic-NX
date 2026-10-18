// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <Arduino.h>
#include <supla/network/web_sender.h>

namespace Supla {
inline void sendFlash(WebSender* sender, const char* text) {
#ifdef ARDUINO_ARCH_ESP8266
  char chunk[64];
  const size_t length = strlen_P(text);
  for (size_t offset = 0; offset < length; offset += sizeof(chunk)) {
    const size_t count = (length - offset < sizeof(chunk)) ? length - offset : sizeof(chunk);
    memcpy_P(chunk, text + offset, count);
    sender->send(chunk, count);
  }
#else
  sender->send(text);
#endif
}
}  // namespace Supla
