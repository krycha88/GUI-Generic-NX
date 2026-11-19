// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_DS1307

#include <Wire.h>
#include <supla/clock/clock.h>
#include <supla/log_wrapper.h>

class Ds1307Clock : public Supla::Clock {
 public:
  enum class Status : uint8_t {
    NotStarted, ReadFailed, WaitingForTime, TimeLoaded, Synced, WriteFailed
  };

  static Status getStatus() { return status(); }

  void onInit() override {
    status() = Status::ReadFailed;
    uint8_t data[7];
    Wire.beginTransmission(kAddress);
    Wire.write(uint8_t(0));
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom(kAddress, uint8_t(sizeof(data))) != sizeof(data)) {
      SUPLA_LOG_WARNING("DS1307: read failed");
      return;
    }
    for (auto &value : data) value = Wire.read();
    if ((data[1] & 0x80) || (data[2] & 0x80) || (data[3] & 0xF8) ||
        (data[4] & 0xC0) || (data[5] & 0xE0)) {
      SUPLA_LOG_WARNING("DS1307: unexpected register contents");
      return;
    }
    status() = Status::WaitingForTime;
    if (data[0] & 0x80) return;

    struct tm date {};
    date.tm_sec = fromBcd(data[0]);
    date.tm_min = fromBcd(data[1]);
    if (data[2] & 0x40) {
      const int hour = fromBcd(data[2] & 0x1F);
      if (hour < 1 || hour > 12) return;
      date.tm_hour = hour % 12 + (data[2] & 0x20 ? 12 : 0);
    } else {
      date.tm_hour = fromBcd(data[2]);
    }
    const int day = fromBcd(data[4]);
    const int month = fromBcd(data[5]);
    const int year = fromBcd(data[6]);
    if (date.tm_sec < 0 || date.tm_sec > 59 || date.tm_min < 0 || date.tm_min > 59 ||
        date.tm_hour < 0 || date.tm_hour > 23 || day < 1 || day > 31 ||
        month < 1 || month > 12 || year < 0) return;
    date.tm_mday = day;
    date.tm_mon = month - 1;
    date.tm_year = year + 100;
    const time_t timestamp = mktime(&date);
    if (timestamp == time_t(-1) || date.tm_mday != day || date.tm_mon != month - 1 ||
        date.tm_year != year + 100) return;
    setSystemTime(timestamp);
    isClockReady = true;
    status() = Status::TimeLoaded;
  }

  void parseLocaltimeFromServer(TSDC_UserLocalTimeResult *result) override {
    Supla::Clock::parseLocaltimeFromServer(result);
    if (status() == Status::NotStarted || status() == Status::ReadFailed) return;

    const time_t timestamp = getTimeStamp();
    struct tm date {};
    if (!localtime_r(&timestamp, &date) || date.tm_year < 100 || date.tm_year > 199)
      return;
    const uint8_t data[] = {0, toBcd(date.tm_sec), toBcd(date.tm_min), toBcd(date.tm_hour),
                            toBcd(date.tm_wday + 1), toBcd(date.tm_mday),
                            toBcd(date.tm_mon + 1), toBcd(date.tm_year - 100)};
    Wire.beginTransmission(kAddress);
    Wire.write(data, sizeof(data));
    if (Wire.endTransmission() == 0) {
      status() = Status::Synced;
    } else {
      status() = Status::WriteFailed;
      SUPLA_LOG_WARNING("DS1307: time sync failed");
    }
  }

 private:
  static constexpr uint8_t kAddress = 0x68;

  static int fromBcd(uint8_t value) {
    const uint8_t tens = value >> 4;
    const uint8_t units = value & 0x0F;
    return tens <= 9 && units <= 9 ? 10 * tens + units : -1;
  }

  static uint8_t toBcd(int value) {
    return (value / 10) * 16 + value % 10;
  }

  static Status &status() {
    static Status current = Status::NotStarted;
    return current;
  }
};

#endif
