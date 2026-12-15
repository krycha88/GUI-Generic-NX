// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../src/src/rf/rf_input.h"
#include <assert.h>

using namespace Rf433;

int main() {
  const Code a{0x55AA12, 0};
  const Code b{0x123456, 0};
  const Code gpioA{a.value, 0x118};
  const uint16_t gap = 120;
  PressFilter<4> filter;
  Learning learn;
  learn.start(0);
  assert(filter.accept(a, 5, gap));
  learn.press(a, 5, false);
  assert(learn.state == Learning::Second);
  for (uint32_t now = 65; now <= 605; now += 60)
    assert(!filter.accept(a, now, gap));
  assert(learn.state == Learning::Second);
  assert(filter.accept(a, 735, gap));
  learn.press(a, 735, false);
  assert(learn.state == Learning::Ready);

  assert(filter.accept(b, 750, gap));
  assert(!filter.accept(a, 770, gap));
  assert(!filter.accept(b, 780, gap));
  assert(filter.accept(a, 895, gap));
  assert(filter.accept(gpioA, 896, gap));
  PressFilter<1> wrap;
  assert(wrap.accept(a, UINT32_MAX - 10, gap));
  assert(!wrap.accept(a, 10, gap));
  assert(wrap.accept(a, 131, gap));
  PressFilter<2> fullFilter;
  assert(fullFilter.accept(a, 0, gap));
  assert(fullFilter.accept(b, 1, gap));
  assert(!fullFilter.accept(a, 2, gap));
  assert(fullFilter.accept(gpioA, 3, gap));
  assert(!fullFilter.accept(a, 4, gap));
  assert(fullFilter.accept(b, 5, gap));

  learn.start(1000);
  learn.press(a, 1010, true);
  learn.press(a, 1140, true);
  assert(learn.state == Learning::Duplicate);
  learn.start(1200);
  learn.press(a, 1210, false);
  learn.press(b, 1220, false);
  assert(learn.state == Learning::Different);
  learn.start(2000);
  learn.tick(22000);
  assert(learn.state == Learning::NoCode);
  learn.start(22001);
  learn.press(a, 22002, false);
  learn.tick(42002);
  assert(learn.state == Learning::NoSecond);

  SonoffFrame parser;
  Code code{};
  const uint8_t frame[] = {0xAA, 0xA4, 0x20, 0x55, 1, 0x18, 3, 0x3E, 0x55, 0xAA, 0x12, 0x55};
  assert(!parser.feed(0xAA, 0, code));
  assert(!parser.feed(0xA4, 1, code));
  assert(!parser.feed(0xAA, 40, code));
  assert(!parser.feed(0xA0, 40, code));
  assert(!parser.feed(0x55, 40, code));
  for (uint8_t i = 0; i < sizeof(frame); ++i)
    assert(parser.feed(frame[i], 41 + i, code) == (i == sizeof(frame) - 1));
  assert(code == a);
  for (uint8_t i = 0; i < sizeof(frame) - 1; ++i)
    assert(!parser.feed(frame[i], 52, code));
  assert(!parser.feed(0xAA, 52, code));
  for (uint8_t i = 1; i < sizeof(frame); ++i)
    assert(parser.feed(frame[i], 52, code) == (i == sizeof(frame) - 1));
  assert(code == a);

  uint8_t blob[kMaxBlob];
  ButtonRecord restored[kMaxButtons];
  ButtonRecord settings[] = {{a, 7, 0, "Relay", 16}, {b, 32, 1, "Roller", 17},
                             {gpioA, 12, 0, "Lights", 18}};
  size_t len = encodeButtons(blob, settings, 3);
  assert(decodeButtons(blob, len, restored, 64) == 3);
  assert(restored[findButton(b, restored, 3)].targetValue == 32);
  PressFilter<4> running;
  Learning idle;
  const auto action = [&](Code input, uint32_t time) {
    return acceptedButton(running, idle, restored, 3, input, time, gap);
  };
  const auto *button = action(a, 5);
  assert(button && button->targetValue == 7 && button->channel == 16);
  assert(!action(a, 65));
  button = action(b, 75);
  assert(button && button->targetValue == 32 && button->operation == 1);
  assert(!action(a, 125));
  button = action(a, 246);
  assert(button && button->targetValue == 7);
  idle.start(250);
  assert(!action(b, 251));
  assert(idle.state == Learning::Second);
  assert(!action(b, 310));
  assert(idle.state == Learning::Second);
  assert(!action(b, 431));
  assert(idle.state == Learning::Duplicate);
  assert(!action(b, 432));
  button = action(b, 553);
  assert(button && button->channel == 17 && button->targetValue == 32);
  assert(decodeButtons(blob, len - 1, restored, 64) == 0);
  settings[1] = settings[2];
  len = encodeButtons(blob, settings, 2);
  assert(decodeButtons(blob, len, restored, 64) == 2);
  assert(findButton(b, restored, 2) == -1);
  const Code d{0xABCDEF, 0};
  settings[2] = {d, 0, 0, "AT only", 20};
  len = encodeButtons(blob, settings, 3);
  assert(decodeButtons(blob, len, restored, 64) == 3);
  assert(findButton(b, restored, 3) == -1);
  assert(restored[0].code == a && restored[0].targetValue == 7 && restored[0].channel == 16);
  assert(restored[1].code == gpioA && restored[1].targetValue == 12 && restored[1].channel == 18);
  PressFilter<4> afterRestart;
  Learning inactive;
  button = acceptedButton(afterRestart, inactive, restored, 3, d, 0, gap);
  assert(button && button->targetValue == 0 && button->channel == 20);
  settings[1].operation = kDirectTarget;
  settings[1].targetValue = 100;
  settings[2].operation = kDirectTarget;
  settings[2].targetValue = 0;
  len = encodeButtons(blob, settings, 3);
  assert(decodeButtons(blob, len, restored, 64) == 3);
  assert(restored[0].targetChannel() == kNoChannel && restored[0].targetValue == 7);
  assert(restored[1].targetChannel() == 100);
  assert(restored[2].targetChannel() == 0);
  settings[2].targetValue = kNoChannel;
  len = encodeButtons(blob, settings, 3);
  assert(decodeButtons(blob, len, restored, 64) == 3);
  assert(restored[2].targetChannel() == kNoChannel);
  ButtonRecord full[kMaxButtons]{};
  for (uint8_t i = 0; i < kMaxButtons; ++i) {
    full[i].code.value = i;
    full[i].channel = 16 + i;
    memset(full[i].name, 'x', kNameBytes);
  }
  assert(encodeButtons(blob, full, kMaxButtons) == kMaxBlob);
  assert(decodeButtons(blob, kMaxBlob, restored, 64) == kMaxButtons);
  return 0;
}
