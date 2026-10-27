// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_TFT_ILI9341
#include <stdint.h>

#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#include <SPI.h>
#endif

namespace TftTouch {
constexpr uint16_t kPollIntervalMs = 20;
constexpr uint16_t kMinimumPressure = 300;
constexpr uint16_t kPressDebounceMs = 20;
constexpr uint16_t kReleaseDebounceMs = 80;
constexpr uint16_t kTapMaximumMs = 700;
constexpr uint16_t kGestureTimeoutMs = 1500;
constexpr int16_t kTapMovementPixels = 20;
constexpr int16_t kSwipeMovementPixels = 24;

struct RawPoint {
  uint16_t x;
  uint16_t y;
  uint16_t pressure;
};

struct Point {
  int16_t x;
  int16_t y;
};

struct Calibration {
  uint16_t minX = 200;
  uint16_t maxX = 3900;
  uint16_t minY = 200;
  uint16_t maxY = 3900;
  bool swapXY = false;
  bool reverseX = false;
  bool reverseY = true;
};

inline uint16_t normalized(uint16_t raw, uint16_t minimum, uint16_t maximum) {
  if (maximum <= minimum || raw <= minimum) return 0;
  if (raw >= maximum) return 65535;
  return (uint32_t(raw - minimum) * 65535 + (maximum - minimum) / 2) / (maximum - minimum);
}

inline Point mapPoint(const RawPoint& raw, uint8_t rotation, uint16_t width, uint16_t height,
                      const Calibration& calibration = Calibration()) {
  uint16_t x = normalized(raw.x, calibration.minX, calibration.maxX);
  uint16_t y = normalized(raw.y, calibration.minY, calibration.maxY);
  if (calibration.swapXY) {
    const uint16_t temporary = x;
    x = y;
    y = temporary;
  }
  if (calibration.reverseX) x = 65535 - x;
  if (calibration.reverseY) y = 65535 - y;
  const uint16_t originalX = x;
  switch (rotation & 3) {
    case 1: x = y; y = 65535 - originalX; break;
    case 2: x = 65535 - x; y = 65535 - y; break;
    case 3: x = 65535 - y; y = originalX; break;
    default: break;
  }
  Point point = {};
  if (width) point.x = (uint32_t(x) * (width - 1) + 32767) / 65535;
  if (height) point.y = (uint32_t(y) * (height - 1) + 32767) / 65535;
  return point;
}

enum class Event : uint8_t {
  None = 0,
  Press = 1,
  Release = 2,
  Tap = 4,
  SwipeLeft = 8,
  SwipeRight = 16,
  Cancel = 32
};

struct Update {
  uint8_t events = 0;
  Point point = {};
  bool has(Event event) const { return (events & uint8_t(event)) != 0; }
};

class Tracker {
 public:
  explicit Tracker(const Calibration& calibration = Calibration()) : calibration(calibration) {}

  void reset() {
    phase = Phase::Suppressed;
    swiped = moved = false;
  }

  bool isPressed() const { return phase == Phase::Down || phase == Phase::Releasing; }
  const Point& position() const { return last; }

