// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_TFT_ILI9341
#include "tft_ili9341.h"
#include "../io_expander/io_expander.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "../device/channel_manager.h"
#include <supla/control/button.h>
#include <supla/sensor/therm_hygro_press_meter.h>
#include "../device/gpio_board_profiles.h"
#include "../network/lan_config.h"
#include <Adafruit_ILI9341.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <driver/gpio.h>
#include <WiFi.h>
#include <SuplaDevice.h>
#include <supla/actions.h>
#include <supla/events.h>
#include <supla/clock/clock.h>
#include <supla/log_wrapper.h>
#include <supla/storage/config.h>

extern ChannelManager cm;

namespace {
constexpr uint16_t kBackground = 0x0000;
constexpr uint16_t kTile = 0x2947;
constexpr uint16_t kOfflineTile = 0x1082;
constexpr uint8_t kOfflineMode = 4;
constexpr uint16_t kBorder = 0x632C;
constexpr uint16_t kMuted = 0xAD96;
constexpr uint16_t kAccent = 0x35B8;
constexpr uint16_t kSelection = 0x1B4B;

struct __attribute__((packed)) TftConfigBlob {
  uint8_t versionAndLayout = 1;
  uint8_t rotation = 0;
};
static_assert(sizeof(TftConfigBlob) == 2, "Unexpected TFT configuration size");
TftConfigBlob tftConfig;
uint8_t screenOrder[MAX_FRAMES + 1] = {};
uint8_t screenOrderCount = 0;
uint8_t screenOrderRevision = 0;
bool saveTftConfig(const uint8_t* order, uint8_t count) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || count > MAX_FRAMES + 1) return false;
  char data[sizeof(TftConfigBlob) + MAX_FRAMES + 1];
  memcpy(data, &tftConfig, sizeof(tftConfig));
  memcpy(data + sizeof(tftConfig), order, count);
  if (!cfg->setBlob("tftConfig", data, sizeof(tftConfig) + count)) return false;
  cfg->saveWithDelay(1000);
  return true;
}
bool connectionIndicatorEnabled() {
  return !(tftConfig.rotation & 0x80);
}
uint8_t configuredTiles() {
  return (tftConfig.versionAndLayout & 0x30) == 0x10 ? 1 :
         (tftConfig.versionAndLayout & 0x30) == 0x20 ? 2 : 4;
}
uint8_t configuredClock() {
  return (tftConfig.versionAndLayout >> 6) & 3;
}
constexpr ChannelType pinTypes[] = {CHANNEL_SPI_MOSI, CHANNEL_SPI_SCK, CHANNEL_TFT_CS,
                                    CHANNEL_TFT_DC, CHANNEL_TFT_RST, CHANNEL_TFT_BL};

bool readTftPins(int8_t (&pins)[6]) {
  for (uint8_t i = 0; i < 6; i++) {
    pins[i] = -1;
    for (uint8_t j = 0; j < config.channelCount; j++) {
      if (channelBase(config.channels[j].type) != pinTypes[i])
        continue;
      if (pins[i] != -1 || config.channels[j].type != pinTypes[i] || config.channels[j].gpio < 0)
        return false;
      pins[i] = config.channels[j].gpio;
    }
    const int pin = pins[i];
    if (i == 5 && pin == -1)
      continue;
    if (!TftIli9341::validGpio(pinTypes[i], pin))
      return false;
    for (uint8_t j = 0; j < i; j++) {
      if (pins[j] == pin)
        return false;
    }
    for (uint8_t j = 0; j < config.channelCount; j++) {
      if (config.channels[j].type != CHANNEL_NONE && config.channels[j].gpio == pin &&
          config.channels[j].type != pinTypes[i])
        return false;
    }
  }
  return (tftConfig.rotation & 0x7C) == 0;
}
}

bool TftIli9341::gpioRoleAvailable(ChannelType type, int pin) {
  type = channelBase(type);
  if (type < CHANNEL_SPI_MOSI || type > CHANNEL_TFT_BL)
    return true;
  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].gpio != pin && channelBase(config.channels[i].type) == type)
      return false;
  }
  return true;
}

bool TftIli9341::validGpio(ChannelType type, int pin) {
  type = channelBase(type);
  if (type < CHANNEL_SPI_MOSI || type > CHANNEL_TFT_BL)
    return true;
  if (pin < 0 || pin >= GPIO_NUM_MAX || !GPIO_IS_VALID_OUTPUT_GPIO(pin) || Supla::Html::lanPinFunction(pin))
    return false;
#ifdef CONFIG_IDF_TARGET_ESP32
  if (pin >= 6 && pin <= 11)
    return false;
#endif
  for (size_t i = 0; i < gpioListSize; i++) {
    if (getGpioInfo(i).gpio == pin)
      return true;
  }
  return false;
}

void TftIli9341::collectScreens() {
  count = DisplayCommon::collectScreens(screens);
  uint8_t visible = 0;
  for (uint8_t i = 0; i < count; i++) {
    if (!DisplayCommon::isScreenHidden(screens[i].screenIndex))
      screens[visible++] = screens[i];
  }
  count = visible;
  if (clockMode == 1) {
    screens[count] = {};
    screens[count].kind = DisplayKind::Clock;
    screens[count].screenIndex = 255;
    ++count;
  }
  uint8_t placed = 0;
  for (uint8_t i = 0; i < screenOrderCount; ++i) {
    for (uint8_t j = placed; j < count; ++j) {
      const uint8_t id = screens[j].kind == DisplayKind::Clock ? MAX_FRAMES : screens[j].screenIndex;
      if (id != screenOrder[i]) continue;
      const auto screen = screens[j];
      for (uint8_t k = j; k > placed; --k) screens[k] = screens[k - 1];
      screens[placed++] = screen;
      break;
    }
  }
  orderRevision = screenOrderRevision;
  hiddenScreens = oledConfig.hiddenScreens;
}

void TftIli9341::onInit() {
  tilesPerPage = configuredTiles();
  clockMode = configuredClock();
  clockBarHeight = clockMode == 2 || connectionIndicatorEnabled() ? 24 : 0;
  if (!readTftPins(pins)) {
    SUPLA_LOG_ERROR("TFT: invalid, duplicate or occupied GPIO");
    return;
  }
  collectScreens();
  tft = new Adafruit_ILI9341(&SPI, pins[3], pins[2], pins[4]);
  SPI.begin(pins[1], -1, pins[0], pins[2]);
  tft->begin(20000000);
  tft->setRotation(tftConfig.rotation & 3);
  tft->fillScreen(kBackground);
  width = tft->width() / 2;
  height = (viewHeight() / 4) & ~7;
  if (pins[5] >= 0)
    pinMode(pins[5], OUTPUT);
  lastInput = lastFrame = millis();
  power(true);
  if (!SuplaDevice.getClock()) SuplaDevice.addClock(new Supla::Clock);
  bindButtons();
}

int16_t TftIli9341::viewHeight() const {
  return tft->height() - clockBarHeight;
}

