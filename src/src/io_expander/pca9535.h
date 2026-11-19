// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_PCA9535
#include <Wire.h>
#include <supla/io.h>
#include <supla/log_wrapper.h>

namespace Supla {
namespace Io {
class PCA9535 : public Base {
 public:
  PCA9535(uint8_t address, TwoWire *wire, uint16_t initial = 0xFFFF)
      : address_(address), wire_(wire), state_(initial) {
    sync();
  }
  void customPinMode(int, uint8_t pin, uint8_t mode) override {
    if (pin >= 16) return;
    const uint16_t bit = uint16_t(1) << pin;
    if (mode == OUTPUT) direction_ &= ~bit;
    else if (mode == INPUT || mode == INPUT_PULLUP) direction_ |= bit;
    else return;
    dirty_ = true;
    sync();
  }
  void customDigitalWrite(int, uint8_t pin, uint8_t value) override {
    if (pin >= 16) return;
    const uint16_t bit = uint16_t(1) << pin;
    state_ = value ? state_ | bit : state_ & ~bit;
    dirty_ = true;
    sync();
  }
  int customDigitalRead(int, uint8_t pin) override {
    if (pin >= 16 || !sync()) return HIGH;
    wire_->beginTransmission(address_);
    wire_->write(uint8_t(0x00));
    if (wire_->endTransmission(false) != 0 ||
        wire_->requestFrom(address_, uint8_t(2)) != 2) return HIGH;
    const uint16_t low = wire_->read();
    const uint16_t value = low | (uint16_t(wire_->read()) << 8);
    return (value >> pin) & 1;
  }
 private:
  bool writeRegisters(uint8_t reg, uint16_t value) {
    wire_->beginTransmission(address_);
    wire_->write(reg);
    wire_->write(uint8_t(value));
    wire_->write(uint8_t(value >> 8));
    return wire_->endTransmission() == 0;
  }
  bool sync() {
    if (!dirty_) return true;
    if (!initialized_) {
      if (!writeRegisters(0x06, 0xFFFF) || !writeRegisters(0x04, 0)) {
        SUPLA_LOG_ERROR("PCA9535 at 0x%02x initialization failed", address_);
        return false;
      }
      initialized_ = true;
    }
    // Load the output latch before enabling outputs to avoid relay pulses.
    if (!writeRegisters(0x02, state_) || !writeRegisters(0x06, direction_)) {
      SUPLA_LOG_ERROR("PCA9535 at 0x%02x write failed", address_);
      return false;
    }
    dirty_ = false;
    return true;
  }
  uint8_t address_;
  TwoWire *wire_;
  uint16_t state_;
  uint16_t direction_ = 0xFFFF;
  bool initialized_ = false;
  bool dirty_ = true;
};
}  // namespace Io
}  // namespace Supla
#endif
