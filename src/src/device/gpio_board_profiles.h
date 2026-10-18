// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <Arduino.h>

typedef struct {
  uint8_t gpio;
  const char *gpioStr;
  const char *label;
} GpioInfo;

// Returned string pointers refer to Flash; use Supla::sendFlash to render them.
GpioInfo getGpioInfo(size_t index);
extern const size_t gpioListSize;