void TftIli9341::drawClockBar() {
  if (!clockBarHeight) return;
  auto clock = SuplaDevice.getClock();
  const bool ready = clockMode == 2 && clock && clock->isReady();
  const uint16_t minute = ready ? clock->getHour() * 60 + clock->getMin() : 0xFFFF;
  const uint8_t status = connectionIndicatorEnabled() ? 4 |
      (WiFi.status() == WL_CONNECTED ? 1 : 0) |
      (SuplaDevice.getCurrentStatus() == STATUS_REGISTERED_AND_READY ? 2 : 0) : 0;
  if (clockMinute == minute && connectionState == status) return;
  char text[6];
  if (ready) snprintf(text, sizeof(text), "%02d:%02d", clock->getHour(), clock->getMin());
  else snprintf(text, sizeof(text), "--:--");
  tft->setFont(&FreeSans12pt7b);
  tft->setTextSize(1);
  tft->setTextWrap(false);
  int16_t x, y;
  uint16_t w, h;
  tft->getTextBounds(text, 0, 0, &x, &y, &w, &h);
  tft->fillRect(0, 0, tft->width(), clockBarHeight, kBackground);
  tft->setTextColor(ILI9341_WHITE);
  if (clockMode == 2) {
    tft->setCursor((tft->width() - w) / 2 - x, (clockBarHeight - h) / 2 - y);
    tft->print(text);
  }
  tft->setFont();
  tft->setTextWrap(true);
  if (status & 4) {
    const int16_t x = tft->width() - 44;
    const uint16_t wifiColor = status & 1 ? ILI9341_GREEN : kMuted;
    tft->fillRect(x, 14, 3, 4, wifiColor);
    tft->fillRect(x + 5, 10, 3, 8, wifiColor);
    tft->fillRect(x + 10, 6, 3, 12, wifiColor);
    if (!(status & 1)) tft->drawLine(x - 1, 4, x + 14, 20, ILI9341_RED);
    const uint16_t suplaColor = status & 2 ? ILI9341_GREEN : ILI9341_RED;
    tft->drawCircle(tft->width() - 14, 12, 8, suplaColor);
    tft->setTextColor(suplaColor);
    tft->setCursor(tft->width() - 16, 9);
    tft->print("S");
  }
  clockMinute = minute;
  connectionState = status;
}

void TftIli9341::power(bool on) {
  tft->sendCommand(on ? ILI9341_DISPON : ILI9341_DISPOFF);
  if (pins[5] >= 0)
    analogWrite(pins[5], on ? oledConfig.brightness : 0);
  enabled = on;
  if (on)
    lastFrame = millis();
}

int16_t TftIli9341::textWidth(const char* text, const uint8_t* font) {
  int16_t result = 0;
  const uint8_t first = pgm_read_byte(font + 2);
  const uint16_t chars = pgm_read_byte(font + 3);
  utf8win1250(0);
  for (const uint8_t* ch = reinterpret_cast<const uint8_t*>(text); *ch && *ch != '\n'; ch++) {
    const uint8_t code = static_cast<uint8_t>(utf8win1250(*ch));
    if (code >= first && code - first < chars)
      result += pgm_read_byte(font + 4 + (code - first) * 4 + 3);
  }
  utf8win1250(0);
  return result;
}

void TftIli9341::drawText(int16_t y, const char* text, const uint8_t* font, int16_t left, int16_t available) {
  if (available < 0 || available > width - left - 4)
    available = width - left - 4;
  const uint8_t first = pgm_read_byte(font + 2);
  const uint16_t chars = pgm_read_byte(font + 3);
  const uint8_t glyphHeight = pgm_read_byte(font + 1);
  const uint8_t pages = (glyphHeight + 7) / 8;
  uint8_t fitted[96];
  uint8_t length = 0;
  int16_t measured = 0;
  bool truncated = false;
  utf8win1250(0);
  for (const uint8_t* ch = reinterpret_cast<const uint8_t*>(text); *ch && *ch != '\n'; ch++) {
    const uint8_t code = static_cast<uint8_t>(utf8win1250(*ch));
    if (code < first || code - first >= chars)
      continue;
    const uint8_t advance = pgm_read_byte(font + 4 + (code - first) * 4 + 3);
    if (measured + advance > available || length >= sizeof(fitted) - 3) {
      truncated = true;
      break;
    }
    fitted[length++] = code;
    measured += advance;
  }
  utf8win1250(0);
  if (truncated) {
    const uint8_t dot = pgm_read_byte(font + 4 + ('.' - first) * 4 + 3);
    for (; length && measured + dot * 3 > available; length--)
      measured -= pgm_read_byte(font + 4 + (fitted[length - 1] - first) * 4 + 3);
    for (uint8_t i = 0; i < 3 && measured + dot <= available; i++) {
      fitted[length++] = '.';
      measured += dot;
    }
  }
  int16_t x = left + (available - measured) / 2;
  for (uint8_t ch = 0; ch < length; ch++) {
    const uint8_t code = fitted[ch];
    const uint8_t* entry = font + 4 + (code - first) * 4;
    const uint16_t offset = (pgm_read_byte(entry) << 8) | pgm_read_byte(entry + 1);
    const uint8_t bytes = pgm_read_byte(entry + 2);
    const uint8_t glyphWidth = pgm_read_byte(entry + 3);
    if (offset != 0xFFFF) {
      const uint8_t* pixels = font + 4 + chars * 4 + offset;
      for (uint16_t i = 0; i < bytes; i++) {
        const int16_t px = x + i / pages;
        const uint8_t bits = pgm_read_byte(pixels + i);
        for (uint8_t bit = 0; bit < 8; bit++) {
          const int16_t py = y + (i % pages) * 8 + bit;
          if ((bits & (1U << bit)) && px >= left && px < left + available && py >= 4 && py < height - 4)
            scratch[px + (py / 8) * width] |= 1U << (py & 7);
        }
      }
    }
    x += glyphWidth;
  }
}

void TftIli9341::drawTile(uint8_t mode) {
  if (rowModes[row] == mode)
    return;
  rowModes[row] = mode;
  valid[row] = false;
  nativeValues &= ~(1U << row);
  iconValid[row] = false;
  if (gridLayout) {
    const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
    const uint8_t column = row % columns;
    const uint8_t line = row / columns;
    const int16_t left = column == 0 ? 8 : 4;
    const int16_t right = column + 1 == columns ? 8 : 4;
    const int16_t top = line == 0 ? 8 : 4;
    const int16_t bottom = line + 1 == rows ? 8 : 4;
    tft->fillRoundRect(column * (tft->width() / columns) + left,
                       clockBarHeight + line * (viewHeight() / rows) + top,
                       tft->width() / columns - left - right,
                       viewHeight() / rows - top - bottom, 10, mode == kOfflineMode ? kOfflineTile : kTile);
    tft->drawRoundRect(column * (tft->width() / columns) + left,
                       clockBarHeight + line * (viewHeight() / rows) + top,
                       tft->width() / columns - left - right,
                       viewHeight() / rows - top - bottom, 10,
                       mode == kOfflineMode ? kTile : 0x426A);
    return;
  }
  tft->drawRoundRect(6, clockBarHeight + row * (viewHeight() / 2) + 6, width * 2 - 12, height * 2 - 12, 8,
                     mode == 1 ? kAccent : kBorder);
}

