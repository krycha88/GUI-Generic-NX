// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_PCF8575
#include <Wire.h>
#include <supla/io.h>
#include <supla/log_wrapper.h>

namespace Supla {
namespace Io {
class PCF8575 : public Base {
 public:
  PCF8575(uint8_t address, TwoWire *wire, uint16_t initial = 0xFFFF)
      : address_(address), wire_(wire), state_(initial) {
    if (!writeState(initial)) SUPLA_LOG_ERROR("PCF8575 at 0x%02x unavailable", address_);
  }
  void customPinMode(int, uint8_t pin, uint8_t mode) override {
    if (pin < 16 && (mode == INPUT || mode == INPUT_PULLUP))
      customDigitalWrite(0, pin, HIGH);
  }
  void customDigitalWrite(int, uint8_t pin, uint8_t value) override {
    if (pin >= 16) return;
    const uint16_t bit = uint16_t(1) << pin;
    const uint16_t next = value ? state_ | bit : state_ & ~bit;
    if (writeState(next)) state_ = next;
  }
  int customDigitalRead(int, uint8_t pin) override {
    if (pin >= 16 || wire_->requestFrom(address_, uint8_t(2)) != 2) return HIGH;
    const uint16_t low = wire_->read();
    const uint16_t value = low | (uint16_t(wire_->read()) << 8);
    return (value >> pin) & 1;
  }
 private:
  bool writeState(uint16_t value) {
    wire_->beginTransmission(address_);
    wire_->write(uint8_t(value));
    wire_->write(uint8_t(value >> 8));
    return wire_->endTransmission() == 0;
  }
  uint8_t address_;
  TwoWire *wire_;
  uint16_t state_;
};
}  // namespace Io
}  // namespace Supla
#endif
