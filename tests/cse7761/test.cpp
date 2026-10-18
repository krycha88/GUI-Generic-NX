// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include <assert.h>
#include <math.h>
#include <deque>
#include <map>
#include "../../src/src/sensor/CSE_7761.h"

uint32_t testMillis = 1;
using Supla::Sensor::Cse7761Calibration::Coefficients;
using Supla::Sensor::CSE_7761;
using Supla::Sensor::CSE7761Meter;

static bool near(double actual, double expected) {
  return fabs(actual - expected) < 0.00001;
}

class Chip : public Stream {
 public:
  std::map<uint8_t, uint32_t> registers;
  std::deque<uint8_t> incoming;
  bool disconnected = false;
  bool corruptResponse = false;
  bool truncateResponse = false;
  bool rejectConfiguration = false;
  unsigned requests = 0;

  Chip() {
    const uint16_t coefficients[] = {50000, 60000, 40000, 44000, 45000, 1, 1, 1};
    uint16_t checksum = 0xFFFF;
    for (uint8_t i = 0; i < 8; ++i) {
      registers[0x70 + i] = coefficients[i];
      checksum += coefficients[i];
    }
    registers[0x6F] = static_cast<uint16_t>(~checksum);
    registers[0x00] = 0x0A04;
    registers[0x26] = 2000000;
    registers[0x24] = registers[0x25] = 1000000;
    registers[0x2C] = registers[0x2D] = 100000000;
  }

  int available() override { return incoming.size(); }
  int read() override {
    if (incoming.empty()) return -1;
    const uint8_t value = incoming.front();
    incoming.pop_front();
    return value;
  }

  size_t write(const uint8_t *data, size_t length) override {
    assert(data[0] == 0xA5);
    if (length == 2) {
      ++requests;
      if (disconnected) return length;
      const uint8_t reg = data[1];
      const uint8_t size = reg == 0x43 ? 1 :
          (reg == 0x2C || reg == 0x2D ? 4 :
           (reg == 0x24 || reg == 0x25 || reg == 0x26 ? 3 : 2));
      const uint32_t value = registers[reg];
      uint8_t sum = 0xA5 + reg;
      for (uint8_t i = 0; i < size; ++i) {
        const uint8_t byte = value >> (8 * (size - i - 1));
        incoming.push_back(byte);
        sum += byte;
      }
      if (!truncateResponse)
        incoming.push_back(static_cast<uint8_t>(~sum) ^ (corruptResponse ? 1 : 0));
    } else {
      uint8_t sum = 0;
      for (size_t i = 0; i < length - 1; ++i) sum += data[i];
      assert(data[length - 1] == static_cast<uint8_t>(~sum));
      const uint16_t value = length == 5 ? (data[2] << 8) | data[3] : data[2];
      if (data[1] == 0xEA) {
        if (value == 0x96) registers[0x00] = 0x0A04;
        if (value == 0xE5) registers[0x43] = 0x10;
        if (value == 0xDC) registers[0x43] = 0;
      } else if (!rejectConfiguration) {
        registers[data[1] & 0x7F] = value;
      }
    }
    return length;
  }
};

static void run(CSE_7761 &driver, uint32_t duration) {
  for (uint32_t elapsed = 0; elapsed < duration; elapsed += 5) {
    driver.iterateAlways();
    testMillis += 5;
  }
}

static void calibrationTests() {
  Coefficients c;
  const uint16_t values[] = {50000, 60000, 40000, 44000, 45000, 1, 1, 1};
  for (uint8_t i = 0; i < 8; ++i) c.values[i] = values[i];
  assert(c.checksum() == static_cast<uint16_t>(~static_cast<uint16_t>(0xFFFF + 239003)));
  const uint16_t checksum = c.checksum();
  assert(c.useFactoryOrDefaults(checksum));
  assert(c.values[1] == 60000 && c.values[4] == 45000);
  assert(near(c.voltage(4194304), 400));
  assert(near(c.current(0, 838860), 4.999995231628418));
  assert(near(c.current(1, 838860), 5.999994277954102));
  assert(near(c.power(0, 0x40000000), 22000));
  assert(near(c.power(1, 0x40000000), 22500));
  assert(near(c.power(1, 0xC0000000), -22500));
  assert(c.voltage(0x800000) == 0 && c.current(0, 0x800000) == 0);
  assert(c.current(2, 1000) == 0 && c.power(2, 1000) == 0);
  assert(!c.useFactoryOrDefaults(checksum ^ 1));
  assert(c.values[0] == 52241 && c.values[1] == 52241);
  assert(c.values[2] == 42563 && c.values[3] == 44513 && c.values[4] == 44513);
  c.values[1] = 0;
  assert(!c.useFactoryOrDefaults(c.checksum()));
  c.values[4] = 0xFFFF;
  assert(!c.useFactoryOrDefaults(c.checksum()));
  Coefficients empty;
  assert(!empty.useFactoryOrDefaults(0));
}