void TftIli9341::drawIcon(const oledStruct& screen, bool active) {
  const bool offline = rowModes[row] == kOfflineMode;
  const uint16_t background = offline ? kOfflineTile : kTile;
  uint8_t icon = screen.kind == DisplayKind::Clock ? 9 : 0;
  if (screen.channel) {
    switch (screen.channel->getChannelType()) {
      case SUPLA_CHANNELTYPE_THERMOMETER: icon = 1; break;
      case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR:
        icon = screen.kind == DisplayKind::Humidity ? 2 : 1;
        break;
      case SUPLA_CHANNELTYPE_HUMIDITYSENSOR: icon = 2; break;
      case SUPLA_CHANNELTYPE_PRESSURESENSOR: icon = 3; break;
      case SUPLA_CHANNELTYPE_DISTANCESENSOR: icon = 4; break;
      case SUPLA_CHANNELTYPE_ELECTRICITY_METER: icon = 5; break;
      case SUPLA_CHANNELTYPE_HVAC: icon = 6; break;
      case SUPLA_CHANNELTYPE_RELAY: icon = 7; break;
      case SUPLA_CHANNELTYPE_SENSORNO: icon = 8; break;
      default: break;
    }
  }
  const uint16_t color = offline ? kBorder : icon == 7 || icon == 8 ? (active ? ILI9341_GREEN : kMuted) :
                         icon == 1 || icon == 6 ? (active ? ILI9341_ORANGE : ILI9341_DARKGREY) :
                         icon == 2 ? 0x349F : icon == 4 ? 0xA55F : icon == 5 ? ILI9341_YELLOW : kAccent;
  const uint32_t key = (uint32_t(icon) << 16) | color;
  if (iconValid[row] && iconKeys[row] == key)
    return;
  iconKeys[row] = key;
  iconValid[row] = true;
  if (gridLayout) {
    const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
    const int16_t x = (row % columns) * (tft->width() / columns) +
                      (tilesPerPage == 1 ? 40 : tilesPerPage == 2 ? 28 : width * pixelScale / 2);
    const int16_t y = clockBarHeight + (row / columns) * (viewHeight() / rows) +
                      (tilesPerPage != 4 ? height * pixelScale / 2 - 20 : row < 2 ? 6 : 2);
    if (tilesPerPage != 4)
      tft->fillRect(x - 20, y - 8, 40, 56, background);
    else
      tft->fillRect(x - 16, y + 8, 32, 28, background);
    if (tilesPerPage != 4 && (icon == 1 || icon == 2)) {
      if (icon == 1) {
        tft->drawRoundRect(x - 6, y - 6, 12, 32, 6, color);
        tft->drawRoundRect(x - 5, y - 5, 10, 30, 5, color);
        tft->drawCircle(x, y + 36, 10, color);
        tft->drawCircle(x, y + 36, 9, color);
        tft->fillRect(x - 1, y + 8, 3, 29, color);
        tft->fillCircle(x, y + 36, 4, color);
        tft->drawFastHLine(x + 9, y + 2, 7, color);
        tft->drawFastHLine(x + 9, y + 14, 5, color);
      } else {
        tft->drawCircle(x, y + 26, 16, color);
        tft->drawCircle(x, y + 26, 15, color);
        tft->fillRect(x - 17, y + 9, 35, 17, background);
        tft->drawLine(x, y - 4, x - 16, y + 26, color);
        tft->drawLine(x - 1, y - 3, x - 15, y + 26, color);
        tft->drawLine(x, y - 4, x + 16, y + 26, color);
        tft->drawLine(x + 1, y - 3, x + 15, y + 26, color);
        tft->drawLine(x + 7, y + 27, x + 3, y + 34, color);
        tft->drawLine(x + 6, y + 27, x + 2, y + 34, color);
      }
      return;
    }
    switch (icon) {
      case 1:
        tft->drawRoundRect(x - 3, y + 8, 6, 16, 3, color);
        tft->drawCircle(x, y + 27, 5, color);
        tft->drawFastVLine(x, y + 15, 10, color);
        tft->drawFastHLine(x + 5, y + 12, 4, color);
        tft->drawFastHLine(x + 5, y + 18, 3, color);
        break;
      case 2:
        tft->drawCircle(x, y + 23, 8, color);
        tft->fillRect(x - 9, y + 14, 19, 9, background);
        tft->drawLine(x, y + 8, x - 8, y + 23, color);
        tft->drawLine(x, y + 8, x + 8, y + 23, color);
        tft->drawLine(x + 3, y + 24, x + 1, y + 27, color);
        break;
      case 3:
        tft->drawCircle(x, y + 20, 11, color);
        tft->drawLine(x, y + 20, x + 6, y + 14, color);
        tft->fillCircle(x, y + 20, 2, color);
        tft->drawFastHLine(x - 5, y + 27, 10, color);
        break;
      case 4:
        tft->drawRoundRect(x - 13, y + 13, 26, 14, 2, color);
        for (uint8_t i = 0; i < 4; ++i)
          tft->drawFastVLine(x - 9 + i * 6, y + 13, i & 1 ? 5 : 8, color);
        break;
      case 5:
        tft->drawLine(x + 2, y + 8, x - 9, y + 22, color);
        tft->drawLine(x - 9, y + 22, x + 1, y + 22, color);
        tft->drawLine(x + 1, y + 22, x - 2, y + 32, color);
        tft->drawLine(x - 2, y + 32, x + 10, y + 17, color);
        tft->drawLine(x + 10, y + 17, x, y + 17, color);
        tft->drawLine(x, y + 17, x + 2, y + 8, color);
        break;
      case 7:
        tft->fillCircle(x, y + 20, 9, color);
        break;
      case 8:
        tft->drawRoundRect(x - 11, y + 9, 22, 22, 4, color);
        if (active) {
          tft->drawLine(x - 6, y + 20, x - 1, y + 25, color);
          tft->drawLine(x - 1, y + 25, x + 7, y + 15, color);
        } else tft->drawFastHLine(x - 5, y + 20, 10, color);
        break;
      case 9:
        tft->drawCircle(x, y + 20, 11, color);
        tft->drawFastVLine(x, y + 13, 8, color);
        tft->drawLine(x, y + 20, x + 6, y + 24, color);
        break;
      default:
        tft->drawCircle(x, y + 20, 10, color);
        tft->drawFastVLine(x, y + 16, 10, color);
        tft->fillCircle(x, y + 12, 1, color);
        break;
    }
    return;
  }
  const int16_t y = clockBarHeight + row * (viewHeight() / 2);
  tft->fillRect(8, y + 8, 40, 40, background);
  switch (icon) {
    case 1:
    case 6:
      tft->drawRoundRect(24, y + 14, 8, 22, 4, color);
      tft->fillCircle(28, y + 36, 6, color);
      tft->drawFastVLine(28, y + 20, 14, color);
      if (icon == 6) {
        tft->drawFastHLine(35, y + 19, 8, color);
        tft->drawFastVLine(39, y + 15, 9, color);
      }
      break;
    case 2:
      tft->fillTriangle(28, y + 13, 17, y + 30, 39, y + 30, color);
      tft->fillCircle(28, y + 31, 11, color);
      tft->drawLine(23, y + 30, 23, y + 35, background);
      break;
    case 3:
      tft->drawCircle(28, y + 28, 12, color);
      tft->drawLine(28, y + 28, 35, y + 20, color);
      tft->fillCircle(28, y + 28, 2, color);
      tft->drawFastHLine(21, y + 36, 14, color);
      break;
    case 4:
      tft->drawRoundRect(15, y + 20, 26, 16, 2, color);
      for (uint8_t i = 0; i < 4; i++)
        tft->drawFastVLine(20 + i * 6, y + 20, i & 1 ? 5 : 8, color);
      break;
    case 5:
      tft->fillTriangle(30, y + 13, 18, y + 30, 29, y + 30, color);
      tft->fillTriangle(26, y + 27, 38, y + 27, 25, y + 43, color);
      break;
    case 7:
    case 8:
      tft->drawCircle(28, y + 28, 12, color);
      if (active) tft->fillCircle(28, y + 28, 7, color);
      else tft->drawFastHLine(21, y + 28, 14, color);
      break;
    default:
      tft->drawCircle(28, y + 28, 11, color);
      tft->fillCircle(28, y + 28, 3, color);
      tft->drawFastHLine(21, y + 36, 14, color);
      break;
  }
}

