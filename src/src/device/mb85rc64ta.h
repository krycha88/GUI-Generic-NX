// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <Wire.h>

inline bool isMb85rc64ta(TwoWire &wire, uint8_t address) {
  constexpr uint8_t idAddress = 0x7c;
  wire.beginTransmission(idAddress);
  wire.write(static_cast<uint8_t>(address << 1));
  if (wire.endTransmission(false) != 0 ||
      wire.requestFrom(idAddress, uint8_t{3}) != 3) return false;
  const int first = wire.read();
  const int second = wire.read();
  const int third = wire.read();
  return first == 0x00 && second == 0xa3 && third == 0x58;
}

#ifdef SUPLA_MB85RC64TA
#include <string.h>
#include <supla/log_wrapper.h>
#include <supla/storage/storage.h>

class Mb85rc64ta : public Supla::Storage {
 public:
  Mb85rc64ta(TwoWire &wire, uint8_t address)
      : Storage(0, kCapacity), wire(wire), address(address) {}

  static void select(TwoWire &wire) {
    for (uint8_t address = 0x50; address <= 0x57; ++address) {
      if (!isMb85rc64ta(wire, address)) continue;
      static Mb85rc64ta fram(wire, address);
      storageInitDone = false;
      Supla::Storage::Init();
      fram.setStateSavePeriod(5000);
      SUPLA_LOG_INFO("Storage: MB85RC64TA at 0x%02X", address);
      return;
    }
  }

 protected:
  int readStorage(unsigned offset, unsigned char *buf, unsigned size, bool) override {
    if (offset > kCapacity || size > kCapacity - offset) return readFailed(buf, size);
    for (unsigned pos = 0; pos < size;) {
      const uint8_t count = size - pos > 30 ? 30 : size - pos;
      beginAt(offset + pos);
      if (wire.endTransmission(false) != 0 || wire.requestFrom(address, count) != count)
        return readFailed(buf, size);
      for (uint8_t i = 0; i < count; ++i) buf[pos++] = wire.read();
    }
    return size;
  }

  int writeStorage(unsigned offset, const unsigned char *buf, unsigned size) override {
    if (failed || offset > kCapacity || size > kCapacity - offset) {
      failed = true;
      return 0;
    }
    for (unsigned pos = 0; pos < size;) {
      const uint8_t count = size - pos > 30 ? 30 : size - pos;
      beginAt(offset + pos);
      wire.write(buf + pos, count);
      if (wire.endTransmission() != 0) {
        failed = true;
        return 0;
      }
      pos += count;
    }
    return size;
  }

  int updateStorage(unsigned offset, const unsigned char *buf, int size) override {
    if (!failed) Storage::updateStorage(offset, buf, size);
    return size;
  }

  void commit() override {
    if (!failed) return;
    failed = false;
    SUPLA_LOG_WARNING("Storage: MB85RC64TA I2C error");
  }

 private:
  void beginAt(unsigned offset) {
    wire.beginTransmission(address);
    wire.write(static_cast<uint8_t>(offset >> 8));
    wire.write(static_cast<uint8_t>(offset));
  }

  int readFailed(unsigned char *buf, unsigned size) {
    memset(buf, 0, size);
    failed = true;
    return size;
  }

  static constexpr unsigned kCapacity = 8192;
  TwoWire &wire;
  const uint8_t address;
  bool failed = false;
};
#endif
