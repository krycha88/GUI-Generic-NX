// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "resistor_ladder_input.h"

#include <Arduino.h>

int ResistorLadderInput::customDigitalRead(int, uint8_t) {
  const int adcValue = analogRead(adcPin);
  return abs(adcValue - value) <= tolerance ? LOW : HIGH;
}