bool TftIli9341::drawValue(const char* value, const char* unit) {
  const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
  const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
  const bool stacked = tilesPerPage == 2;
  const bool single = tilesPerPage == 1;
  const int16_t valueTop = single ? height / 2 - 2 : stacked ? 24 : 18;
  const int16_t left = (row % columns) * (tft->width() / columns) + (single ? 20 : stacked ? 28 : 4) * pixelScale;
  const int16_t top = clockBarHeight + (row / columns) * (viewHeight() / rows) + valueTop * pixelScale +
                      (tilesPerPage == 4 && row < 2 ? 4 : 0);
  const int16_t availableWidth = (width - (single ? 24 : stacked ? 37 : 8)) * pixelScale;
  const int16_t areaHeight = (single ? height - 4 - valueTop : height - (stacked ? 28 : 35)) * pixelScale - 2;
  const int16_t availableHeight = areaHeight < 42 ? areaHeight : 42;
  const bool degree = static_cast<uint8_t>(unit[0]) == 0xC2 && static_cast<uint8_t>(unit[1]) == 0xB0;
  const char* suffix = degree ? unit + 2 : unit;
  int16_t vx, vy, ux, uy;
  uint16_t vw, vh, uw, uh;
  tft->setTextSize(1);
  tft->setTextWrap(false);
  tft->setFont(&FreeSans12pt7b);
  tft->getTextBounds(suffix, 0, 0, &ux, &uy, &uw, &uh);
  if (!suffix[0]) ux = uy = 0;
  const int16_t unitWidth = uw + (degree ? 8 : 0);
  const int16_t gap = unit[0] ? 8 : 0;
  const GFXfont* font = &FreeSans18pt7b;
  tft->setFont(font);
  tft->getTextBounds(value, 0, 0, &vx, &vy, &vw, &vh);
  if (vw + gap + unitWidth > availableWidth || vh > availableHeight) {
    font = &FreeSans12pt7b;
    tft->setFont(font);
    tft->getTextBounds(value, 0, 0, &vx, &vy, &vw, &vh);
  }
  const int16_t minY = unit[0] && uy < vy ? uy : vy;
  const int16_t maxY = unit[0] && uy + int16_t(uh) > vy + int16_t(vh) ? uy + int16_t(uh) : vy + int16_t(vh);
  if (vw + gap + unitWidth > availableWidth || maxY - minY > availableHeight) {
    tft->setFont();
    tft->setTextWrap(true);
    return false;
  }
  uint32_t hash = 2166136261UL;
  for (const char* p = value; *p; ++p) hash = (hash ^ uint8_t(*p)) * 16777619UL;
  hash = (hash ^ 0xFF) * 16777619UL;
  for (const char* p = unit; *p; ++p) hash = (hash ^ uint8_t(*p)) * 16777619UL;
  if (!(nativeValues & (1U << row)) || valueHashes[row] != hash) {
    const int16_t bandTop = top + (areaHeight - availableHeight) / 2;
    const int16_t x = left + (availableWidth - vw - gap - unitWidth) / 2;
    const int16_t baseline = bandTop + (availableHeight - (maxY - minY)) / 2 - minY;
    const bool previouslyNative = nativeValues & (1U << row);
    tft->fillRect(left, previouslyNative ? bandTop : top, availableWidth,
                   previouslyNative ? availableHeight : areaHeight, kTile);
    tft->setTextColor(ILI9341_WHITE);
    tft->setCursor(x - vx, baseline);
    tft->print(value);
    tft->setFont(&FreeSans12pt7b);
    const uint16_t unitColor = iconValid[row] ? uint16_t(iconKeys[row]) : kMuted;
    tft->setTextColor(unitColor);
    const int16_t unitX = x + vw + gap;
    if (degree) tft->drawCircle(unitX + 2, baseline + uy + 3, 2, unitColor);
    tft->setCursor(unitX + (degree ? 8 : 0) - ux, baseline);
    tft->print(suffix);
    valueHashes[row] = hash;
  }
  nativeValues |= 1U << row;
  tft->setFont();
  tft->setTextWrap(true);
  return true;
}

void TftIli9341::drawScreen(const oledStruct& screen) {
  char name[24];
  const char* title = screen.screenIndex < OLED_MAX_FRAMES ? oledConfig.text[screen.screenIndex] : "";
  if (!title[0]) {
    if (screen.kind == DisplayKind::Clock) snprintf(name, sizeof(name), "Zegar");
    else snprintf(name, sizeof(name), "Channel #%d", screen.channelSensor);
    title = name;
  }
  if (!gridLayout)
    drawText(height < 56 ? 4 : 7, title, ArialMT_Win1250_Plain_10, 26);
#ifdef SUPLA_HVAC
  if (rowModes[row] != kOfflineMode && screen.kind == DisplayKind::Thermostat && screen.hvac) {
    DisplayThermostat reading;
    DisplayCommon::readThermostat(screen.hvac, reading);
    drawIcon(screen, reading.active);
    char mode[48];
    snprintf(mode, sizeof(mode), "%s %s  now/set", reading.modeText, reading.weekly ? "P" : "M");
    drawText(height < 56 ? 17 : 20, mode, ArialMT_Win1250_Plain_10, 26);
    char values[40];
    char current[16], setpoint[16];
    getTempString(reading.current, current, sizeof(current));
    getTempString(reading.setpoint == INT16_MIN ? TEMPERATURE_NOT_AVAILABLE : reading.setpoint * 0.01f, setpoint, sizeof(setpoint));
    snprintf(values, sizeof(values), "%s / %s \xC2\xB0" "C", current, setpoint);
    const uint8_t* font = height >= 64 && textWidth(values, ArialMT_Win1250_Plain_24) <= width - 8 ?
                          ArialMT_Win1250_Plain_24 : ArialMT_Win1250_Plain_16;
    if (textWidth(values, font) > width - 8)
      font = ArialMT_Win1250_Plain_10;
    if (height < 56) font = ArialMT_Win1250_Plain_10;
    drawText(height - 4 - pgm_read_byte(font + 1), values, font);
    return;
  }
#endif
  DisplayReading reading;
  if (rowModes[row] == kOfflineMode) reading.error = "OFFLINE";
  else if (screen.kind == DisplayKind::Clock) reading.available = true;
  else DisplayCommon::readScreen(screen, reading);
  const bool stateScreen = screen.kind == DisplayKind::Relay || screen.kind == DisplayKind::Binary;
  drawIcon(screen, !stateScreen || reading.numbers[0] != 0);
  const char* unit = "";
  uint8_t precision = 1;
  switch (screen.kind) {
    case DisplayKind::Temperature: unit = "\xC2\xB0" "C"; break;
    case DisplayKind::Humidity: unit = "%"; break;
    case DisplayKind::Pressure: unit = "hPa"; precision = 0; break;
    case DisplayKind::Distance: unit = "m"; precision = 2; break;
    case DisplayKind::Voltage: unit = "V"; precision = reading.count == 1 ? 0 : 1; break;
    case DisplayKind::Current: unit = "A"; break;
    case DisplayKind::Power: unit = "W"; break;
    default: break;
  }
  char text[3][16] = {};
  for (uint8_t i = 0; i < reading.count; ++i) {
    if (screen.kind == DisplayKind::Clock) {
      auto clock = SuplaDevice.getClock();
      if (clock && clock->isReady())
        snprintf(text[i], sizeof(text[i]), "%02d:%02d", clock->getHour(), clock->getMin());
      else strlcpy(text[i], "--:--", sizeof(text[i]));
    }
    else if (reading.error)
      strlcpy(text[i], reading.error, sizeof(text[i]));
    else if (!reading.available)
      strlcpy(text[i], screen.kind == DisplayKind::Temperature ? "--.-" : "-1", sizeof(text[i]));
    else if (stateScreen)
      strlcpy(text[i], screen.kind == DisplayKind::Relay ? (reading.numbers[0] ? "ON" : "OFF") :
                                                       (reading.numbers[0] ? "ACTIVE" : "INACTIVE"), sizeof(text[i]));
    else
      snprintf(text[i], sizeof(text[i]), "%.*f", precision, reading.numbers[i]);
  }
  if (reading.error)
    unit = "";
  char value[64];
  if (reading.count == 3)
    snprintf(value, sizeof(value), "%s / %s / %s %s", text[0], text[1], text[2], unit);
  else
    snprintf(value, sizeof(value), "%s%s%s", text[0], unit[0] ? " " : "", unit);
  if (gridLayout) {
    const bool stacked = tilesPerPage == 2;
    const bool single = tilesPerPage == 1;
    const int16_t labelY = single ? height / 2 - 20 : stacked ? 7 : height - 4 - pgm_read_byte(ArialMT_Win1250_Plain_10 + 1);
    const int16_t valueTop = single ? labelY + 18 : stacked ? 24 : 18;
    const int16_t left = single ? 20 : stacked ? 28 : 4;
    const int16_t availableWidth = width - left - (stacked ? 9 : 4);
    if (reading.available && !reading.error && reading.count == 1 && !stateScreen && drawValue(text[0], unit)) {
      drawText(labelY, title, ArialMT_Win1250_Plain_10, left, availableWidth);
      return;
    }
    if (nativeValues & (1U << row)) valid[row] = false;
    nativeValues &= ~(1U << row);
    const int16_t availableHeight = single || stacked ? height - 4 - valueTop : labelY - (clockBarHeight ? 18 : 20);
    const uint8_t* font = ArialMT_Win1250_Plain_24;
    if (textWidth(value, font) > availableWidth || pgm_read_byte(font + 1) > availableHeight)
      font = ArialMT_Win1250_Plain_16;
    if (textWidth(value, font) > availableWidth || pgm_read_byte(font + 1) > availableHeight)
      font = ArialMT_Win1250_Plain_10;
    drawText(valueTop + (availableHeight - pgm_read_byte(font + 1)) / 2, value, font, left, availableWidth);
    drawText(labelY, title, ArialMT_Win1250_Plain_10, left, availableWidth);
    return;
  }
  const uint8_t* font = ArialMT_Win1250_Plain_24;
  if (textWidth(value, font) > width - 8 || pgm_read_byte(font + 1) > height - 28)
    font = ArialMT_Win1250_Plain_16;
  if (textWidth(value, font) > width - 8)
    font = ArialMT_Win1250_Plain_10;
  drawText(24 + (height - 28 - pgm_read_byte(font + 1)) / 2, value, font);
}

