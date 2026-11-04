// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "device_types.h"

#ifdef SUPLA_WS2812_STATUS_LED
#include <supla/io.h>
#include <esp32-hal-rgb-led.h>

class Ws2812StatusLedIo : public Supla::Io::Base {
 public:
  void customDigitalWrite(int, uint8_t pin, uint8_t value) override {
    rgbLedWrite(pin, 0, value ? 16 : 0, 0);
  }
};
#endif
