#ifdef SUPLA_BL0939
#include "BL0939.h"
#include <math.h>
#include <supla/log_wrapper.h>

#ifndef SUPLA_BL0939_VOLTAGE_REFERENCE
#define SUPLA_BL0939_VOLTAGE_REFERENCE (79931.0 * 0.51 * 1000 / (1.218 * (1950 + 0.51)))
#endif
#ifndef SUPLA_BL0939_CURRENT_REFERENCE
#define SUPLA_BL0939_CURRENT_REFERENCE (324004.0 / 1.218)
#endif
#ifndef SUPLA_BL0939_POWER_REFERENCE
#define SUPLA_BL0939_POWER_REFERENCE (4046.0 * 0.51 * 1000 / (1.218 * 1.218 * (1950 + 0.51)))
#endif

namespace Supla {
namespace Sensor {
namespace {
// Sonoff Dual R3 v2: 1 mOhm shunt, 1950/0.51 kOhm divider, 1.218 V reference.
constexpr double voltageReference = SUPLA_BL0939_VOLTAGE_REFERENCE;
constexpr double currentReference = SUPLA_BL0939_CURRENT_REFERENCE;
constexpr double powerReference = SUPLA_BL0939_POWER_REFERENCE;
constexpr uint8_t registers[] = {0x19, 0x1A, 0x18};
constexpr uint32_t values[] = {0x5A5A5A, 0x55, 0x1000};

uint32_t read24(const uint8_t *bytes) {
  return static_cast<uint32_t>(bytes[0]) |
         (static_cast<uint32_t>(bytes[1]) << 8) |
         (static_cast<uint32_t>(bytes[2]) << 16);
}
}

BL0939::BL0939(Stream &serial) : serial(serial) {}

void BL0939::onInit() {
  nextAction = millis();
  if (voltageReference <= 0 || currentReference <= 0 || powerReference <= 0)
    SUPLA_LOG_WARNING("BL0939: board scaling missing, measurements disabled");
}

void BL0939::iterateAlways() {
  pollSerial();
  ElectricityMeter::iterateAlways();
}

void BL0939::pollSerial() {
  const uint32_t now = millis();
  if (pending) {
    for (uint8_t i = 0; i < sizeof(response) && serial.available(); ++i) {
      const int byte = serial.read();
      if (byte < 0) break;
      if (!received && byte != 0x55) continue;
      response[received++] = static_cast<uint8_t>(byte);
      if (received == sizeof(response)) {
        uint8_t sum = 0x55;
        for (uint8_t j = 0; j < sizeof(response) - 1; ++j)
          sum += response[j];
        if (response[34] == static_cast<uint8_t>(~sum))
          publishSample();
        received = 0;
        pending = false;
        nextAction = now + 1000;
        return;
      }
    }
    if (now - requestedAt >= 250) {
      received = 0;
      pending = false;
      nextAction = now + 1000;
    }
    return;
  }
  if (static_cast<int32_t>(now - nextAction) < 0) return;
  if (step < sizeof(registers)) {
    const uint32_t value = values[step];
    uint8_t command[6] = {0xA5, registers[step],
                         static_cast<uint8_t>(value),
                         static_cast<uint8_t>(value >> 8),
                         static_cast<uint8_t>(value >> 16), 0};
    uint8_t sum = 0;
    for (uint8_t i = 0; i < sizeof(command) - 1; ++i) sum += command[i];
    command[5] = static_cast<uint8_t>(~sum);
    serial.write(command, sizeof(command));
    ++step;
    nextAction = now + (step == sizeof(registers) ? 1000 : 20);
    return;
  }
  for (uint8_t i = 0; i < sizeof(response) && serial.available(); ++i)
    serial.read();
  if (serial.available()) {
    nextAction = now + 1;
    return;
  }
  const uint8_t request[] = {0x55, 0xAA};
  serial.write(request, sizeof(request));
  requestedAt = millis();
  received = 0;
  pending = true;
}

void BL0939::publishSample() {
  if (voltageReference <= 0 || currentReference <= 0 || powerReference <= 0)
    return;
  const double voltage = read24(response + 10) / voltageReference * 100;
  const double current = read24(response + 4) / currentReference * 1000;
  const uint32_t rawPower = read24(response + 16);
  const int32_t signedPower = static_cast<int32_t>(rawPower) -
                              ((rawPower & 0x800000) ? 0x1000000 : 0);
  const double power = signedPower / powerReference * 100000;
  if (!isfinite(voltage) || !isfinite(current) || !isfinite(power) ||
      voltage < 0 || voltage > 65535 || current < 0 ||
      current > 2147483647.0 || fabs(power) > 9.0e18) return;
  setVoltage(0, static_cast<uint16_t>(voltage));
  setCurrent(0, static_cast<uint32_t>(current));
  setPowerActive(0, static_cast<int64_t>(power));
  // TODO: energy requires verified counter reset/overflow behaviour.
  updateChannelValues();
}

}  // namespace Sensor
}  // namespace Supla
#endif