void TftIli9341::drawPanel() {
  const char* title;
  const char* value;
  const char* hint;
  getPanelText(title, value, hint);
  drawText(height >= 64 ? 6 : 4, title, height >= 64 ? ArialMT_Win1250_Plain_16 : ArialMT_Win1250_Plain_10);
  const uint8_t* font = height >= 64 ? ArialMT_Win1250_Plain_24 : ArialMT_Win1250_Plain_16;
  if (height < 56) font = ArialMT_Win1250_Plain_10;
  if (textWidth(value, font) > width - 8)
    font = ArialMT_Win1250_Plain_10;
  drawText(height >= 64 ? 30 : height < 56 ? 17 : 19, value, font);
  drawText(height - 17, hint, ArialMT_Win1250_Plain_10);
}

uint8_t TftIli9341::pageSize(uint8_t frame) const {
  if (frame >= count) return 0;
  if (screens[frame].kind == DisplayKind::Thermostat) return 1;
  uint8_t size = 0;
  for (uint8_t i = frame; i < count && size < tilesPerPage; ++i) {
    if (screens[i].kind == DisplayKind::Thermostat) break;
    ++size;
  }
  return size;
}

void TftIli9341::changePage(int direction) {
  if (!count) return;
  uint8_t previous = 0;
  for (uint8_t frame = 0; frame < count; frame += pageSize(frame)) {
    if (frame > currentFrame) break;
    if (direction > 0 && currentFrame < frame + pageSize(frame)) {
      currentFrame = (frame + pageSize(frame)) % count;
      lastFrame = millis();
      return;
    }
    if (frame < currentFrame) previous = frame;
  }
  if (currentFrame == 0) {
    for (uint8_t frame = 0; frame < count; frame += pageSize(frame)) previous = frame;
  }
  currentFrame = previous;
  lastFrame = millis();
}

void TftIli9341::drawRow() {
  memset(scratch, 0, sizeof(scratch));
  const bool rotationChanged = tft->getRotation() != (tftConfig.rotation & 3);
  if (rotationChanged)
    tft->setRotation(tftConfig.rotation & 3);
  const bool layoutChanged = rotationChanged || tilesPerPage != configuredTiles() ||
      height != ((viewHeight() / ((gridLayout && tilesPerPage == 1 ? 1 : 2) * pixelScale)) & ~7);
  if (layoutChanged) {
    tilesPerPage = configuredTiles();
    for (uint8_t frame = 0; frame < count; frame += pageSize(frame)) {
      if (currentFrame < frame + pageSize(frame)) {
        currentFrame = frame;
        break;
      }
    }
    lastFrame = millis();
  }
  const bool configMode = SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE;
  const bool panel = panelState != PanelState::Browse && panelState != PanelState::Screens;
  const bool grid = !configMode && !panel && count && screens[currentFrame].kind != DisplayKind::Thermostat;
  if (grid != gridLayout || layoutChanged) {
    gridLayout = grid;
    row = 0;
    pixelScale = gridLayout && tilesPerPage == 1 ? 4 : 2;
    const uint8_t columns = gridLayout && tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = gridLayout && tilesPerPage == 1 ? 1 : 2;
    width = tft->width() / (columns * pixelScale);
    height = (viewHeight() / (rows * pixelScale)) & ~7;
    for (uint8_t i = 0; i < 4; ++i) {
      valid[i] = iconValid[i] = false;
      rowModes[i] = 255;
    }
    nativeValues = 0;
    tft->fillScreen(kBackground);
    clockMinute = 0xFFFE;
  }
  if (row == 0) firstFrame = currentFrame;
  const bool populated = count && row < pageSize(firstFrame);
  const bool offline = !configMode && !panel && populated &&
                       screens[firstFrame + row].channel &&
                       !screens[firstFrame + row].channel->isStateOnline();
  drawTile(configMode ? 2 : panel ? 1 : populated ? (offline ? kOfflineMode : 0) : 3);
  if (configMode) {
    if (row == 0) {
      drawText(5, "Configuration mode", ArialMT_Win1250_Plain_10);
      drawText(height < 56 ? 18 : height - 34, WiFi.softAPSSID().c_str(), ArialMT_Win1250_Plain_10);
      drawText(height - 17, "192.168.4.1", ArialMT_Win1250_Plain_10);
    }
  }
  else if (panel) {
    if (row == 0)
      drawPanel();
  }
  else if (count) {
    if (populated)
      drawScreen(screens[firstFrame + row]);
  }
  else if (row == 0) {
    drawText(height / 2, "SUPLA", ArialMT_Win1250_Plain_16);
  }
  queueRow();
  drawClockBar();
  row = (row + 1) % (gridLayout ? tilesPerPage : 2);
}

void TftIli9341::queueRow() {
  uint32_t hash = 2166136261UL;
  for (uint16_t i = 0; i < width * height / 8; i++)
    hash = (hash ^ scratch[i]) * 16777619UL;
  if (valid[row] && hashes[row] == hash)
    return;
  hashes[row] = hash;
  valid[row] = true;
  pendingRow = row;
  scanLine = 4;
  pending = true;
}