  Update update(bool down, const RawPoint& raw, uint32_t now, uint8_t rotation, uint16_t width, uint16_t height, bool holding = false) {
    Update result;
    result.point = last;
    down = down && raw.pressure >= kMinimumPressure;
    const bool geometryChanged = screenWidth &&
        (screenWidth != width || screenHeight != height || screenRotation != (rotation & 3));
    screenWidth = width;
    screenHeight = height;
    screenRotation = rotation & 3;
    if (!width || !height || (geometryChanged && phase != Phase::Idle)) {
      if (phase != Phase::Idle && phase != Phase::Suppressed && phase != Phase::SuppressedRelease)
        result.events = uint8_t(Event::Cancel);
      reset();
      return result;
    }
    if (phase == Phase::Suppressed || phase == Phase::SuppressedRelease) {
      if (down) phase = Phase::Suppressed;
      else if (phase == Phase::Suppressed) {
        phase = Phase::SuppressedRelease;
        changedAt = now;
      } else if (uint32_t(now - changedAt) >= kReleaseDebounceMs) {
        phase = Phase::Idle;
        if (releaseNeeded) result.events = uint8_t(Event::Release);
        releaseNeeded = false;
      }
      return result;
    }
    const Point sample = down ? mapPoint(raw, rotation, width, height, calibration) : last;
    if (phase == Phase::Idle) {
      if (down) {
        start = last = sample;
        changedAt = pressedAt = now;
        swiped = moved = false;
        phase = Phase::Debouncing;
      }
      result.point = last;
      return result;
    }
    if (phase == Phase::Debouncing) {
      if (!down) {
        phase = Phase::Idle;
        return result;
      }
      last = sample;
      if (uint32_t(now - changedAt) < kPressDebounceMs) return result;
      phase = Phase::Down;
      releaseNeeded = true;
      result.events = uint8_t(Event::Press);
    }
    if (phase == Phase::Releasing) {
      if (down) phase = Phase::Down;
      else {
        if (uint32_t(now - changedAt) >= kReleaseDebounceMs) {
          result.events = uint8_t(Event::Release);
          if (!swiped && !moved && uint32_t(changedAt - pressedAt) <= kTapMaximumMs)
            result.events |= uint8_t(Event::Tap);
          phase = Phase::Idle;
          releaseNeeded = false;
        }
        return result;
      }
    }
    if (!down) {
      phase = Phase::Releasing;
      changedAt = now;
      return result;
    }
    last = sample;
    result.point = last;
    const int16_t dx = last.x - start.x;
    const int16_t dy = last.y - start.y;
    const int16_t distanceX = dx < 0 ? -dx : dx;
    const int16_t distanceY = dy < 0 ? -dy : dy;
    moved |= distanceX > kTapMovementPixels || distanceY > kTapMovementPixels;
    const uint32_t elapsed = now - pressedAt;
    if (!holding && elapsed >= kGestureTimeoutMs) {
      reset();
      result.events |= uint8_t(Event::Cancel);
    } else if (!swiped && distanceX >= kSwipeMovementPixels && distanceX * 2 > distanceY * 3) {
      swiped = true;
      result.events |= uint8_t(dx < 0 ? Event::SwipeLeft : Event::SwipeRight);
    }
    return result;
  }

 private:
  enum class Phase : uint8_t { Idle, Debouncing, Down, Releasing, Suppressed, SuppressedRelease };
  Calibration calibration;
  Point start = {};
  Point last = {};
  uint32_t changedAt = 0;
  uint32_t pressedAt = 0;
  uint16_t screenWidth = 0;
  uint16_t screenHeight = 0;
  uint8_t screenRotation = 0;
  Phase phase = Phase::Idle;
  bool swiped = false;
  bool moved = false;
  bool releaseNeeded = false;
};

#ifdef ARDUINO_ARCH_ESP32
class Reader {
 public:
  void begin(SPIClass& bus, int pin) {
    spi = &bus;
    cs = pin >= 0 && pin < 128 ? pin : -1;
    if (cs >= 0) {
      pinMode(cs, OUTPUT);
      digitalWrite(cs, HIGH);
    }
  }

  bool read(RawPoint& point) {
    point = {};
    if (!spi || cs < 0) return false;
    uint16_t x[5], y[5], pressure[5];
    spi->beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs, LOW);
    for (uint8_t i = 0; i < 5; ++i) {
      const uint16_t z1 = settled(0xB1);
      const uint16_t z2 = settled(0xC1);
      x[i] = settled(0xD1);
      y[i] = settled(0x91);
      pressure[i] = z1 && z2 >= z1 ? z1 + 4095 - z2 : 0;
    }
    conversion(0x90);
    digitalWrite(cs, HIGH);
    spi->endTransaction();
    sortFive(x);
    sortFive(y);
    sortFive(pressure);
    point.x = x[2];
    point.y = y[2];
    point.pressure = pressure[2];
    return point.pressure >= kMinimumPressure && point.x > 0 && point.x < 4095 && point.y > 0 && point.y < 4095 &&
           x[3] - x[1] <= 180 && y[3] - y[1] <= 180;
  }

 private:
  uint16_t conversion(uint8_t command) {
    spi->transfer(command);
    const uint16_t high = spi->transfer(0);
    return ((high << 8) | spi->transfer(0)) >> 3 & 0x0FFF;
  }

  uint16_t settled(uint8_t command) {
    conversion(command);
    return conversion(command);
  }

  static void sortFive(uint16_t* values) {
    for (uint8_t i = 0; i < 4; ++i)
      for (uint8_t j = 0; j < 4 - i; ++j)
        if (values[j] > values[j + 1]) {
          const uint16_t temporary = values[j];
          values[j] = values[j + 1];
          values[j + 1] = temporary;
        }
  }

  SPIClass* spi = nullptr;
  int8_t cs = -1;
};
#endif
}
#endif
