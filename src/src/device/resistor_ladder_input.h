// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/io.h>

class ResistorLadderInput : public Supla::Io::Base {
 public:
  ResistorLadderInput(int adcPin, uint16_t value, uint16_t tolerance)
      : adcPin(adcPin), value(value), tolerance(tolerance) {}

  void customPinMode(int, uint8_t, uint8_t) override {}
  int customDigitalRead(int, uint8_t) override;

 private:
  int adcPin;
  uint16_t value;
  uint16_t tolerance;
};