bool TftIli9341::flush() {
  if (!pending)
    return false;
  uint16_t pixels[320];
  tft->startWrite();
  const uint16_t end = scanLine + 4 < height - 4 ? scanLine + 4 : height - 4;
  for (; scanLine < end; scanLine++) {
    const bool selected = rowModes[pendingRow] == 1 && pendingRow == 0 &&
                          scanLine >= (height >= 64 ? 29 : 19) && scanLine < height - 17;
    const bool offline = rowModes[pendingRow] == kOfflineMode;
    const uint16_t background = offline ? kOfflineTile : selected ? kSelection : kTile;
    const bool stacked = gridLayout && tilesPerPage == 2;
    const bool single = gridLayout && tilesPerPage == 1;
    const uint16_t valueTop = single ? height / 2 - 2 : 24;
    const uint16_t foreground = offline ? kBorder : selected ? kAccent : single || stacked ? (scanLine < valueTop ? kMuted : ILI9341_WHITE) : gridLayout ?
        (scanLine >= height - 17 ? kMuted : ILI9341_WHITE) : scanLine < 24 ? kMuted : ILI9341_WHITE;
    if (gridLayout && !single && !stacked && scanLine < 18) continue;
    if (gridLayout && (nativeValues & (1U << pendingRow)) &&
        (single || stacked ? scanLine >= valueTop : scanLine < height - 17)) continue;
    const uint16_t left = single ? 20 : stacked ? 28 : !gridLayout && (rowModes[pendingRow] == 0 || offline) && scanLine < 24 ? 24 : 4;
    const uint16_t right = width - (stacked ? 9 : 4);
    const uint16_t lineWidth = (right - left) * pixelScale;
    for (uint16_t x = left; x < right; x++) {
      const bool on = scratch[x + (scanLine / 8) * width] & (1U << (scanLine & 7));
      for (uint8_t i = 0; i < pixelScale; ++i)
        pixels[(x - left) * pixelScale + i] = on ? foreground : background;
    }
    const uint8_t columns = gridLayout && tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = gridLayout && tilesPerPage == 1 ? 1 : 2;
    const uint16_t y = clockBarHeight + (pendingRow / columns) * (viewHeight() / rows) + scanLine * pixelScale +
                       (gridLayout && tilesPerPage == 4 && pendingRow < 2 ? 4 : 0);
    const uint16_t x = (pendingRow % columns) * (tft->width() / columns) + left * pixelScale;
    tft->setAddrWindow(x, y, lineWidth, pixelScale);
    for (uint8_t i = 0; i < pixelScale; ++i)
      tft->writePixels(pixels, lineWidth);
  }
  tft->endWrite();
  pending = scanLine < height - 4;
  return true;
}

void TftIli9341::iterateAlways() {
  if (!tft || flush())
    return;
  const uint8_t barHeight = configuredClock() == 2 || connectionIndicatorEnabled() ? 24 : 0;
  if (hiddenScreens != oledConfig.hiddenScreens || clockMode != configuredClock() ||
      clockBarHeight != barHeight || orderRevision != screenOrderRevision) {
    clockMode = configuredClock();
    clockBarHeight = barHeight;
    collectScreens();
    currentFrame = firstFrame = row = 0;
    panelState = PanelState::Browse;
    panelActive = panelConfirm = panelError = false;
#ifdef SUPLA_HVAC
    panelHvac = nullptr;
#endif
    nativeValues = 0;
    for (uint8_t i = 0; i < 4; ++i) {
      valid[i] = iconValid[i] = false;
      rowModes[i] = 255;
    }
    lastFrame = millis();
    tft->fillScreen(kBackground);
    clockMinute = 0xFFFE;
  }
  const uint32_t now = millis();
  if (panelActive && now - panelLastInput >= 15000) {
    panelState = PanelState::Browse;
    panelActive = panelConfirm = panelError = false;
  }
  if (now - lastDraw < (gridLayout ? 500U / tilesPerPage : 250U))
    return;
  lastDraw = now;
  const bool configMode = SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE;
  if (configMode) {
    panelState = PanelState::Browse;
    panelActive = false;
    if (!enabled)
      power(true);
  }
  else if (!panelActive && oledConfig.backlightTime && now - lastInput >= uint32_t(oledConfig.backlightTime) * 1000 && enabled) {
    power(false);
  }
  if (!enabled)
    return;
  if (!configMode && row == 0 && !panelActive && count && oledConfig.screenTime && now - lastFrame >= uint32_t(oledConfig.screenTime) * 1000) {
    changePage(1);
  }
  drawRow();
}

void TftIli9341::handleAction(int event, int action) {
  if (!tft)
    return;
  if (action >= DISPLAY_PANEL_MINUS && action <= DISPLAY_PANEL_OK_SHORT) {
    if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE)
      return;
    if (!enabled) {
      power(true);
      lastInput = millis();
      return;
    }
    handlePanelAction(event, action);
    power(true);
    lastInput = millis();
    return;
  }
  if (action == DISPLAY_NEXT_FRAME && count) {
    changePage(1);
    return;
  }
#ifdef SUPLA_HVAC
  auto hvac = currentFrame < count ? screens[currentFrame].hvac : nullptr;
  if (hvac && (action == Supla::DECREASE_TEMPERATURE || action == Supla::INCREASE_TEMPERATURE ||
               action == Supla::TOGGLE || action == Supla::TOGGLE_MANUAL_WEEKLY_SCHEDULE_MODES))
    hvac->handleAction(0, action);
#endif
}

void TftIli9341::sendOption(Supla::WebSender* sender) {
  sender->selectOption(TFT_ILI9341_2_8, "ILI9341 2.8 SPI", oledConfig.type == TFT_ILI9341_2_8);
}

void TftIli9341::sendConfig(Supla::WebSender* sender) {
  auto spi = sender->tag("fieldset");
  spi.attr("id", "tft_spi").attr("style", "border:0;padding:0;margin:0").close();
  sender->labeledField("tft_rotation", "Orientation", [&]() {
    sender->selectInput("tft_rotation", "tft_rotation", [&]() {
      sender->selectOption(0, "0° - Portrait", (tftConfig.rotation & 3) == 0);
      sender->selectOption(1, "90° - Landscape", (tftConfig.rotation & 3) == 1);
      sender->selectOption(2, "180° - Portrait inverted", (tftConfig.rotation & 3) == 2);
      sender->selectOption(3, "270° - Landscape inverted", (tftConfig.rotation & 3) == 3);
    });
  });
  sender->labeledField("tft_layout", "Layout", [&]() {
    sender->selectInput("tft_layout", "tft_layout", [&]() {
      sender->selectOption(1, "1 large tile", configuredTiles() == 1);
      sender->selectOption(2, "2 tiles - stacked", configuredTiles() == 2);
      sender->selectOption(4, "4 tiles - 2 x 2", configuredTiles() == 4);
    });
  });
  sender->labeledField("tft_clock", "Clock", [&]() {
    sender->selectInput("tft_clock", "tft_clock", [&]() {
      sender->selectOption(0, "Off", configuredClock() == 0);
      sender->selectOption(1, "Tile", configuredClock() == 1);
      sender->selectOption(2, "Fixed top bar", configuredClock() == 2);
    });
  });
  sender->labeledField("tft_connection", "Connection indicator", [&]() {
    sender->selectInput("tft_connection", "tft_connection", [&]() {
      sender->selectOption(1, "Show Wi-Fi / SUPLA status", connectionIndicatorEnabled());
      sender->selectOption(0, "Hide", !connectionIndicatorEnabled());
    });
  });
  sender->tag("p").body("Layout, clock and connection indicator changes apply after saving. Orientation changes require a restart.");
  sender->tag("p").body("Assign SPI MOSI/SCK and TFT CS/DC/RST in GPIO Parameters. "
                         "Assign TFT BL only when the ESP32 controls the backlight; otherwise power the backlight separately.");
  spi.end();
  sender->tag("script").body([&]() {
    sender->send("(()=>{const t=document.getElementById('oled_type'),s=document.getElementById('tft_spi');"
                 "const u=()=>{s.hidden=t.value!='4';s.disabled=s.hidden};t.addEventListener('change',u);u()})()");
  });
}

