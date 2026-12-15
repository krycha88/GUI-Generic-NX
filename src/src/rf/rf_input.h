// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace Rf433 {

struct Code {
  uint32_t value;
  uint16_t format;  // rc-switch protocol and bit count; 0 for Sonoff UART.

  bool operator==(const Code &other) const {
    return value == other.value && format == other.format;
  }
};

constexpr uint8_t kMaxButtons = 16;
constexpr size_t kNameBytes = 24;
constexpr size_t kRecordHeader = 10;
constexpr size_t kMaxBlob = 1 + kMaxButtons * (kRecordHeader + kNameBytes);
constexpr uint8_t kVersion = 1;
constexpr uint8_t kNoChannel = 0xFF;
constexpr uint8_t kDirectTarget = 0x80;

struct ButtonRecord {
  Code code;
  uint8_t targetValue;  // Channel number for new assignments, legacy group value in old records.
  uint8_t operation;
  char name[kNameBytes + 1];
  uint8_t channel;

  bool usesDirectTarget() const { return operation == kDirectTarget; }
  uint8_t targetChannel() const { return usesDirectTarget() ? targetValue : kNoChannel; }
};

inline int findButton(Code code, const ButtonRecord *list, uint8_t count) {
  for (uint8_t i = 0; i < count; ++i)
    if (list[i].code == code) return i;
  return -1;
}

inline uint8_t decodeButtons(const uint8_t *blob, size_t size, ButtonRecord *list,
                             uint8_t maxLegacyGroup) {
  if (size == 0 || size > kMaxBlob || blob[0] != kVersion) return 0;
  size_t offset = 1;
  uint8_t count = 0;
  while (offset + kRecordHeader <= size && count < kMaxButtons) {
    auto &button = list[count];
    memcpy(&button.code.value, blob + offset, 4);
    memcpy(&button.code.format, blob + offset + 4, 2);
    button.targetValue = blob[offset + 6];
    button.operation = blob[offset + 7];
    const size_t length = blob[offset + 8];
    button.channel = blob[offset + 9];
    offset += kRecordHeader;
    if (length == 0 || length > kNameBytes || offset + length > size ||
        (!button.usesDirectTarget() && button.targetValue > maxLegacyGroup) ||
        memchr(blob + offset, 0, length) ||
        findButton(button.code, list, count) >= 0)
      return 0;
    memcpy(button.name, blob + offset, length);
    button.name[length] = '\0';
    offset += length;
    ++count;
  }
  return offset == size ? count : 0;
}

inline size_t encodeButtons(uint8_t *blob, const ButtonRecord *list, uint8_t count) {
  blob[0] = kVersion;
  size_t offset = 1;
  for (uint8_t i = 0; i < count; ++i) {
    const auto &button = list[i];
    const size_t length = strlen(button.name);
    memcpy(blob + offset, &button.code.value, 4);
    memcpy(blob + offset + 4, &button.code.format, 2);
    blob[offset + 6] = button.targetValue;
    blob[offset + 7] = button.operation;
    blob[offset + 8] = length;
    blob[offset + 9] = button.channel;
    memcpy(blob + offset + kRecordHeader, button.name, length);
    offset += kRecordHeader + length;
  }
  return offset;
}

template <unsigned Capacity>
class PressFilter {
 public:
  bool accept(Code code, uint32_t now, uint16_t gap) {
    Seen *oldest = &recent[0];
    for (unsigned i = 0; i < count; ++i) {
      auto &entry = recent[i];
      if (entry.value == code.value && entry.format == code.format) {
        const bool newPress = now - entry.last > entry.gap;
        entry.last = now;
        entry.gap = gap;
        return newPress;
      }
      if (now - entry.last > now - oldest->last) oldest = &entry;
    }
    auto &slot = count < Capacity ? recent[count++] : *oldest;
    slot = {code.value, now, code.format, gap};
    return true;
  }

 private:
  struct Seen {
    uint32_t value;
    uint32_t last;
    uint16_t format;
    uint16_t gap;
  };
  Seen recent[Capacity] = {};
  unsigned count = 0;
};

class Learning {
 public:
  enum State : uint8_t { Idle, First, Second, NoCode, NoSecond, Different, Duplicate, Ready };

  void start(uint32_t now) {
    state = First;
    since = now;
  }

  void tick(uint32_t now) {
    if (active() && now - since >= 20000)
      state = state == First ? NoCode : NoSecond;
  }

  void press(Code code, uint32_t now, bool exists) {
    if (state == First) {
      candidate = code;
      since = now;
      state = Second;
    } else if (state == Second) {
      state = !(candidate == code) ? Different : exists ? Duplicate : Ready;
    }
  }

  bool active() const { return state == First || state == Second; }
  State state = Idle;
  Code candidate = {};

 private:
  uint32_t since = 0;
};

template <unsigned Capacity>
const ButtonRecord *acceptedButton(PressFilter<Capacity> &presses, Learning &learning,
                                   const ButtonRecord *buttons, uint8_t count,
                                   Code code, uint32_t now, uint16_t gap) {
  const int index = findButton(code, buttons, count);
  if (index < 0 && !learning.active()) return nullptr;
  if (!presses.accept(code, now, gap)) return nullptr;
  if (learning.active()) {
    learning.press(code, now, index >= 0);
    return nullptr;
  }
  return &buttons[index];
}

class SonoffFrame {
 public:
  bool feed(uint8_t byte, uint32_t now, Code &code) {
    if (now - last > 25) pos = 0;
    last = now;
    if (pos == 0) {
      if (byte == 0xAA) ++pos;
      return false;
    }
    if (pos == 1) {
      if (byte == 0xA4) ++pos;
      else if (byte != 0xAA) pos = 0;
      return false;
    }
    if (pos <= 10) {
      payload[pos++ - 2] = byte;
      return false;
    }
    pos = byte == 0xAA ? 1 : 0;
    if (byte != 0x55 || !(payload[0] || payload[1]) ||
        !(payload[2] || payload[3]) || !(payload[4] || payload[5]))
      return false;
    code = {(uint32_t(payload[6]) << 16) | (uint32_t(payload[7]) << 8) | payload[8], 0};
    return true;
  }

 private:
  uint32_t last = 0;
  uint8_t pos = 0;
  uint8_t payload[9] = {};
};

}  // namespace Rf433