static void transportTests() {
  testMillis = 1;
  Chip chip;
  CSE7761Meter a, b;
  CSE_7761 driver(chip, &a, &b);
  driver.onInit();
  run(driver, 2000);
  assert(driver.isReady());
  assert(a.voltage == b.voltage && a.voltage > 0);
  assert(b.current > a.current && b.power > a.power);
  assert(a.forward > 0 && b.forward > a.forward);
  assert(a.reverse == 0 && b.reverse == 0);
  const uint64_t before = a.forward;
  chip.disconnected = true;
  run(driver, 3000);
  assert(!driver.isReady() && a.forward == before);
  chip.disconnected = false;
  run(driver, 4000);
  assert(driver.isReady());
  chip.registers[0x2D] = 0xFA0A1F00;  // -100000000
  run(driver, 2200);
  assert(b.power < 0 && b.reverse > 0);
  assert(driver.setInputScaling(1, 2, -1));
  assert(!driver.setInputScaling(2, 1, 1));
  assert(!driver.setVoltageScaling(0));
  run(driver, 2200);
  assert(b.power > 0 && b.current > 2 * a.current);
  a.resetStorage();
  assert(a.forward == 0 && a.reverse == 0);
  const uint64_t saved = b.forward;
  run(driver, 10000);
  assert(b.forward > saved);

  for (uint8_t failure = 0; failure < 3; ++failure) {
    Chip invalid;
    invalid.corruptResponse = failure == 0;
    invalid.truncateResponse = failure == 1;
    invalid.rejectConfiguration = failure == 2;
    CSE7761Meter meter;
    CSE_7761 bad(invalid, &meter, nullptr);
    bad.onInit();
    run(bad, 1000);
    assert(!bad.isReady() && meter.power == 0);
  }

  Chip fallback;
  fallback.registers[0x6F] ^= 1;
  CSE7761Meter single;
  CSE_7761 defaults(fallback, nullptr, &single);
  defaults.onInit();
  run(defaults, 1500);
  assert(defaults.isReady());
  assert(single.current == static_cast<uint32_t>(1000000.0 * 52241 / 8388608000.0 * 1000));
  assert(single.power == static_cast<int64_t>(100000000.0 * 44513 / 2147483648.0 * 100000));

  testMillis = 0xFFFFFF80UL;
  Chip rollover;
  CSE7761Meter rolloverMeter;
  CSE_7761 wrapped(rollover, &rolloverMeter, nullptr);
  wrapped.onInit();
  run(wrapped, 2000);
  assert(wrapped.isReady() && rolloverMeter.forward > 0);
}

static void energyTests() {
  CSE7761Meter a, b;
  a.acceptSample(230, 16, 3600, 1000);
  b.acceptSample(230, 8, -1800, 1000);
  assert(a.voltage == 23000 && a.current == 16000 && a.power == 360000000);
  assert(a.forward == 100 && a.reverse == 0);
  assert(b.forward == 0 && b.reverse == 50);
  a.acceptSample(230, 16, 3600, 0);
  assert(a.forward == 100);
  a.resetStorage();
  assert(a.forward == 0 && b.reverse == 50);
  for (uint8_t i = 0; i < 36; ++i) a.acceptSample(230, 0.01, 1, 1000);
  assert(a.forward == 1);
  a.acceptSample(1000, 1, 1000, 1000);
  assert(a.forward == 1);
}

int main() {
  calibrationTests();
  transportTests();
  energyTests();
}