void TftIli9341::sendScreenOrder(Supla::WebSender* sender) {
  char value[34] = {};
  size_t used = 0;
  for (uint8_t i = 0; i < screenOrderCount; ++i)
    used += snprintf(value + used, sizeof(value) - used, "%s%u", i ? "," : "", screenOrder[i] + 1);
  sender->labeledField("tft_order", "Screen order", [&]() {
    sender->textInput("tft_order", "tft_order", value);
  });
  sender->tag("p").body("Enter screen numbers separated by commas, e.g. 3,1,2. "
                         "Unlisted screens follow in their default order. Clock tile: 11. Leave empty for default order.");
}

bool TftIli9341::handleConfig(const char* key, const char* value) {
  if (strcmp(key, "tft_order") == 0) {
    if (oledConfig.type != TFT_ILI9341_2_8) return false;
    uint8_t data[MAX_FRAMES + 2] = {1};
    uint8_t count = 0;
    const char* cursor = value;
    for (; *cursor && count < MAX_FRAMES + 1; ++count) {
      char* end = nullptr;
      const long number = strtol(cursor, &end, 10);
      if (end == cursor || number < 1 || number > MAX_FRAMES + 1) return false;
      for (uint8_t i = 0; i < count; ++i) if (data[i + 1] == number - 1) return false;
      data[count + 1] = number - 1;
      for (; *end == ' '; ++end) {}
      if (*end && *end != ',') return false;
      cursor = *end ? end + 1 : end;
      if (*end && !*cursor) return false;
    }
    if (*cursor) return false;
    bool canonical = true;
    for (uint8_t i = 0; i < count; ++i) if (data[i + 1] != i) canonical = false;
    if (canonical) count = 0;
    if (!saveTftConfig(data + 1, count)) return false;
    if (count != screenOrderCount || memcmp(screenOrder, data + 1, count) != 0) {
      memcpy(screenOrder, data + 1, count);
      screenOrderCount = count;
      ++screenOrderRevision;
    }
    return true;
  }
  const bool layout = strcmp(key, "tft_layout") == 0;
  const bool clock = strcmp(key, "tft_clock") == 0;
  const bool connection = strcmp(key, "tft_connection") == 0;
  if (layout || clock || connection || strcmp(key, "tft_rotation") == 0) {
    if (oledConfig.type != TFT_ILI9341_2_8)
      return false;
    char* end = nullptr;
    const long number = strtol(value, &end, 10);
    if (end == value || *end || (layout ? number != 1 && number != 2 && number != 4 : number < 0 || number > (connection ? 1 : clock ? 2 : 3)))
      return false;
    if (connection)
      tftConfig.rotation = (tftConfig.rotation & 3) | (number ? 0 : 0x80);
    else if (clock)
      tftConfig.versionAndLayout = (tftConfig.versionAndLayout & 0x3F) | (number << 6);
    else if (layout)
      tftConfig.versionAndLayout = (tftConfig.versionAndLayout & 0xC0) | 1 | (number == 1 ? 0x10 : number == 2 ? 0x20 : 0);
    else
      tftConfig.rotation = (tftConfig.rotation & 0x80) | number;
    return saveTftConfig(screenOrder, screenOrderCount);
  }
  return false;
}

void TftIli9341::loadConfig() {
  auto cfg = Supla::Storage::ConfigInstance();
  screenOrderCount = 0;
  if (!cfg) return;
  const int size = cfg->getBlobSize("tftConfig");
  uint8_t data[sizeof(TftConfigBlob) + MAX_FRAMES + 1];
  if (size < 2 || size > int(sizeof(data)) ||
      !cfg->getBlob("tftConfig", reinterpret_cast<char*>(data), size)) return;
  TftConfigBlob stored;
  memcpy(&stored, data, sizeof(stored));
  if ((stored.versionAndLayout & 0x0F) != 1 || (stored.versionAndLayout & 0x30) == 0x30 ||
      (stored.versionAndLayout & 0xC0) == 0xC0 || (stored.rotation & 0x7C) != 0) return;
  for (int i = sizeof(stored); i < size; ++i) {
    if (data[i] > MAX_FRAMES) return;
    for (int j = sizeof(stored); j < i; ++j) if (data[i] == data[j]) return;
  }
  tftConfig = stored;
  screenOrderCount = size - sizeof(stored);
  memcpy(screenOrder, data + sizeof(stored), screenOrderCount);
}

void TftIli9341::bindButtons() {
#ifdef SUPLA_BUTTON
  auto bindPanelButton = [&](ButtonFunction function, Supla::Control::Button *button) {
    if (!button)
      return;
    bool configHold = false;
#ifdef SUPLA_IO_EXPANDER
    configHold = Supla::IoExpander::usesConfigHold(button);
#endif
    if (function == BUTTON_FUNCTION_PANEL_MINUS || function == BUTTON_FUNCTION_PANEL_PLUS) {
      const int action = function == BUTTON_FUNCTION_PANEL_MINUS ? DISPLAY_PANEL_MINUS : DISPLAY_PANEL_PLUS;
      button->addAction(action, this, Supla::ON_PRESS);
      if (!configHold) button->addAction(action, this, Supla::ON_HOLD);
      return;
    }
    if (function == BUTTON_FUNCTION_PANEL_OK) {
      if (!configHold) button->addAction(DISPLAY_PANEL_OK_LONG, this, Supla::ON_HOLD);
      button->addAction(DISPLAY_PANEL_OK_SHORT, this, Supla::CONDITIONAL_ON_RELEASE);
    }
  };

  bool panelBound[3] = {};
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const auto& channel = config.channels[i];
    if (channel.type != CHANNEL_BUTTON && channel.type != CHANNEL_BUTTON_INVERTED && channel.type != CHANNEL_BUTTON_NOPULLUP &&
        channel.type != CHANNEL_BUTTON_INVERTED_NOPULLUP)
      continue;

    auto function = getButtonFunction(channel.gpio);
    const bool panelButton = function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK;
    if (panelButton) {
      const uint8_t index = function - BUTTON_FUNCTION_PANEL_MINUS;
      if (panelBound[index])
        continue;
      panelBound[index] = true;
    }
    auto button = panelButton ? cm.panelButtons[function - BUTTON_FUNCTION_PANEL_MINUS] : cm.getButtonByChannelNumber(channel.suplaChannelNumber);
    if (!button)
      continue;
    if (panelButton) {
      bindPanelButton(function, button);
      continue;
    }
#ifdef SUPLA_HVAC
    if (function == BUTTON_FUNCTION_LEGACY)
      continue;
    switch (function) {
      case BUTTON_FUNCTION_HVAC_MINUS:
      case BUTTON_FUNCTION_HVAC_PLUS: {
        const int action = function == BUTTON_FUNCTION_HVAC_MINUS ? Supla::DECREASE_TEMPERATURE : Supla::INCREASE_TEMPERATURE;
        button->addAction(action, this, Supla::CONDITIONAL_ON_PRESS);
        button->addAction(action, this, Supla::ON_HOLD);
        break;
      }
      case BUTTON_FUNCTION_HVAC_MODE:
        button->addAction(Supla::TOGGLE, this, Supla::CONDITIONAL_ON_RELEASE);
        button->addAction(Supla::TOGGLE_MANUAL_WEEKLY_SCHEDULE_MODES, this, Supla::ON_HOLD_RELEASE);
        break;
      default:
        break;
    }
#endif
  }

  for (uint8_t index = 0; index < 3; ++index) {
    if (panelBound[index]) continue;
    const auto function = static_cast<ButtonFunction>(BUTTON_FUNCTION_PANEL_MINUS + index);
    auto button = DisplayCommon::buttonForChannel(DisplayCommon::panelButtonChannel(function));
    if (!button) button = cm.panelButtons[index];
    if (button) {
      button->setButtonType(Supla::Control::Button::ButtonType::MONOSTABLE);
      if (button->getMaxMulticlickValue() < 10)
        button->setMulticlickTime(0);
      bool configHold = false;
#ifdef SUPLA_IO_EXPANDER
      configHold = Supla::IoExpander::usesConfigHold(button);
#endif
      if (!configHold) {
        button->setHoldTime(function == BUTTON_FUNCTION_PANEL_OK ? 1000 : 500);
        button->repeatOnHoldEvery(function == BUTTON_FUNCTION_PANEL_OK ? 0 : 200);
      }
      bindPanelButton(function, button);
    }
  }
#endif
}

void TftIli9341::handlePanelAction(int event, int action) {
  if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE)
    return;

  const uint32_t now = millis();
  if (panelActive && now - panelLastInput >= 15000) {
    panelState = PanelState::Browse;
    panelConfirm = false;
    panelError = false;
  }
  if (event == Supla::ON_HOLD && action != DISPLAY_PANEL_OK_LONG && panelState != PanelState::Browse)
    return;
  panelActive = true;
  panelLastInput = now;

#ifdef SUPLA_HVAC
  if (panelState == PanelState::Browse) {
    panelHvac = currentFrame < count ? screens[currentFrame].hvac : nullptr;
  }
#endif
  panelError = false;
  if (action == DISPLAY_PANEL_OK_LONG) {
    panelState = panelState == PanelState::Browse ? PanelState::Menu : PanelState::Browse;
    panelSelection = 1;
    panelConfirm = false;
    panelLastDraw = now - 100;
    if (panelState == PanelState::Browse)
      currentFrame = 0;
    return;
  }

  const bool ok = action == DISPLAY_PANEL_OK_SHORT;
  const int direction = action == DISPLAY_PANEL_MINUS ? -1 : 1;
  if (panelState == PanelState::Browse) {
#ifdef SUPLA_HVAC
    if (!panelHvac)
#endif
    {
      if (!ok && event != Supla::ON_HOLD && count > 0) {
        changePage(direction);
      }
      return;
    }
#ifdef SUPLA_HVAC
    const bool off = panelHvac->getChannel()->getHvacMode() == SUPLA_HVAC_MODE_OFF;
    if (ok) {
      if (off)
        panelHvac->handleAction(event, Supla::TURN_ON);
      else {
        panelConfirm = false;
        panelState = PanelState::ConfirmOff;
      }
    }
    else if (!off) {
      panelHvac->handleAction(event, direction > 0 ? Supla::INCREASE_TEMPERATURE : Supla::DECREASE_TEMPERATURE);
    }
#endif
    return;
  }
  if (panelState == PanelState::Screens) {
    if (ok)
      panelState = PanelState::Browse;
    else if (count > 0) {
      changePage(direction);
    }
#ifdef SUPLA_HVAC
    if (ok)
      panelHvac = currentFrame < count ? screens[currentFrame].hvac : nullptr;
#endif
    return;
  }
  if (panelState == PanelState::Menu) {
    if (!ok) {
#ifdef SUPLA_HVAC
      const int itemCount = panelHvac ? 5 : 4;
#else
      const int itemCount = 4;
#endif
      panelSelection = (panelSelection + direction + itemCount) % itemCount;
#ifdef SUPLA_HVAC
      if (panelSelection == 0 && !panelHvac)
#else
      if (panelSelection == 0)
#endif
        panelSelection = (panelSelection + direction + itemCount) % itemCount;
    }
    else if (panelSelection == 1) {
      panelState = PanelState::Screens;
    }
#ifdef SUPLA_HVAC
    else if (panelSelection == 0 && panelHvac) {
      const int modes[] = {SUPLA_HVAC_MODE_HEAT, SUPLA_HVAC_MODE_COOL, SUPLA_HVAC_MODE_HEAT_COOL, SUPLA_HVAC_MODE_OFF};
      panelMode = 3;
      for (uint8_t i = 0; i < 4; i++) {
        if (modes[i] == panelHvac->getChannel()->getHvacMode())
          panelMode = i;
      }
      panelState = PanelState::Mode;
    }
    else if (panelSelection == 3 && panelHvac) {
      panelMode = panelHvac->getChannel()->isHvacFlagWeeklySchedule() ? 1 : 0;
      panelState = PanelState::Schedule;
    }
#endif
    else if (panelSelection == 2) {
      panelState = PanelState::Browse;
      SuplaDevice.handleAction(event, Supla::ENTER_CONFIG_MODE);
    }
    else {
      panelState = PanelState::Browse;
      currentFrame = 0;
    }
    return;
  }
#ifdef SUPLA_HVAC
  if (!panelHvac) {
    panelState = PanelState::Browse;
    return;
  }
  if (panelState == PanelState::ConfirmOff) {
    if (ok) {
      if (panelConfirm)
        panelHvac->handleAction(event, Supla::TURN_OFF);
      panelState = PanelState::Browse;
      panelConfirm = false;
    }
    else {
      panelConfirm = direction > 0;
    }
  }
  else if (panelState == PanelState::Mode) {
    const int modes[] = {SUPLA_HVAC_MODE_HEAT, SUPLA_HVAC_MODE_COOL, SUPLA_HVAC_MODE_HEAT_COOL, SUPLA_HVAC_MODE_OFF};
    if (ok) {
      if (modes[panelMode] == SUPLA_HVAC_MODE_OFF) {
        panelConfirm = false;
        panelState = PanelState::ConfirmOff;
      }
      else if (panelHvac->isModeSupported(modes[panelMode]) && panelHvac->applyNewRuntimeSettings(modes[panelMode])) {
        panelState = PanelState::Browse;
      }
      else {
        panelError = true;
      }
    }
    else {
      for (uint8_t i = 0; i < 4; i++) {
        panelMode = (panelMode + direction + 4) % 4;
        if (panelHvac->isModeSupported(modes[panelMode]))
          break;
      }
    }
  }
  else if (panelState == PanelState::Schedule) {
    if (ok) {
      const int mode = panelMode ? SUPLA_HVAC_MODE_CMD_WEEKLY_SCHEDULE : SUPLA_HVAC_MODE_CMD_SWITCH_TO_MANUAL;
      if (panelHvac->applyNewRuntimeSettings(mode))
        panelState = PanelState::Browse;
      else
        panelError = true;
    }
    else {
      panelMode = panelMode ? 0 : 1;
    }
  }
#endif
}

void TftIli9341::getPanelText(const char*& title, const char*& value, const char*& hint) const {
  title = "Menu";
  value = "";
  hint = "OK: select";
  if (panelState == PanelState::Menu) {
    const char* items[] = {"Operating Mode", "Screen Selection", "Enter Config Mode",
#ifdef SUPLA_HVAC
                           panelHvac ? "Program / Manual" : "Exit",
#endif
                           "Exit"};
    value = items[panelSelection];
  }
  else if (panelState == PanelState::ConfirmOff) {
    title = "Turn off?";
    value = panelConfirm ? "Yes" : "No";
  }
#ifdef SUPLA_HVAC
  else if (panelState == PanelState::Mode) {
    const char* modes[] = {"HEAT", "COOL", "AUTO", "OFF"};
    title = "Mode";
    value = modes[panelMode];
    hint = "OK: save";
  }
  else if (panelState == PanelState::Schedule) {
    title = "Program / Manual";
    value = panelMode ? "Program" : "Manual";
    hint = "OK: save";
  }
#endif
  if (panelError)
    hint = "Save failed";
}

void TftIli9341::getTempString(double value, char* buf, size_t len) {
  if (value == TEMPERATURE_NOT_AVAILABLE)
    strlcpy(buf, "--.-", len);
  else
    snprintf(buf, len, "%.1f", value);
}


#endif
