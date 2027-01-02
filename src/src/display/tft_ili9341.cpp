// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_TFT_ILI9341
#include "tft_ili9341.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include "../io_expander/io_expander.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "../device/channel_manager.h"
#include "../device/virtual_relays.h"
#include "../html/device_parameter.h"
#include "../html/web_message.h"
#include <supla/control/button.h>
#include <supla/control/relay.h>
#include <supla/sensor/therm_hygro_press_meter.h>
#include "../device/gpio_board_profiles.h"
#include "../network/lan_config.h"
#include <Adafruit_ILI9341.h>
#include <Adafruit_ST7796S.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans24pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <driver/gpio.h>
#include <WiFi.h>
#include <math.h>
#include <memory>
#include <new>
#include <SuplaDevice.h>
#include <supla/actions.h>
#include <supla/events.h>
#include <supla/clock/clock.h>
#include <supla/log_wrapper.h>
#include <supla/network/network.h>
#include <supla/storage/config.h>

extern ChannelManager cm;

namespace {
class CydST7789 : public Adafruit_ST7789 {
 public:
  using Adafruit_ST7789::Adafruit_ST7789;
  void setRotation(uint8_t rotation) override {
    Adafruit_ST7789::setRotation(rotation);
    // CYD v3 needs BGR color order, including after runtime rotation changes.
    const uint8_t orientations[] = {ST77XX_MADCTL_MX | ST77XX_MADCTL_MY,
                                   ST77XX_MADCTL_MY | ST77XX_MADCTL_MV, 0,
                                   ST77XX_MADCTL_MX | ST77XX_MADCTL_MV};
    const uint8_t madctl = orientations[rotation & 3] | 0x08;
    sendCommand(ST77XX_MADCTL, &madctl, 1);
  }
};

TftIli9341* activeTft = nullptr;
constexpr uint16_t kCustomBackground = 0x0000;
constexpr uint16_t kCustomTile = 0x1082;
constexpr uint16_t kCustomValue = 0xFFFF;
constexpr uint16_t kCustomLabel = 0xDEFB;
constexpr uint16_t kCustomUnit = 0xDEFB;
constexpr uint16_t kCustomOn = ILI9341_GREEN;
constexpr uint16_t kCustomOff = 0xAD96;
constexpr uint16_t kBackground = 0x0000;
constexpr uint16_t kTile = 0x1082;
constexpr uint16_t kOfflineTile = 0x0841;
constexpr uint8_t kOfflineMode = 4;
constexpr uint8_t kThermostatMode = 5;
constexpr uint32_t kCombinedMeasurementsIcon = 0xFFFF0000UL;
constexpr uint16_t kBorder = 0x632C;
constexpr uint16_t kMuted = 0xAD96;
constexpr uint16_t kAccent = 0x35B8;
constexpr uint16_t kSelection = 0x1B4B;
#ifdef SUPLA_LUA_TFT
constexpr uint8_t kLuaPageBase = 128;
constexpr uint16_t kLuaBackground = 0x0863;
constexpr uint16_t kLuaTile = 0x1125;
constexpr uint16_t kLuaEdge = 0x326C;
constexpr uint16_t kMint = 0x5737;
constexpr uint16_t kSky = 0x5DFF;
constexpr uint16_t kAmber = 0xFDE8;
constexpr uint16_t kCoral = 0xFB4C;
#endif

void drawTileUnit(Adafruit_SPITFT* tft, const char* unit, bool celsius, int16_t x, int16_t y,
                  uint8_t scale, uint16_t color) {
  tft->setFont();
  tft->setTextSize(scale);
  tft->setTextColor(color);
  if (celsius) {
    tft->drawCircle(x + 3 * scale, y + 2 * scale, 2 * scale, color);
    x += 6 * scale;
  }
  tft->setCursor(x, y);
  tft->print(celsius ? "C" : unit);
  tft->setTextSize(1);
}

void drawMeasurementIcon(Adafruit_SPITFT* tft, bool humidity, int16_t x, int16_t y,
                         float scale, uint16_t color, uint16_t background) {
  if (!humidity) {
    const auto coverage = [](float distance) -> float {
      const float value = 0.5f - distance;
      return value <= 0.0f ? 0.0f : value >= 1.0f ? 1.0f : value;
    };
    const int16_t left = -5 * scale, right = 7 * scale + 1;
    uint16_t pixels[32];
    tft->startWrite();
    for (int16_t dy = -13 * scale; dy <= 13 * scale; ++dy) {
      const float py = float(dy) / scale;
      const float stemY = py < -10.0f ? py + 10.0f : py > 8.0f ? py - 8.0f : 0.0f;
      const float liquidY = py < -5.5f ? py + 5.5f : py > 8.0f ? py - 8.0f : 0.0f;
      const float bulbY = py - 8.0f;
      const float tickY = py < -6.0f ? py + 8.0f : py < -2.0f ? py + 4.0f : py;
      for (int16_t dx = left; dx <= right; ++dx) {
        const float px = float(dx) / scale;
        const float bulbDistance = sqrtf(px * px + bulbY * bulbY);
        const float outline = fminf(sqrtf(px * px + stemY * stemY) - 3.0f, bulbDistance - 5.0f);
        const float liquid = fminf(sqrtf(px * px + liquidY * liquidY) - 0.65f, bulbDistance - 2.2f);
        const float tickX = px < 5.0f ? px - 5.0f : px > 7.0f ? px - 7.0f : 0.0f;
        const float ticks = sqrtf(tickX * tickX + tickY * tickY) - 0.6f;
        float amount = coverage(outline * scale) - coverage((outline + 1.3f) * scale);
        amount = fmaxf(amount, coverage(liquid * scale));
        amount = fmaxf(amount, coverage(ticks * scale));
        uint16_t pixel = background;
        if (amount >= 1.0f) pixel = color;
        else if (amount > 0.0f) {
          const uint16_t alpha = lroundf(amount * 255), inverse = 255 - alpha;
          const uint16_t red = ((color >> 11) * alpha + (background >> 11) * inverse + 127) / 255;
          const uint16_t green = (((color >> 5) & 63) * alpha + ((background >> 5) & 63) * inverse + 127) / 255;
          const uint16_t blue = ((color & 31) * alpha + (background & 31) * inverse + 127) / 255;
          pixel = (red << 11) | (green << 5) | blue;
        }
        pixels[dx - left] = pixel;
      }
      tft->setAddrWindow(x + left, y + dy, right - left + 1, 1);
      tft->writePixels(pixels, right - left + 1);
    }
    tft->endWrite();
  } else {
    const auto coverage = [](float distance) -> float {
      const float value = 0.5f - distance;
      return value <= 0.0f ? 0.0f : value >= 1.0f ? 1.0f : value;
    };
    const int16_t extent = ceilf(7.5f * scale);
    const int16_t top = floorf(-11.5f * scale - 0.5f);
    uint16_t pixels[32];
    tft->startWrite();
    for (int16_t dy = top; dy <= 11 * scale; ++dy) {
      const float py = float(dy) / scale;
      for (int16_t dx = -extent; dx <= extent; ++dx) {
        const float px = float(dx) / scale;
        const float bulb = sqrtf(px * px + (py - 4.0f) * (py - 4.0f)) - 7.0f;
        const float tip = fmaxf((fabsf(px) - (py + 11.5f) * 0.5061f) * 0.8922f, py - 0.8387f);
        const float outline = fminf(bulb, tip);
        const float highlight = sqrtf((px - 2.5f) * (px - 2.5f) + (py - 4.0f) * (py - 4.0f)) - 1.1f;
        float amount = coverage(outline * scale) - coverage((outline + 1.5f) * scale);
        amount = fmaxf(amount, coverage(highlight * scale));
        const uint16_t alpha = lroundf(amount * 255), inverse = 255 - alpha;
        const uint16_t red = ((color >> 11) * alpha + (background >> 11) * inverse + 127) / 255;
        const uint16_t green = (((color >> 5) & 63) * alpha + ((background >> 5) & 63) * inverse + 127) / 255;
        const uint16_t blue = ((color & 31) * alpha + (background & 31) * inverse + 127) / 255;
        pixels[dx + extent] = (red << 11) | (green << 5) | blue;
      }
      tft->setAddrWindow(x - extent, y + dy, extent * 2 + 1, 1);
      tft->writePixels(pixels, extent * 2 + 1);
    }
    tft->endWrite();
  }
}

enum BinaryIcon : uint8_t { ContactIcon, DoorIcon, WindowIcon, BellIcon, MailboxIcon };

void drawBinaryIcon(Adafruit_SPITFT* tft, uint8_t icon, int16_t x, int16_t y,
                    int16_t radius, uint16_t color, uint16_t background, bool active) {
  const int16_t half = radius / 2;
  const int16_t pen = (radius + 1) / 5;
  switch (icon) {
    case DoorIcon: {
      const int16_t side = radius - pen;
      tft->fillRect(x - side, y - radius, 2 * side + 1, 2 * radius + 1, color);
      tft->fillRect(x - side + pen, y - radius + pen, 2 * (side - pen) + 1,
                    2 * (radius - pen) + 1, background);
      if (active) {
        const int16_t hinge = x - side + pen;
        tft->fillTriangle(hinge, y - radius + pen, x, y - half, hinge, y + radius - pen, color);
        tft->fillTriangle(x, y - half, x, y + half, hinge, y + radius - pen, color);
      } else {
        tft->fillRect(x + 1, y, half, pen, color);
      }
      break;
    }
    case WindowIcon: {
      const int16_t top = y - radius + pen;
      const int16_t height = 2 * (radius - pen) + 1;
      tft->fillRect(x - radius, top, 2 * radius + 1, height, color);
      const int16_t pane = active ? half : radius - pen - 1;
      tft->fillRect(x - radius + pen, top + pen, pane, height - 2 * pen, background);
      tft->fillRect(x + radius - pen - pane + 1, top + pen, pane, height - 2 * pen, background);
      if (active)
        tft->fillRect(x - 1, top, 3, height, background);
      tft->drawFastHLine(x - radius, top + height, 2 * radius + 1, color);
      break;
    }
    case BellIcon: {
      const int16_t dome = radius - 2 * pen;
      tft->fillCircle(x, y - 1, dome, color);
      tft->fillCircle(x, y - 1, dome - pen, background);
      tft->fillRect(x - dome, y - 1, 2 * dome + 1, half + 1, color);
      tft->fillRect(x - dome + pen, y - 1, 2 * (dome - pen) + 1, half + 1, background);
      tft->fillRoundRect(x - dome - pen, y + half, 2 * (dome + pen) + 1, pen, 1, color);
      tft->fillRect(x - 1, y + half + pen + 1, 3, pen, color);
      if (active) {
        tft->drawLine(x - radius, y - 2, x - radius + pen, y - half - pen, color);
        tft->drawLine(x + radius, y - 2, x + radius - pen, y - half - pen, color);
      }
      break;
    }
    case MailboxIcon: {
      const int16_t top = active ? y - half + 1 : y - radius + pen;
      if (active) {
        tft->fillRect(x - half - 1, y - radius, 2 * half + 3, top - y + radius + pen, color);
        tft->drawLine(x - half, y - radius + 1, x, top - 1, background);
        tft->drawLine(x, top - 1, x + half, y - radius + 1, background);
      }
      tft->fillRoundRect(x - radius, top, 2 * radius + 1, y + radius - top, pen, color);
      tft->fillRect(x - radius + pen, top + pen, 2 * (radius - pen) + 1,
                    y + radius - top - 2 * pen, background);
      tft->fillRect(x - half - 1, top + 2 * pen, 2 * half + 3, pen, color);
      break;
    }
  }
}

struct __attribute__((packed)) TftConfigBlob {
  uint8_t versionAndLayout = 1;
  uint8_t rotation = 0;
};
static_assert(sizeof(TftConfigBlob) == 2, "Unexpected TFT configuration size");
TftConfigBlob tftConfig;
uint8_t tftOptions = 0;
bool screenNumberEnabled() { return tftOptions & 0x80; }
uint8_t idleBrightness() {
  const uint16_t level = ((tftOptions & 0x7F) * 255U + 50) / 100;
  return level < oledConfig.brightness ? level : oledConfig.brightness;
}
constexpr uint8_t kOptionsPresent = 0x40;
constexpr uint8_t kTouchEnabled = 0x08;
constexpr uint8_t kTouchSwipeDisabled = 0x10;
constexpr uint8_t kTouchInverted = 0x20;
bool touchEnabled() { return tftConfig.rotation & kTouchEnabled; }
bool touchSwipeEnabled() { return !(tftConfig.rotation & kTouchSwipeDisabled); }
TftTouch::Calibration configuredTouchCalibration() {
  TftTouch::Calibration calibration;
  if (tftConfig.rotation & kTouchInverted) {
    calibration.reverseX = true;
    calibration.reverseY = false;
  }
  return calibration;
}
uint8_t screenOrder[TFT_MAX_FRAMES + 2] = {};
uint8_t screenOrderCount = 0;
uint8_t screenOrderRevision = 0;
uint8_t customSettings = 0;
uint32_t extraHiddenScreens = 0;
uint32_t groupedScreens = 0;
constexpr uint32_t kEmptySource = 0xFFFFFFFFUL;
constexpr uint32_t kSecondarySource = 0x100000UL;
uint32_t customSources[4] = {kEmptySource, kEmptySource, kEmptySource, kEmptySource};
constexpr uint8_t kCustomScreenId = MAX_FRAMES + 1;
constexpr uint16_t kMaxPageBytes = 2 * TFT_MAX_FRAMES + 3 * TFT_MAX_FRAMES;
uint8_t pageData[kMaxPageBytes] = {};
uint8_t pageBytes = 0;
bool pagesEnabled = false;

constexpr uint16_t kMaxNameBytes = 24 * 4;
constexpr uint16_t kMaxNamesSize = TFT_MAX_FRAMES * (kMaxNameBytes + 3);
std::unique_ptr<uint8_t[]> screenNames;
uint16_t screenNamesSize = 0;

int namePrefix(const char* text) {
  const auto* p = reinterpret_cast<const uint8_t*>(text);
  uint16_t bytes = 0;
  for (uint8_t chars = 0; p[bytes] && chars < 24; ++chars) {
    const uint8_t c = p[bytes];
    const uint8_t count = c < 0x80 ? 1 : c >= 0xC2 && c <= 0xDF ? 2 :
                          c >= 0xE0 && c <= 0xEF ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
    if (!count || c < 0x20) return -1;
    for (uint8_t i = 1; i < count; ++i) if ((p[bytes + i] & 0xC0) != 0x80) return -1;
    if ((c == 0xE0 && p[bytes + 1] < 0xA0) || (c == 0xED && p[bytes + 1] >= 0xA0) ||
        (c == 0xF0 && p[bytes + 1] < 0x90) || (c == 0xF4 && p[bytes + 1] >= 0x90)) return -1;
    bytes += count;
  }
  return bytes;
}

const char* screenName(uint8_t slot) {
  for (uint16_t pos = 0; pos < screenNamesSize; pos += screenNames[pos + 1] + 3)
    if (screenNames[pos] == slot) return reinterpret_cast<const char*>(screenNames.get() + pos + 2);
  return !pagesEnabled && slot < OLED_MAX_FRAMES ? oledConfig.text[slot] : "";
}

bool validNames(const uint8_t* data, uint16_t size) {
  uint32_t used = 0;
  for (uint16_t pos = 0; pos < size;) {
    if (pos + 3 > size) return false;
    const uint8_t slot = data[pos], length = data[pos + 1];
    if (slot >= TFT_MAX_FRAMES || length > kMaxNameBytes || pos + length + 3 > size ||
        (used & (1UL << slot)) || data[pos + length + 2] != 0) return false;
    const char* name = reinterpret_cast<const char*>(data + pos + 2);
    if (strlen(name) != length || namePrefix(name) != length) return false;
    used |= 1UL << slot;
    pos += length + 3;
  }
  return true;
}

uint32_t customSource(const oledStruct& screen) {
  return uint16_t(screen.channel->getChannelNumber()) | (uint32_t(screen.kind) << 16) |
         (screen.forSecondaryValue ? kSecondarySource : 0);
}

uint8_t customTiles() {
  return (customSettings & 6) == 2 ? 1 : (customSettings & 6) == 4 ? 2 : 4;
}
uint8_t pageTiles(uint8_t header) {
  return 1U << (header >> 6);
}

uint8_t configuredPageTiles(uint8_t page) {
  for (uint16_t pos = 0; pos < pageBytes;) {
    const uint8_t header = pageData[pos++], mask = pageData[pos++];
    if ((header & 31) == page) return pageTiles(header);
    for (uint8_t slot = 0; slot < pageTiles(header); ++slot) if (mask & (1U << slot)) pos += 3;
  }
  return 1;
}

bool validSource(uint8_t kind, uint16_t channel) {
  return kind <= 28 && (kind & 15) != 13 &&
         ((kind & 15) != 11 || (kind == 11 && channel == 0));
}

int validatePages(const uint8_t* data, uint16_t size, uint8_t version) {
  uint16_t pos = 0;
  uint8_t sources = 0;
  int previous = -1;
  const uint8_t namesMarker = version == 3 ? 0 : 255;
  while (pos < size && (data[pos] != namesMarker || (version == 3 && pos == 0))) {
    if (pos + 2 > size || (version == 2 && (data[pos] >> 6) == 3) || (data[pos] & 31) <= previous) return -1;
    previous = data[pos] & 31;
    const uint8_t tiles = pageTiles(data[pos]);
    const uint8_t mask = data[pos + 1];
    if (mask >> tiles) return -1;
    pos += 2;
    for (uint8_t slot = 0; slot < tiles; ++slot) {
      if (!(mask & (1U << slot))) continue;
      if (pos + 3 > size || ++sources > TFT_MAX_FRAMES) return -1;
      const uint8_t kind = data[pos] & 31;
      const uint8_t icon = data[pos] >> 5;
      if (!validSource(kind, data[pos + 1] | (uint16_t(data[pos + 2]) << 8)) ||
          icon > MailboxIcon ||
          (icon && (version != 3 || (kind & 15) != uint8_t(DisplayKind::Binary)))) return -1;
      pos += 3;
    }
  }
  if (pos > kMaxPageBytes) return -1;
  if (pos < size) {
    if (pos + 3 > size) return -1;
    const uint16_t length = data[pos + 1] | (uint16_t(data[pos + 2]) << 8);
    if (pos + 3 + length != size || length > kMaxNamesSize || !validNames(data + pos + 3, length)) return -1;
    for (uint16_t i = pos + 3; i < size; i += data[i + 1] + 3)
      if (data[i] >= sources) return -1;
  }
  return pos;
}

bool resolveSource(uint32_t source, oledStruct& result) {
  result = {};
  result.screenIndex = 255;
  if (source == (uint32_t(DisplayKind::Clock) << 16)) {
    result.kind = DisplayKind::Clock;
    return true;
  }
  for (auto element = Supla::Element::begin(); element; element = element->next()) {
    auto channel = element->getChannel();
    auto secondary = element->getSecondaryChannel();
    if (!channel || (uint16_t(channel->getChannelNumber()) != uint16_t(source) &&
        (!secondary || uint16_t(secondary->getChannelNumber()) != uint16_t(source)))) continue;
    oledStruct available[4];
    const uint8_t count = DisplayCommon::collectScreens(available, 0, true, 4, channel);
    for (uint8_t i = 0; i < count; ++i) {
      if (uint16_t(available[i].channel->getChannelNumber()) != uint16_t(source)) continue;
      const auto kind = DisplayKind((source >> 16) & 15);
      if (available[i].kind == DisplayKind::Power)
        available[i].forSecondaryValue = (source & kSecondarySource) != 0;
      const bool energy = (kind == DisplayKind::ImportedEnergy || kind == DisplayKind::ElectricitySummary) &&
                          available[i].kind == DisplayKind::Voltage;
      const bool combined = kind == DisplayKind::TemperatureHumidity && available[i].kind == DisplayKind::Temperature &&
                            channel->getChannelType() == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR;
      if (customSource(available[i]) != source && !energy && !combined) continue;
      result = available[i];
      if (energy || combined) result.kind = kind;
      return true;
    }
    break;
  }
  return false;
}

bool saveTftConfig() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  int size = pagesEnabled ? int(sizeof(TftConfigBlob)) + pageBytes + (screenNamesSize ? screenNamesSize + 3 : 0) :
                           cfg->getBlobSize("tftConfig");
  if (size < int(sizeof(TftConfigBlob))) size = sizeof(TftConfigBlob);
  if (size > int(sizeof(TftConfigBlob) + kMaxPageBytes + 3 + kMaxNamesSize + 1)) return false;
  std::unique_ptr<char[]> data(new (std::nothrow) char[size + 1]);
  if (!data || (!pagesEnabled && size > int(sizeof(TftConfigBlob)) &&
                !cfg->getBlob("tftConfig", data.get(), size))) return false;
  if (!pagesEnabled && size > int(sizeof(tftConfig)) && (data[1] & kOptionsPresent)) --size;
  memcpy(data.get(), &tftConfig, sizeof(tftConfig));
  if (pagesEnabled) {
    memcpy(data.get() + sizeof(tftConfig), pageData, pageBytes);
    if (screenNamesSize) {
      const uint16_t pos = sizeof(tftConfig) + pageBytes;
      data[pos] = (tftConfig.versionAndLayout & 15) == 3 ? 0 : char(255);
      data[pos + 1] = screenNamesSize & 255;
      data[pos + 2] = screenNamesSize >> 8;
      memcpy(data.get() + pos + 3, screenNames.get(), screenNamesSize);
    }
  }
  if (tftOptions) {
    data[1] |= kOptionsPresent;
    data[size++] = tftOptions;
  }
  if (!cfg->setBlob("tftConfig", data.get(), size)) return false;
  cfg->saveWithDelay(1000);
  return true;
}
bool connectionIndicatorEnabled() {
  return !(tftConfig.rotation & 0x80);
}
#ifdef SUPLA_HVAC
bool thermostatMenuEnabled() {
  return tftConfig.rotation & 0x04;
}
#endif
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
      if (config.channels[j].type != pinTypes[i])
        continue;
      if (pins[i] != -1 || config.channels[j].flags != 0 || config.channels[j].gpio < 0)
        return false;
      pins[i] = config.channels[j].gpio;
    }
    const int pin = pins[i];
    if ((i == 4 || i == 5) && pin == -1)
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
  return true;
}
bool readTouchPins(int8_t& cs, int8_t& irq, int8_t& miso, int8_t& mosi, int8_t& sck) {
  cs = irq = miso = mosi = sck = -1;
  const ChannelType types[] = {CHANNEL_TOUCH_CS, CHANNEL_TOUCH_IRQ, CHANNEL_SPI_MISO,
                               CHANNEL_TOUCH_MOSI, CHANNEL_TOUCH_SCK};
  int8_t* values[] = {&cs, &irq, &miso, &mosi, &sck};
  for (uint8_t role = 0; role < 5; ++role) {
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto& channel = config.channels[i];
      if (channel.type != types[role]) continue;
      if (*values[role] >= 0 || channel.flags != 0 || channel.gpio < 0 ||
          !TftIli9341::validGpio(types[role], channel.gpio)) return false;
      for (uint8_t j = 0; j < config.channelCount; ++j)
        if (j != i && config.channels[j].type != CHANNEL_NONE && config.channels[j].gpio == channel.gpio)
          return false;
      *values[role] = channel.gpio;
    }
  }
  return cs >= 0 && miso >= 0 && ((mosi >= 0) == (sck >= 0));
}
}

bool TftIli9341::gpioRoleAvailable(ChannelType type, int pin) {
  const bool tftRole = type >= CHANNEL_SPI_MOSI && type <= CHANNEL_TFT_BL;
  const bool touchRole = type == CHANNEL_SPI_MISO || type == CHANNEL_TOUCH_CS || type == CHANNEL_TOUCH_IRQ ||
                         type == CHANNEL_TOUCH_MOSI || type == CHANNEL_TOUCH_SCK;
  if (!tftRole && !touchRole)
    return true;
  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].gpio != pin && config.channels[i].type == type)
      return false;
  }
  return true;
}

bool TftIli9341::validGpio(ChannelType type, int pin) {
  const bool tftRole = type >= CHANNEL_SPI_MOSI && type <= CHANNEL_TFT_BL;
  const bool touchRole = type == CHANNEL_SPI_MISO || type == CHANNEL_TOUCH_CS || type == CHANNEL_TOUCH_IRQ ||
                         type == CHANNEL_TOUCH_MOSI || type == CHANNEL_TOUCH_SCK;
  const bool input = type == CHANNEL_SPI_MISO || type == CHANNEL_TOUCH_IRQ;
#ifndef CONFIG_IDF_TARGET_ESP32
  if (type == CHANNEL_TOUCH_MOSI || type == CHANNEL_TOUCH_SCK) return false;
#endif
  if (!tftRole && !touchRole)
    return true;
  if (pin < 0 || pin >= GPIO_NUM_MAX ||
      (input ? !GPIO_IS_VALID_GPIO(pin) : !GPIO_IS_VALID_OUTPUT_GPIO(pin)) || Supla::Html::lanPinFunction(pin))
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
  preparedPage = 255;
  if (pagesEnabled) {
    count = 0;
    currentFrame = 0;
    for (uint16_t pos = 0; pos < pageBytes;) {
      const uint8_t header = pageData[pos++];
      const uint8_t mask = pageData[pos++];
      if (!(header & 32)) {
        screens[count] = {};
        screens[count].kind = DisplayKind::Custom;
        screens[count++].screenIndex = header & 31;
      }
      for (uint8_t slot = 0; slot < pageTiles(header); ++slot) if (mask & (1U << slot)) pos += 3;
    }
    preparePage();
    orderRevision = screenOrderRevision;
    hiddenScreens = oledConfig.hiddenScreens;
    return;
  }
  count = DisplayCommon::collectScreens(screens, 0, true, TFT_MAX_FRAMES);
  for (uint8_t slot = 0; slot < 4; ++slot) {
    customScreens[slot] = {};
    customScreens[slot].kind = DisplayKind::General;
    customScreens[slot].screenIndex = 255;
    for (uint8_t i = 0; i < count; ++i) {
      const uint32_t source = customSource(screens[i]);
      const bool energy = ((customSources[slot] >> 16) & 15) == uint8_t(DisplayKind::ImportedEnergy) &&
                          screens[i].kind == DisplayKind::Voltage &&
                          uint16_t(customSources[slot]) == uint16_t(source);
      const bool combined = ((customSources[slot] >> 16) & 31) == uint8_t(DisplayKind::TemperatureHumidity) &&
                            screens[i].kind == DisplayKind::Temperature &&
                            screens[i].channel->getChannelType() == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR &&
                            uint16_t(customSources[slot]) == uint16_t(source);
      if (source != customSources[slot] && !energy && !combined) continue;
      customScreens[slot] = screens[i];
      if (energy) customScreens[slot].kind = DisplayKind::ImportedEnergy;
      if (combined) customScreens[slot].kind = DisplayKind::TemperatureHumidity;
      break;
    }
  }
  for (uint8_t i = 0; i < count; ++i) {
    if (screens[i].kind == DisplayKind::Temperature && screens[i].screenIndex < TFT_MAX_FRAMES &&
        (groupedScreens & (1UL << screens[i].screenIndex)) &&
        screens[i].channel->getChannelType() == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR) {
      bool humidityHidden = false;
      for (uint8_t j = 0; j < count; ++j) {
        if (screens[j].kind != DisplayKind::Humidity || screens[j].channel != screens[i].channel) continue;
        const uint8_t slot = screens[j].screenIndex;
        humidityHidden = DisplayCommon::isScreenHidden(slot) ||
                         (slot >= OLED_MAX_FRAMES && slot < MAX_FRAMES &&
                          (customSettings & (1U << (slot - OLED_MAX_FRAMES + 3)))) ||
                         (slot >= MAX_FRAMES && slot < TFT_MAX_FRAMES &&
                          (extraHiddenScreens & (1UL << (slot - MAX_FRAMES))));
        break;
      }
      if (!humidityHidden) screens[i].kind = DisplayKind::TemperatureHumidity;
    }
  }
  uint8_t visible = 0;
  for (uint8_t i = 0; i < count; i++) {
    bool groupedHumidity = false;
    if (screens[i].kind == DisplayKind::Humidity) {
      for (uint8_t j = 0; j < count; ++j)
        groupedHumidity |= screens[j].kind == DisplayKind::TemperatureHumidity && screens[j].channel == screens[i].channel;
    }
    if (groupedHumidity) continue;
    const uint8_t slot = screens[i].screenIndex;
    const bool hidden = DisplayCommon::isScreenHidden(slot) ||
                        (slot >= OLED_MAX_FRAMES && slot < MAX_FRAMES &&
                         (customSettings & (1U << (slot - OLED_MAX_FRAMES + 3)))) ||
                        (slot >= MAX_FRAMES && slot < TFT_MAX_FRAMES &&
                         (extraHiddenScreens & (1UL << (slot - MAX_FRAMES))));
    if (!hidden)
      screens[visible++] = screens[i];
  }
  count = visible;
  if (clockMode == 1) {
    screens[count] = {};
    screens[count].kind = DisplayKind::Clock;
    screens[count].screenIndex = 255;
    ++count;
  }
  if (customSettings & 1) {
    screens[count] = {};
    screens[count].kind = DisplayKind::Custom;
    screens[count].screenIndex = kCustomScreenId;
    ++count;
  }
  uint8_t placed = 0;
  for (uint8_t i = 0; i < screenOrderCount; ++i) {
    for (uint8_t j = placed; j < count; ++j) {
      const uint8_t id = screens[j].kind == DisplayKind::Clock ? MAX_FRAMES :
                         screens[j].kind == DisplayKind::Custom ? kCustomScreenId :
                         screens[j].screenIndex < MAX_FRAMES ? screens[j].screenIndex : screens[j].screenIndex + 2;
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

void TftIli9341::preparePage() {
  if (!pagesEnabled || currentFrame >= count || preparedPage == currentFrame) return;
#ifdef SUPLA_LUA_TFT
  if (luaPage()) return;
#endif
  const uint8_t page = screens[currentFrame].screenIndex;
  uint8_t sourceIndex = 0;
  for (uint16_t pos = 0; pos < pageBytes;) {
    const uint8_t header = pageData[pos++];
    const uint8_t mask = pageData[pos++];
    if ((header & 31) == page) {
      for (uint8_t slot = 0; slot < 8; ++slot) {
        customScreens[slot] = {};
        customScreens[slot].screenIndex = 255;
        if (!(mask & (1U << slot))) continue;
        const uint32_t source = (uint32_t(pageData[pos] & 31) << 16) | pageData[pos + 1] |
                                (uint32_t(pageData[pos + 2]) << 8);
        resolveSource(source, customScreens[slot]);
        customScreens[slot].binaryIcon = pageData[pos] >> 5;
        customScreens[slot].screenIndex = sourceIndex++;
        pos += 3;
      }
      preparedPage = currentFrame;
      return;
    }
    for (uint8_t slot = 0; slot < pageTiles(header); ++slot) if (mask & (1U << slot)) { pos += 3; ++sourceIndex; }
  }
}

void TftIli9341::onInit() {
  activeTft = this;
  touchCalibration = configuredTouchCalibration();
  touchTracker = TftTouch::Tracker(touchCalibration);
  tilesPerPage = configuredTiles();
  clockMode = configuredClock();
  if (!readTftPins(pins)) {
    SUPLA_LOG_ERROR("TFT: invalid, duplicate or occupied GPIO");
    return;
  }
  collectScreens();
  clockBarHeight = clockMode == 2 || connectionIndicatorEnabled() || (screenNumberEnabled() && count) ? 24 : 0;
  int8_t touchCs = -1, touchMiso = -1, touchMosi = -1, touchSck = -1;
  bool validTouchPins = false;
  touchReady = false;
  touchSharesSpi = false;
  if (touchEnabled()) {
    validTouchPins = readTouchPins(touchCs, touchIrq, touchMiso, touchMosi, touchSck);
    if (validTouchPins) {
      pinMode(touchCs, OUTPUT);
      digitalWrite(touchCs, HIGH);
      if (touchIrq >= 0) pinMode(touchIrq, INPUT);
    } else {
      touchMiso = -1;
      SUPLA_LOG_WARNING("TFT touch: invalid GPIO; separate SPI requires both Touch MOSI/SCK on ESP32");
    }
  }
  const bool separateTouch = validTouchPins && touchMosi >= 0;
  SPI.begin(pins[1], separateTouch ? -1 : touchMiso, pins[0], pins[2]);
  if (validTouchPins) {
#ifdef CONFIG_IDF_TARGET_ESP32
    if (separateTouch) {
#ifdef SUPLA_LAN_W5500
      SUPLA_LOG_ERROR("TFT touch: separate SPI unavailable, W5500 uses SPI2");
#else
      if (touchSpi.begin(touchSck, touchMiso, touchMosi, touchCs)) {
        touchReader.begin(touchSpi, touchCs);
        touchReady = true;
      } else {
        SUPLA_LOG_ERROR("TFT touch: SPI initialization failed");
      }
#endif
    } else
#endif
    {
      touchReader.begin(SPI, touchCs);
      touchReady = true;
      touchSharesSpi = true;
    }
  }
  if (oledConfig.type == TFT_ST7796_4_0) {
    auto display = new Adafruit_ST7796S(&SPI, pins[2], pins[3], pins[4]);
    display->init(320, 480, 0, 0, ST7796S_BGR);
    display->setSPISpeed(20000000);
    // Adafruit_ST7796S sends INVON for false and INVOFF for true.
    display->invertDisplay(!(oledConfig.channelView & ST7796_INVERT_COLORS));
    tft = display;
  } else if (oledConfig.type == TFT_ST7789_2_8) {
    auto display = new CydST7789(&SPI, pins[2], pins[3], pins[4]);
    display->init(240, 320, SPI_MODE3);
    display->setSPISpeed(20000000);
    display->invertDisplay(false);
    tft = display;
  } else {
    auto display = new Adafruit_ILI9341(&SPI, pins[3], pins[2], pins[4]);
    display->begin(20000000);
    tft = display;
  }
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
#ifdef SUPLA_LUA_TFT
  if (renderedLuaPage) return tft->height() - clockBarHeight - (tft->width() >= 480 ? 24 : 16);
#endif
  return tft->height() - clockBarHeight;
}

uint8_t TftIli9341::headerHeight() const {
#ifdef SUPLA_LUA_TFT
  if (renderedLuaPage) return tft->width() >= 480 ? 40 : 32;
#endif
  return configuredClock() == 2 || connectionIndicatorEnabled() || (screenNumberEnabled() && count) ? 24 : 0;
}

void TftIli9341::drawClockBar() {
  if (!clockBarHeight) return;
#ifdef SUPLA_LUA_TFT
  const bool lua = renderedLuaPage != 0;
#else
  constexpr bool lua = false;
#endif
  auto clock = SuplaDevice.getClock();
  const bool ready = (lua || clockMode == 2) && clock && clock->isReady();
  const uint16_t minute = ready ? clock->getHour() * 60 + clock->getMin() : 0xFFFF;
  const uint8_t status = (connectionIndicatorEnabled() ? 4 |
      (WiFi.status() == WL_CONNECTED ? 1 : 0) |
      (SuplaDevice.getCurrentStatus() == STATUS_REGISTERED_AND_READY ? 2 : 0) : 0) |
      (touchReady && touchEnabled() && (panelState == PanelState::Browse || panelState == PanelState::Screens) ? 8 : 0);
  uint8_t page = 0, total = 0;
  if (lua || screenNumberEnabled()) {
    for (uint8_t frame = 0; frame < count; frame += pageSize(frame)) {
      ++total;
      if (frame <= currentFrame) page = total;
    }
  }
  const uint16_t counter = (uint16_t(total) << 8) | page;
  if (clockMinute == minute && connectionState == status && screenCounter == counter) return;
  char text[6];
  if (ready) snprintf(text, sizeof(text), "%02d:%02d", clock->getHour(), clock->getMin());
  else snprintf(text, sizeof(text), "--:--");
#ifdef SUPLA_LUA_TFT
  if (lua) {
    drawLuaBar(text, status, page, total);
    clockMinute = minute;
    connectionState = status;
    screenCounter = counter;
    return;
  }
#endif
  tft->setFont(&FreeSans12pt7b);
  tft->setTextSize(1);
  tft->setTextWrap(false);
  int16_t x, y;
  uint16_t w, h;
  tft->getTextBounds(text, 0, 0, &x, &y, &w, &h);
  const uint16_t background = customStyle ? kCustomBackground : kBackground;
  tft->fillRect(0, 0, tft->width(), clockBarHeight, background);
  tft->setTextColor(ILI9341_WHITE);
  if (clockMode == 2) {
    tft->setCursor((tft->width() - w) / 2 - x, (clockBarHeight - h) / 2 - y);
    tft->print(text);
  }
  tft->setFont();
  tft->setTextWrap(true);
  if (total) {
    char number[6];
    snprintf(number, sizeof(number), "%u/%u", page, total);
    tft->setCursor(status & 8 ? 34 : 6, (clockBarHeight - 8) / 2);
    tft->print(number);
  }
  if (status & 8) {
    constexpr float gearX[] = {1.0f, 0.7071068f, 0.0f, -0.7071068f};
    constexpr float gearY[] = {0.0f, 0.7071068f, 1.0f, 0.7071068f};
    uint16_t pixels[21];
    tft->startWrite();
    for (int16_t dy = -10; dy <= 10; ++dy) {
      for (int16_t dx = -10; dx <= 10; ++dx) {
        uint8_t covered = 0;
        for (uint8_t sy = 0; sy < 4; ++sy) {
          const float py = dy + (sy + 0.5f) * 0.25f - 0.5f;
          for (uint8_t sx = 0; sx < 4; ++sx) {
            const float px = dx + (sx + 0.5f) * 0.25f - 0.5f;
            const float squared = px * px + py * py;
            bool inside = squared <= 7.0f * 7.0f;
            for (uint8_t axis = 0; axis < 4 && !inside; ++axis) {
              const float radial = fabsf(px * gearX[axis] + py * gearY[axis]);
              const float tangent = fabsf(-px * gearY[axis] + py * gearX[axis]);
              const float qx = fmaxf(fabsf(radial - 8.15f) - 1.15f, 0.0f);
              const float qy = fmaxf(tangent - 1.2f, 0.0f);
              inside = qx * qx + qy * qy <= 0.6f * 0.6f;
            }
            covered += inside && squared >= 3.6f * 3.6f;
          }
        }
        const uint16_t red = ((kCustomLabel >> 11) * covered + (background >> 11) * (16 - covered) + 8) / 16;
        const uint16_t green = (((kCustomLabel >> 5) & 63) * covered + ((background >> 5) & 63) * (16 - covered) + 8) / 16;
        const uint16_t blue = ((kCustomLabel & 31) * covered + (background & 31) * (16 - covered) + 8) / 16;
        pixels[dx + 10] = (red << 11) | (green << 5) | blue;
      }
      tft->setAddrWindow(6, clockBarHeight / 2 + dy, 21, 1);
      tft->writePixels(pixels, 21);
    }
    tft->endWrite();
  }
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
  screenCounter = counter;
}

void TftIli9341::power(bool on) {
  const uint8_t level = on ? oledConfig.brightness : pins[5] >= 0 ? idleBrightness() : 0;
  const bool displayOn = on || level > 0;
  if (displayOn != enabled)
    tft->sendCommand(displayOn ? ILI9341_DISPON : ILI9341_DISPOFF);
  if (pins[5] >= 0 && backlightLevel != level)
    analogWrite(pins[5], level);
  backlightLevel = level;
  enabled = displayOn;
  idle = !on;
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

void TftIli9341::drawText(int16_t y, const char* text, const uint8_t* font, int16_t left, int16_t available,
                          int16_t stride) {
  const bool tileTitle = stride != 0;
  if (!stride) stride = width;
  if (available < 0 || available > stride - left - 4)
    available = stride - left - 4;
  const uint8_t first = pgm_read_byte(font + 2);
  const uint16_t chars = pgm_read_byte(font + 3);
  const uint8_t glyphHeight = pgm_read_byte(font + 1);
  const uint8_t pages = (glyphHeight + 7) / 8;
  const bool list = gridLayout && tilesPerPage == 8;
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
          if ((bits & (1U << bit)) && px >= left && px < left + available &&
              py >= (list || tileTitle ? 0 : 4) && py < (tileTitle ? glyphHeight : list ? height : height - 4))
            scratch[px + (py / 8) * stride] |= 1U << (py & 7);
        }
      }
    }
    x += glyphWidth;
  }
}

#ifdef SUPLA_LUA_TFT
uint8_t TftIli9341::luaPage() const {
  if (currentFrame >= count || screens[currentFrame].kind != DisplayKind::Custom ||
      screens[currentFrame].screenIndex <= kLuaPageBase) return 0;
  return screens[currentFrame].screenIndex - kLuaPageBase;
}

void TftIli9341::syncLuaPages() {
  const uint32_t session = NxLua::tftSession();
  if (session == luaSession) return;
  const bool leaving = luaPage() != 0;
  canvas.reset();
  count -= luaPageCount;
  luaPageCount = 0;
  luaSession = 0;
  if (leaving) {
    touchTracker.reset();
    renderedLuaPage = 0;
    height = 0;
    currentFrame = firstFrame = row = 0;
    lastFrame = millis();
    lastDraw = lastFrame - 500;
    pressedToken = 0;
    memset(tapTokens, 0, sizeof(tapTokens));
  }
  if (!session) return;
  NxLua::TftTiles script;
  if (!NxLua::readTftTiles(script)) return;
  luaSession = script.session;
  for (uint8_t i = 0; i < script.pageCount; ++i) {
    auto& screen = screens[count++];
    screen = {};
    screen.kind = DisplayKind::Custom;
    screen.screenIndex = kLuaPageBase + script.pages[i].number;
    if (script.show == script.pages[i].number) {
      currentFrame = count - 1;
      lastFrame = millis();
      lastDraw = lastFrame - 500;
      row = 0;
    }
    ++luaPageCount;
  }
}

TftIli9341::TileBounds TftIli9341::blockBounds(const NxLua::Block& b, int grid, int width, int height, int top) {
  const int x = width * b.x / grid, y = height * b.y / grid;
  return {int16_t(x), int16_t(top + y), int16_t(width * (b.x + b.w) / grid - x),
          int16_t(height * (b.y + b.h) / grid - y)};
}

void TftIli9341::drawCanvas(bool reset) {
  auto& c = canvas->data;
  if (!NxLua::readCanvas(c)) return;
  const int w = tft->width(), h = tft->height() - clockBarHeight;
  if (reset) tft->fillScreen(c.bg);
  if (reset || strcmp(pageTitle, c.title) || canvas->titleColor != c.titleColor) {
    strlcpy(pageTitle, c.title, sizeof(pageTitle));
    canvas->titleColor = c.titleColor;
    cardText(pageTitle, 0, clockBarHeight / 2, w, clockBarHeight, c.titleColor, c.bg);
  }
  for (unsigned i = 0; i < c.count; ++i) {
    const auto& b = c.blocks[i];
    if (!reset && canvas->revision[i] == b.revision) continue;
    canvas->revision[i] = b.revision;
    const auto box = blockBounds(b, c.grid, w, h, clockBarHeight);
    const int x = box.x + 2, y = box.y + 2, width = box.width - 4, height = box.height - 4;
    if (reset || !b.cols) tft->fillRect(box.x, box.y, box.width, box.height, b.bg);
    tft->drawRect(box.x, box.y, box.width, box.height, b.border);
    if (b.cols) {
      for (int r = 0; r < b.rows; ++r) {
        for (int col = 0; col < b.cols; ++col) {
          const int k = b.offset + r * b.cols + col;
          if (!reset && canvas->colors[k] == c.colors[k]) continue;
          canvas->colors[k] = c.colors[k];
          const int left = width * col / b.cols, top = height * r / b.rows;
          const int cw = width * (col + 1) / b.cols - left;
          const int ch = height * (r + 1) / b.rows - top;
          if (cw && ch) tft->fillRect(x + left, y + top, cw - (cw > 2), ch - (ch > 2), c.colors[k]);
        }
      }
    } else {
      const int band = height / b.lines;
      for (int j = 0; j < b.lines && band; ++j) {
        char label[48];
        strlcpy(label, b.text[j].text, sizeof(label));
        char* split = strchr(label, '\n');
        if (split) *split++ = 0;
        const int cy = y + band * j + band / 2;
        const int line = split ? band / 2 : band;
        const int size = line > 48 ? 48 : line;
        if (!size) continue;
        cardText(label, x, cy - (split ? band / 4 : 0), width, size, b.text[j].color, b.bg);
        if (split) cardText(split, x, cy + band / 4, width, size, b.text[j].color, b.bg);
      }
    }
  }
}

bool TftIli9341::canvasTouch(const TftTouch::Update& update, uint32_t now) {
  if (!canvas || renderedLuaPage != canvas->data.page || luaPage() != renderedLuaPage) return false;
  auto& c = canvas->data;
  if (update.has(TftTouch::Event::Press)) {
    canvas->pressedAt = now;
    canvas->pressed = false;
    for (unsigned i = 0; i < c.count; ++i) {
      const auto& b = c.blocks[i];
      const auto box = blockBounds(b, c.grid, tft->width(), tft->height() - clockBarHeight, clockBarHeight);
      const int x = touchStart.x - box.x, y = touchStart.y - box.y;
      if (x < 0 || y < 0 || x >= box.width || y >= box.height) continue;
      canvas->gesture = {};
      canvas->gesture.block = i + 1;
      canvas->gesture.col = 1 + x * b.cols / box.width;
      canvas->gesture.row = 1 + y * b.rows / box.height;
      canvas->pressed = true;
      break;
    }
  }
  if (!canvas->pressed) return false;
  if (update.has(TftTouch::Event::Cancel)) canvas->pressed = false;
  if (update.has(TftTouch::Event::Release) && canvas->pressed) {
    canvas->pressed = false;
    auto& gesture = canvas->gesture;
    const int dx = update.point.x - touchStart.x, dy = update.point.y - touchStart.y;
    if (abs(dx) >= TftTouch::kSwipeMovementPixels || abs(dy) >= TftTouch::kSwipeMovementPixels) {
      if (!c.swipe || !touchSwipeEnabled()) return true;
      gesture.direction = abs(dx) >= abs(dy) ? (dx < 0 ? 1 : 2) : (dy < 0 ? 3 : 4);
    } else {
      if (!c.tap) return true;
      gesture.hold = now - canvas->pressedAt >= TftTouch::kTapMaximumMs;
      if (!gesture.hold && !update.has(TftTouch::Event::Tap)) return true;
    }
    NxLua::tapTftTile(luaSession, gesture);
  }
  return true;
}

void TftIli9341::drawLuaRow(bool rotationChanged) {
  NxLua::TftTiles script;
  if (!NxLua::readTftTiles(script) || script.session != luaSession) return;
  const uint8_t page = luaPage();
  const bool weather = script.weather.page == page;
  uint8_t tiles = weather ? 4 : 1;
  for (uint8_t i = 0; i < script.count; ++i) {
    const auto& item = script.items[i];
    if (item.page == page && item.slot > tiles)
      tiles = item.slot > 4 ? 8 : item.slot > 2 ? 4 : 2;
  }
  const bool graphical = script.canvasPage == page;
  if (graphical) tiles = 8;
  const bool reset = rotationChanged || renderedLuaPage != page || tilesPerPage != tiles;
  if (reset) {
    renderedLuaPage = page;
    const auto& info = script.pages[currentFrame - (count - luaPageCount)];
    strlcpy(pageTitle, info.title, sizeof(pageTitle));
    clockBarHeight = headerHeight();
    clockMinute = 0xFFFE;
    gridLayout = customStyle = true;
    tilesPerPage = tiles;
    firstFrame = currentFrame;
    row = 0;
    memset(tapTokens, 0, sizeof(tapTokens));
    for (uint8_t i = 0; i < 8; ++i) {
      valid[i] = iconValid[i] = false;
      rowModes[i] = 255;
    }
    if (!graphical) tft->fillScreen(kLuaBackground);
  }
  if (graphical) {
    const bool create = !canvas;
    if (create) canvas.reset(new (std::nothrow) CanvasState{});
    if (canvas) drawCanvas(reset || create);
    return;
  }
  drawClockBar();
  if (weather) {
    drawLuaWeather(script.weather);
    return;
  }
  for (uint8_t i = 0; i < script.count; ++i) {
    const auto& item = script.items[i];
    if (item.page != page || item.slot != row + 1) continue;
    tapTokens[row] = item.tappable ? script.session | i : 0;
    drawLuaCard(item);
    break;
  }
  row = (row + 1) % tiles;
}

void TftIli9341::cardText(const char* text, int16_t left, int16_t centerY, int16_t available,
                          uint8_t band, uint16_t color, uint16_t background) {
  if (!strcmp(text, "—")) {
    tft->fillRect(left, centerY - band / 2, available, band, background);
    tft->fillRoundRect(left + available / 2 - 12, centerY - 2, 24, 4, 2, color);
    return;
  }
  const uint8_t* font = ArialMT_Win1250_Plain_10;
  uint8_t scale = 1;
  for (const auto* candidate : {ArialMT_Win1250_Plain_24, ArialMT_Win1250_Plain_16}) {
    const uint8_t glyphHeight = pgm_read_byte(candidate + 1);
    if (glyphHeight > band || textWidth(text, candidate) > available - 2) continue;
    font = candidate;
    if (2 * glyphHeight <= band && 2 * textWidth(text, candidate) <= available - 2) scale = 2;
    break;
  }
  const int16_t stride = available / scale + 4;
  const uint8_t glyphHeight = pgm_read_byte(font + 1);
  memset(scratch, 0, stride * ((glyphHeight + 7) / 8));
  drawText(0, text, font, 0, stride - 4, stride);
  uint16_t pixels[480];
  const int16_t pad = (band - scale * glyphHeight) / 2;
  tft->startWrite();
  tft->setAddrWindow(left, centerY - band / 2, available, band);
  for (int16_t y = 0; y < band; ++y) {
    const int16_t line = (y - pad) / scale;
    const uint8_t* bits = y >= pad && line < glyphHeight ? scratch + (line / 8) * stride : nullptr;
    for (int16_t x = 0; x < available; ++x) {
      const bool on = bits && ((bits[x / scale] | (x ? bits[(x - 1) / scale] : 0)) & (1U << (line & 7)));
      pixels[x] = on ? color : background;
    }
    tft->writePixels(pixels, available);
  }
  tft->endWrite();
}

void TftIli9341::drawLuaBar(const char* time, uint8_t status, uint8_t page, uint8_t total) {
  const int16_t w = tft->width(), cy = clockBarHeight / 2;
  tft->fillRect(0, 0, w, clockBarHeight, kLuaBackground);
  for (int i = 0; i < 2; ++i) {
    tft->drawLine(14 + i, cy - 6, 8 + i, cy, kMint);
    tft->drawLine(8 + i, cy, 14 + i, cy + 6, kMint);
    tft->drawLine(22 + i, cy - 10, 16 + i, cy + 10, kMint);
    tft->drawLine(24 + i, cy - 6, 30 + i, cy, kMint);
    tft->drawLine(30 + i, cy, 24 + i, cy + 6, kMint);
  }
  const int16_t room = w - (status & 4 ? 156 : 122);
  const int16_t titleWidth = textWidth(pageTitle, ArialMT_Win1250_Plain_24) + 10;
  cardText(pageTitle, 34, cy, titleWidth < room ? titleWidth : room, 28, ILI9341_WHITE, kLuaBackground);
  cardText(time, w - (status & 4 ? 118 : 84), cy, 80, 28, ILI9341_WHITE, kLuaBackground);
  if (status & 4) {
    const uint16_t color = !(status & 1) ? kMuted : status & 2 ? kMint : kAmber;
    for (int i = 0; i < 3; ++i) {
      const int16_t h = 6 + i * 6;
      tft->fillRoundRect(w - 29 + i * 7, cy + 9 - h, 5, h, 2, color);
    }
    if (!(status & 1)) tft->drawLine(w - 31, cy - 9, w - 9, cy + 10, kCoral);
  }
  const int16_t top = clockBarHeight + viewHeight(), footer = tft->height() - top;
  tft->fillRect(0, top, w, footer, kLuaBackground);
  if (screenNumberEnabled() || total * 18 > w - 16) {
    char counter[8];
    snprintf(counter, sizeof(counter), "%u/%u", page, total);
    cardText(counter, w / 2 - 40, top + footer / 2, 80, footer, kMint, kLuaBackground);
  } else {
    for (uint8_t i = 0; i < total; ++i) {
      const int16_t x = (w - (total - 1) * 18) / 2 + i * 18;
      if (i + 1 == page) tft->fillRoundRect(x - 7, top + footer / 2 - 2, 14, 5, 2, kMint);
      else tft->fillCircle(x, top + footer / 2, 2, kMuted);
    }
  }
}
#endif

TftIli9341::TileBounds TftIli9341::tileBounds(uint8_t tile, uint8_t tiles) const {
  if (tiles == 8) {
    const int16_t top = tile * viewHeight() / 8;
    return {0, int16_t(clockBarHeight + top), tft->width(),
            int16_t((tile + 1) * viewHeight() / 8 - top)};
  }
  const uint8_t columns = tiles == 4 ? 2 : 1;
  const uint8_t rows = tiles == 1 ? 1 : 2;
  const uint8_t column = tile % columns;
  const uint8_t line = tile / columns;
  const int16_t left = column == 0 ? 8 : 4;
  const int16_t right = column + 1 == columns ? 8 : 4;
  const int16_t top = line == 0 ? 8 : 4;
  const int16_t bottom = line + 1 == rows ? 8 : 4;
  return {int16_t(column * (tft->width() / columns) + left),
          int16_t(clockBarHeight + line * (viewHeight() / rows) + top),
          int16_t(tft->width() / columns - left - right),
          int16_t(viewHeight() / rows - top - bottom)};
}

TftIli9341::TileBounds TftIli9341::confirmationButtonBounds(uint8_t button) const {
  const int16_t cellWidth = tft->width() / 2;
  return {int16_t(button * cellWidth + 8), int16_t(clockBarHeight + viewHeight() / 2 + 8),
          int16_t(cellWidth - 16), 56};
}

#ifdef SUPLA_HVAC
TftIli9341::ThermostatGeometry TftIli9341::thermostatGeometry(uint8_t tile, bool compact) const {
  const bool landscape = tft->width() > tft->height();
  const int16_t tileHeight = compact ? viewHeight() / 2 : viewHeight();
  const int16_t tileTop = clockBarHeight + (compact ? tile * tileHeight : 0);
  const int16_t titleHeight = (namedTiles & (1U << tile)) ? 18 : 0;
  const int16_t toolbarY = tileTop + tileHeight -
      (compact ? tileFooterHeight(tile) : thermostatMenuEnabled() ? 40 : 12);
  const int16_t contentTop = tileTop + (compact ? 12 : 17 + titleHeight);
  const int16_t maxRadius = compact ? (tft->width() / 2 - 24) / 2 :
      landscape ? (oledConfig.type == TFT_ST7796_4_0 ? 116 : (tft->width() * 3 / 5 - 24) / 2) :
      (tft->width() - 40) / 2;
  const bool landscapeTouch = !compact && landscape && touchReady && touchEnabled();
  const int16_t availableRadius = (toolbarY - contentTop - (compact || landscapeTouch ? 8 : landscape ? 24 : 62)) * 100 / 164;
  const int16_t radius = maxRadius < availableRadius ? maxRadius : availableRadius;
  const int16_t cx = compact ? tft->width() / 4 : landscape ? radius + 18 : tft->width() / 2;
  const int16_t cy = compact ? contentTop + (toolbarY - contentTop + radius * 35 / 100) / 2 :
      contentTop + radius - (landscapeTouch ? 2 : 0);
  return {toolbarY, radius, cx, cy};
}

TftIli9341::TileBounds TftIli9341::thermostatButtonBounds(const ThermostatGeometry& geometry, uint8_t button,
                                                       int16_t screenWidth, int16_t screenHeight) {
  const bool landscape = screenWidth > screenHeight;
  const int16_t x = geometry.cx + (button ? 30 : -30) - 26;
  const int16_t y = landscape ? geometry.toolbarY - 46 : geometry.cy + geometry.radius * 65 / 100 - 24;
  return {x, y, 52, 44};
}
#endif

#ifdef SUPLA_LUA_TFT
void TftIli9341::drawLuaCard(const NxLua::TftTile& tile) {
  const auto box = tileBounds(row, tilesPerPage);
  const bool wide = box.width >= 200 && box.height >= 110;
  constexpr uint16_t colors[] = {ILI9341_WHITE, kMint, kSky, kAmber, kCoral, kMuted};
  const uint16_t accent = colors[uint8_t(tile.style)];
  const char* title = tile.title;
  const bool tappable = tile.tappable;
  const uint8_t role = tile.icon == NxLua::TileIcon::None ? 255 : uint8_t(tile.icon) - 1;
  char text[48] = "—";
  if (tile.value[0])
    snprintf(text, sizeof(text), "%s%s%s", tile.value, tile.unit[0] ? " " : "", tile.unit);
  if (tilesPerPage == 8) {
    const uint16_t bg = row & 1 ? kLuaBackground : kLuaTile;
    const int16_t y = box.y + box.height / 2;
    const int16_t split = box.width / 2;
    const uint8_t band = box.height >= 28 ? 28 : 19;
    uint32_t key = accent | (uint32_t(tappable) << 16);
    for (const char* s : {title, static_cast<const char*>(text)})
      for (; *s; ++s) key = (key ^ uint8_t(*s)) * 16777619UL;
    if (rowModes[row] != 6 || valueHashes[row] != key) {
      if (rowModes[row] != 6) tft->fillRect(0, box.y, box.width, box.height, bg);
      cardText(title, 0, y, split, band, kCustomLabel, bg);
      cardText(text, split, y, box.width - split, band, accent, bg);
      tft->fillRect(0, box.y + 3, 3, box.height - 6, tappable ? kMint : bg);
      rowModes[row] = 6;
      valueHashes[row] = key;
      valid[row] = iconValid[row] = false;
    }
    return;
  }

  constexpr uint8_t cardMode = 6;
  const uint16_t bg = kLuaTile;
  uint32_t key = (2166136261UL ^ accent) * 16777619UL;
  key = (key ^ role) * 16777619UL;
  key = (key ^ tappable) * 16777619UL;
  for (const char* p = title; *p; ++p) key = (key ^ uint8_t(*p)) * 16777619UL;
  const bool fresh = rowModes[row] != cardMode || iconKeys[row] != key;
  if (fresh) {
    rowModes[row] = cardMode;
    iconKeys[row] = key;
    valid[row] = iconValid[row] = false;
    nativeValues &= ~(1U << row);
    const int radius = 10;
    tft->fillRoundRect(box.x, box.y, box.width, box.height, radius, bg);
    tft->drawRoundRect(box.x, box.y, box.width, box.height, radius, tappable ? kMint : kLuaEdge);
    const int16_t x = box.x + (wide ? 23 : 15), y = box.y + (wide ? 21 : 16);
    const int16_t indent = role == 255 ? 8 : wide ? 43 : 29;
    cardText(title, box.x + indent, y, box.width - indent - 8, wide ? 28 : 19, kCustomLabel, bg);
    if (role != 255) {
      const int r = wide ? 8 : 5;
      if (role < 2) {
        drawMeasurementIcon(tft, role == 1, x, y, wide ? 1.15f : 0.8f, accent, bg);
      } else if (role == 2) {
        tft->fillCircle(x, y - 2, r, accent);
        tft->fillCircle(x, y - 2, r - 2, bg);
        tft->fillRoundRect(x - r / 2, y + r - 2, r, 4, 1, accent);
        tft->drawFastHLine(x - r / 2 + 1, y + r + 3, r - 2, accent);
      } else {
        tft->fillTriangle(x, y - 2 * r, x + r, y - 2 * r, x - r, y + 2, accent);
        tft->fillTriangle(x - r, y + 2, x + r, y - 2, x - r / 2, y + 2 * r, accent);
      }
    }
  }
  uint32_t hash = key;
  for (const char* p = text; *p; ++p) hash = (hash ^ uint8_t(*p)) * 16777619UL;
  if (!fresh && valueHashes[row] == hash) return;
  valueHashes[row] = hash;
  const int16_t y = box.y + box.height / 2 + (wide ? 7 : 6);
  cardText(text, box.x + 6, y, box.width - 12, wide ? 56 : 38, accent, bg);
}

void TftIli9341::drawLuaWeather(const NxLua::Weather& weather) {
  const uint32_t age = (millis() - weather.updated) / 60000U;
  const uint32_t stamp = weather.updated;
  const int16_t w = tft->width(), top = clockBarHeight + 5, h = viewHeight() / 2 - 8;
  const bool wide = w >= 440;
  const auto icon = [&](NxLua::WeatherIcon type, int16_t x, int16_t y, int r) {
    using Icon = NxLua::WeatherIcon;
    if (type == Icon::Sun || type == Icon::Partly) {
      const int cx = type == Icon::Sun ? x : x - r / 2, cy = type == Icon::Sun ? y : y - r / 3;
      tft->fillCircle(cx, cy, r / 2, kAmber);
      for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
          if (dx || dy) tft->drawLine(cx + dx * (r * 2 / 3), cy + dy * (r * 2 / 3),
                                      cx + dx * r, cy + dy * r, kAmber);
      if (type == Icon::Sun) return;
    }
    const uint16_t cloud = type == Icon::Storm ? kMuted : ILI9341_WHITE;
    tft->fillCircle(x - r / 2, y, r / 2, cloud);
    tft->fillCircle(x, y - r / 4, r * 2 / 3, cloud);
    tft->fillCircle(x + r / 2, y, r / 2, cloud);
    tft->fillRect(x - r / 2, y, r, r / 2, cloud);
    if (type == Icon::Storm) tft->fillTriangle(x, y, x + r / 2, y, x - r / 3, y + r, kAmber);
    if (type == Icon::Fog) tft->drawFastHLine(x - r, y + r * 3 / 4, 2 * r, kMuted);
    for (int i = -1; i <= 1; ++i) {
      const int cx = x + i * r / 2;
      if (type == Icon::Snow) tft->fillCircle(cx, y + r * 4 / 5, 2, ILI9341_WHITE);
      if (type == Icon::Rain) tft->drawLine(cx, y + r * 2 / 3, cx - r / 5, y + r, kSky);
    }
  };
  const bool refresh = !valid[row] || hashes[row] != stamp;
  hashes[row] = stamp;
  valid[row] = true;
  if (!row && (refresh || valueHashes[0] != age)) {
    valueHashes[0] = age;
    if (refresh) {
      tft->fillRoundRect(4, top, w - 8, h, 9, kLuaTile);
      tft->drawRoundRect(4, top, w - 8, h, 9, kLuaEdge);
      const int16_t split = w * 2 / 3;
      icon(weather.icon, w / 7, top + h / 2, wide ? 31 : w >= 320 ? 21 : 15);
      cardText(weather.city, w / 4, top + h / 4, split - w / 4, wide ? 28 : 19, kCustomLabel, kLuaTile);
      char text[24];
      snprintf(text, sizeof(text), "%.1f °C", double(weather.temperature));
      if (char* dot = strchr(text, '.')) *dot = ',';
      cardText(text, w / 4, top + h * 2 / 3, split - w / 4, wide ? 56 : 38, ILI9341_WHITE, kLuaTile);
      snprintf(text, sizeof(text), "%u %%", weather.humidity);
      cardText(text, split, top + h / 4, w - split - 8, wide ? 28 : 19, kSky, kLuaTile);
      snprintf(text, sizeof(text), "%.0f km/h", double(weather.wind));
      cardText(text, split, top + h / 2, w - split - 8, wide ? 28 : 19, kMint, kLuaTile);
    }
    char elapsed[20];
    snprintf(elapsed, sizeof(elapsed), "%lu min", static_cast<unsigned long>(age));
    cardText(elapsed, w * 2 / 3, top + h * 4 / 5, w / 3 - 8, 19, age >= 60 ? kAmber : kMuted, kLuaTile);
  }
  if (refresh) {
    const int16_t x = row * w / 4 + 3, y = top + h + 6, available = w / 4 - 6;
    tft->fillRoundRect(x, y, available, h, 8, kLuaTile);
    tft->drawRoundRect(x, y, available, h, 8, kLuaEdge);
    const auto& day = weather.forecast[row];
    cardText(day.day, x + 3, y + h / 6, available - 6, wide ? 28 : 19, kCustomLabel, kLuaTile);
    icon(day.icon, x + available / 2, y + h / 2, wide ? 18 : 12);
    char text[16];
    snprintf(text, sizeof(text), "%.0f°", double(day.temperature));
    cardText(text, x + 3, y + h * 5 / 6, available - 6, wide ? 28 : 19, ILI9341_WHITE, kLuaTile);
  }
  row = (row + 1) % 4;
}
#endif

void TftIli9341::drawTile(uint8_t mode) {
  if (rowModes[row] == mode)
    return;
  rowModes[row] = mode;
  valid[row] = false;
  nativeValues &= ~(1U << row);
  iconValid[row] = false;
  if (mode == 1 && panelState == PanelState::ConfirmOff && touchReady && touchEnabled()) {
    tft->fillRect(0, clockBarHeight + row * (viewHeight() / 2), tft->width(), viewHeight() / 2, kBackground);
    return;
  }
  if (gridLayout) {
    const auto bounds = tileBounds(row, tilesPerPage);
    tft->fillRoundRect(bounds.x, bounds.y, bounds.width, bounds.height, customStyle ? 6 : 10,
                       mode == kOfflineMode ? kOfflineTile : customStyle ? kCustomTile : kTile);
    if (!customStyle) tft->drawRoundRect(bounds.x, bounds.y, bounds.width, bounds.height, 10,
                       mode == kOfflineMode ? kTile : 0x426A);
    return;
  }
  tft->drawRoundRect(6, clockBarHeight + row * (viewHeight() / 2) + 6, width * 2 - 12, height * 2 - 12, 8,
                     mode == 1 ? kAccent : kBorder);
}

void TftIli9341::drawIcon(const oledStruct& screen, bool active, bool stacked) {
  const bool offline = rowModes[row] == kOfflineMode;
  const uint16_t background = offline ? kOfflineTile : customStyle ? kCustomTile : kTile;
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
                         icon == 1 || icon == 6 ? ILI9341_ORANGE :
                         icon == 2 ? 0x349F : icon == 4 ? 0xA55F : icon == 5 ? ILI9341_YELLOW : kAccent;
  const bool compact = tilesPerPage == 4 && stacked;
  const uint32_t key = (uint32_t(icon) << 16) | color | (compact ? 0x1000000UL : 0) |
                       (uint32_t(screen.binaryIcon) << 25);
  const bool repositioned = iconValid[row] && ((iconKeys[row] ^ key) & 0x1000000UL);
  if (iconValid[row] && iconKeys[row] == key)
    return;
  iconKeys[row] = key;
  iconValid[row] = true;
  if (gridLayout) {
    const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
    const int16_t tileWidth = tft->width() / columns;
    const bool portrait = tft->height() > tft->width() && tilesPerPage != 1;
    if (repositioned) {
      tft->fillRect((row % columns) * tileWidth + 8,
                     clockBarHeight + (row / columns) * (viewHeight() / rows) + 8,
                     tileWidth - 16, viewHeight() / rows - 8 - tileFooterHeight(row), background);
      nativeValues &= ~(1U << row);
      valid[row] = false;
    }
    const int16_t bodyHeight = viewHeight() / rows - (portrait ? 56 : 12) - tileFooterHeight(row);
    const int16_t maxRadius = portrait || icon == 5 ? 20 : tileWidth / (tileWidth < 160 ? 8 : 6);
    const int16_t radius = maxRadius < (bodyHeight - 8) / 2 ? maxRadius : (bodyHeight - 8) / 2;
    const int16_t valueLimit = icon == 9 || icon == 5 ? 240 : 170;
    const int16_t valueWidth = portrait ? tileWidth - 24 : tileWidth - 30 - radius * 2 < valueLimit ? tileWidth - 30 - radius * 2 : valueLimit;
    const int16_t x = (row % columns) * (tft->width() / columns) +
                      (portrait || compact ? tileWidth / 2 : (tileWidth - (radius * 2 + 6 + valueWidth)) / 2 + radius);
    const int16_t y = clockBarHeight + (row / columns) * (viewHeight() / rows) +
                      (compact ? (portrait ? 12 : 6) : portrait ? 10 : 12 + bodyHeight / 2 - 22);
    const float stateScale = tilesPerPage == 2 && (icon == 7 || icon == 8) ? 2 : tilesPerPage == 4 ? 1.5f : 1;
    const float symbolScale = tilesPerPage == 2 ? 2 : tilesPerPage == 4 ? 1.5f : 1;
    const int16_t stateY = y + 20;
    if (icon == 8 && screen.binaryIcon) {
      const int16_t iconRadius = portrait ? 23 : compact ? 17 : radius;
      const int16_t centerY = portrait
          ? clockBarHeight + (row / columns) * (viewHeight() / rows) + 32 : stateY;
      const int16_t diameter = 2 * iconRadius + 1;
      tft->fillRect(x - iconRadius, centerY - iconRadius, diameter, diameter, background);
      drawBinaryIcon(tft, screen.binaryIcon, x, centerY, iconRadius, color, background, active);
      return;
    }
    if (compact)
      tft->fillRect(x - 34, clockBarHeight + (row / columns) * (viewHeight() / rows) + 8,
                     68, portrait ? 46 : 36, background);
    else if (tilesPerPage == 4)
      tft->fillRect(x - 24, stateY - 20, 48, 40, background);
    else if (stateScale == 2)
      tft->fillRect(x - 30, stateY - 20, 60, 40, background);
    else if (tilesPerPage == 2 && (icon == 1 || icon == 2 || icon == 6))
      tft->fillRect(x - 20, stateY - (portrait ? 21 : 28), 40, portrait ? 43 : 56, background);
    else if (tilesPerPage == 2)
      tft->fillRect(x - (icon == 5 ? 24 : 30), stateY - 22, icon == 5 ? 48 : 60, 45, background);
    else if ((!portrait && !customStyle && tilesPerPage != 4) || (radius >= 30 && (icon == 1 || icon == 2)))
      tft->fillRect(x - 20, y - 8, 40, 56, background);
    else
      tft->fillRect(x - 16, y + 8, 32, 28, background);
    if (compact && (icon == 1 || icon == 2 || icon == 6)) {
      drawMeasurementIcon(tft, icon == 2, x, stateY, portrait ? 1.5f : 1.25f, color, background);
      return;
    }
    if ((tilesPerPage == 2 && (icon == 1 || icon == 2 || icon == 6)) ||
        (((!portrait && !customStyle && tilesPerPage != 4) || radius >= 30) && (icon == 1 || icon == 2))) {
      drawMeasurementIcon(tft, icon == 2, x, stateY + (portrait ? 1 : 0),
                          portrait ? 1.5f : 2.0f, color, background);
      return;
    }
    switch (icon) {
      case 1:
      case 6:
      case 2:
        drawMeasurementIcon(tft, icon == 2, x, y + 21, 1, color, background);
        break;
      case 3: {
        const int16_t gaugeRadius = symbolScale == 2 ? 20 : tilesPerPage == 4 ? 14 : 11;
        tft->drawCircle(x, stateY, gaugeRadius, color);
        tft->drawCircle(x, stateY, gaugeRadius - 1, color);
        for (int angle = 210; angle <= 330; angle += 60) {
          const float a = angle * 0.0174532925f;
          tft->drawLine(x + lroundf(cosf(a) * (gaugeRadius - 4)), stateY + lroundf(sinf(a) * (gaugeRadius - 4)),
                        x + lroundf(cosf(a) * (gaugeRadius - 2)), stateY + lroundf(sinf(a) * (gaugeRadius - 2)), color);
        }
        tft->drawLine(x, stateY, x + 6 * symbolScale, stateY - 6 * symbolScale, color);
        tft->drawLine(x, stateY + 1, x + 6 * symbolScale, stateY - 6 * symbolScale + 1, color);
        tft->fillCircle(x, stateY, 2 * symbolScale, color);
        tft->fillRect(x - 5 * symbolScale, stateY + 7 * symbolScale, 10 * symbolScale, symbolScale, color);
        break;
      }
      case 4:
        tft->fillRoundRect(x - 13 * symbolScale, stateY - 7 * symbolScale,
                           26 * symbolScale, 14 * symbolScale, 2 * symbolScale, color);
        tft->fillRoundRect(x - 12 * symbolScale, stateY - 6 * symbolScale,
                           24 * symbolScale, 12 * symbolScale, symbolScale, background);
        for (uint8_t i = 0; i < 4; ++i)
          tft->fillRect(x - 9 * symbolScale + i * 6 * symbolScale, stateY - 6 * symbolScale,
                         symbolScale, (i & 1 ? 5 : 8) * symbolScale, color);
        break;
      case 5: {
        constexpr int8_t boltX[] = {1, -8, -1, -3, 8, 1};
        constexpr int8_t boltY[] = {-10, 2, 2, 10, -3, -3};
        for (uint8_t i = 0; i < 6; ++i) {
          const uint8_t next = (i + 1) % 6;
          tft->fillTriangle(x, stateY, x + boltX[i] * symbolScale, stateY + boltY[i] * symbolScale,
                            x + boltX[next] * symbolScale, stateY + boltY[next] * symbolScale, color);
        }
        break;
      }
      case 7:
        tft->fillRoundRect(x - 14 * stateScale, stateY - int16_t(7 * stateScale),
                           28 * stateScale, 14 * stateScale, 7 * stateScale, color);
        if (!active)
          tft->fillRoundRect(x - 12 * stateScale, stateY - int16_t(5 * stateScale),
                             24 * stateScale, 10 * stateScale, 5 * stateScale, background);
        tft->fillCircle(x + (active ? 7 : -7) * stateScale, stateY,
                        5 * stateScale, active ? ILI9341_WHITE : color);
        break;
      case 8:
        tft->fillRect(x - 14 * stateScale, stateY - stateScale, 7 * stateScale, 2 * stateScale, color);
        tft->fillRect(x + 7 * stateScale, stateY - stateScale, 7 * stateScale, 2 * stateScale, color);
        tft->drawCircle(x - 6 * stateScale, stateY, 2 * stateScale, color);
        tft->drawCircle(x + 6 * stateScale, stateY, 2 * stateScale, color);
        for (int16_t offset = 0; offset < 2 * stateScale; ++offset)
          tft->drawLine(x - 4 * stateScale, stateY + offset, x + (active ? 4 : 2) * stateScale,
                        stateY + (active ? 0 : -8) * stateScale + offset, color);
        break;
      case 9: {
        const int16_t clockRadius = symbolScale == 2 ? 20 : tilesPerPage == 4 ? 14 : 11;
        tft->drawCircle(x, stateY, clockRadius, color);
        tft->drawCircle(x, stateY, clockRadius - 1, color);
        tft->fillRect(x, stateY - 7 * symbolScale, symbolScale, 8 * symbolScale, color);
        for (int16_t offset = 0; offset < symbolScale; ++offset)
          tft->drawLine(x, stateY + offset, x + 6 * symbolScale, stateY + 4 * symbolScale + offset, color);
        tft->fillCircle(x, stateY, symbolScale, color);
        break;
      }
      default:
        tft->drawCircle(x, stateY, 10 * symbolScale, color);
        tft->drawCircle(x, stateY, 10 * symbolScale - 1, color);
        tft->fillRect(x - symbolScale / 2, stateY - 2 * symbolScale, symbolScale + 1, 8 * symbolScale, color);
        tft->fillCircle(x, stateY - 6 * symbolScale, symbolScale, color);
        break;
    }
    return;
  }
}

bool TftIli9341::drawValue(const char* value, const char* unit, uint16_t valueColor) {
  const auto* screen = customStyle ? &customScreens[row] : firstFrame + row < count ? &screens[firstFrame + row] : nullptr;
  const bool celsius = screen && screen->kind == DisplayKind::Temperature && unit[0];
  const bool clock = screen && screen->kind == DisplayKind::Clock;
  const bool meter = screen && (screen->kind == DisplayKind::Voltage || screen->kind == DisplayKind::Current ||
                                     screen->kind == DisplayKind::Power || screen->kind == DisplayKind::ImportedEnergy);
  const bool meterStatus = meter && (valueColor == kBorder || valueColor == kCustomLabel);
  const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
  const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
  const int16_t tileWidth = tft->width() / columns;
  const bool portrait = tft->height() > tft->width() && tilesPerPage != 1;
  const bool compact = tilesPerPage == 4;
  const int16_t bodyTop = portrait ? 56 : compact ? 44 : 12;
  const int16_t bodyHeight = viewHeight() / rows - bodyTop - tileFooterHeight(row);
  const int16_t maxRadius = portrait || meter ? 20 : tileWidth / (tileWidth < 160 ? 8 : 6);
  const int16_t radius = maxRadius < (bodyHeight - 8) / 2 ? maxRadius : (bodyHeight - 8) / 2;
  const int16_t valueLimit = clock || meter ? 240 : 170;
  const int16_t valueWidth = portrait || compact ? tileWidth - 24 : tileWidth - 30 - radius * 2 < valueLimit ? tileWidth - 30 - radius * 2 : valueLimit;
  const int16_t valueLeft = portrait || compact ? 12 : (tileWidth - (radius * 2 + 6 + valueWidth)) / 2 + radius * 2 + 6;
  const int16_t left = (row % columns) * (tft->width() / columns) + valueLeft;
  const int16_t top = clockBarHeight + (row / columns) * (viewHeight() / rows) + bodyTop;
  const int16_t maxValueHeight = clock || meter || (customStyle && tilesPerPage == 1) ? 80 : 42;
  const int16_t availableHeight = bodyHeight < maxValueHeight ? bodyHeight : maxValueHeight;
  int16_t vx, vy, ux, uy;
  uint16_t vw, vh, uw, uh;
  tft->setTextSize(1);
  tft->setTextWrap(false);
  tft->setFont();
  tft->getTextBounds(celsius ? "C" : unit, 0, 0, &ux, &uy, &uw, &uh);
  if (celsius) uw += 6;
  const bool unitBelow = meter && (tilesPerPage == 2 || (compact && portrait)) && !meterStatus && unit[0];
  const uint8_t unitScale = availableHeight >= (unitBelow ? 32 : 16) &&
      2 * uw <= (unitBelow ? valueWidth : valueWidth - 24) ? 2 : 1;
  uw *= unitScale;
  uh *= unitScale;
  uy = -int16_t(uh);
  const int16_t unitWidth = unitBelow ? 0 : uw;
  const int16_t gap = unitBelow ? 0 : unit[0] ? 8 : 0;
  const int16_t numberHeight = availableHeight - (unitBelow ? uh + 5 : 0);
  const GFXfont* font = meterStatus ? &FreeSans12pt7b : compact || clock || meter || tileWidth >= 240 ? &FreeSans24pt7b : &FreeSans18pt7b;
  tft->setFont(font);
  tft->setTextSize(1);
  tft->getTextBounds(value, 0, 0, &vx, &vy, &vw, &vh);
  if (vw + gap + unitWidth > valueWidth || vh > numberHeight) {
    font = &FreeSans18pt7b;
    tft->setFont(font); tft->setTextSize(1);
    tft->getTextBounds(value, 0, 0, &vx, &vy, &vw, &vh);
  }
  if (vw + gap + unitWidth > valueWidth || vh > numberHeight) {
    font = &FreeSans12pt7b;
    tft->setFont(font);
    tft->getTextBounds(value, 0, 0, &vx, &vy, &vw, &vh);
  }
  if (vw + gap + unitWidth > valueWidth || vh > numberHeight) {
    font = nullptr;
    tft->setFont();
    tft->getTextBounds(value, 0, 0, &vx, &vy, &vw, &vh);
    vy = -int16_t(vh);
  }
  const int16_t minY = !unitBelow && unit[0] && uy < vy ? uy : vy;
  const int16_t maxY = !unitBelow && unit[0] && uy + int16_t(uh) > vy + int16_t(vh) ? uy + int16_t(uh) : vy + int16_t(vh);
  const int16_t contentHeight = maxY - minY + (unitBelow ? uh + 5 : 0);
  if (vw + gap + unitWidth > valueWidth || contentHeight > availableHeight) {
    tft->setFont();
    tft->setTextWrap(true);
    tft->setTextSize(1);
    return false;
  }
  uint32_t hash = 2166136261UL;
  for (const char* p = value; *p; ++p) hash = (hash ^ uint8_t(*p)) * 16777619UL;
  hash = (hash ^ 0xFF) * 16777619UL;
  for (const char* p = unit; *p; ++p) hash = (hash ^ uint8_t(*p)) * 16777619UL;
  hash = (hash ^ valueColor) * 16777619UL;
  if (!(nativeValues & (1U << row)) || valueHashes[row] != hash) {
    const int16_t bandTop = top + (bodyHeight - availableHeight) / 2;
    const int16_t x = left + (valueWidth - vw - gap - unitWidth) / 2;
    const int16_t baseline = bandTop + (availableHeight - contentHeight) / 2 - minY;
    const bool previouslyNative = nativeValues & (1U << row);
    tft->fillRect(left, previouslyNative ? bandTop : top, valueWidth,
                   previouslyNative ? availableHeight : bodyHeight,
                   customStyle ? (rowModes[row] == kOfflineMode ? kOfflineTile : kCustomTile) : kTile);
    tft->setTextColor(valueColor);
    tft->setCursor(x - vx, baseline + (font ? 0 : vy));
    tft->print(value);
    const int16_t unitX = unitBelow ? left + (valueWidth - uw) / 2 : x + vw + gap;
    const int16_t unitY = unitBelow ? baseline + maxY + 5 : baseline + uy;
    drawTileUnit(tft, unit, celsius, unitX, unitY, unitScale, kCustomUnit);
    valueHashes[row] = hash;
  }
  nativeValues |= 1U << row;
  tft->setTextSize(1);
  tft->setFont();
  tft->setTextWrap(true);
  return true;
}

void TftIli9341::drawListRow(const oledStruct* screen) {
  const auto bounds = tileBounds(row, 8);
  const int16_t top = bounds.y;
  const int16_t rowHeight = bounds.height;
  const bool empty = !screen || screen->screenIndex == 255;
  const bool offline = !empty && screen->channel && !screen->channel->isStateOnline();
  const uint16_t background = offline ? kOfflineTile : row & 1 ? kBackground : kCustomTile;
  const uint8_t mode = empty ? 3 : offline ? kOfflineMode : 0;
  if (rowModes[row] != mode || !valid[row]) {
    tft->fillRect(0, top, width, rowHeight, background);
    rowModes[row] = mode;
    valid[row] = iconValid[row] = false;
  }
  listValueLeft = width - 4;
  listValueColor = offline ? kBorder : kCustomValue;
  if (empty) return;

  char fallback[48], value[96] = "--", compact[48] = {};
  const char* name = screenName(screen->screenIndex);
  if (!name[0]) {
    if (screen->kind == DisplayKind::Clock) strlcpy(fallback, S_CLOCK, sizeof(fallback));
    else if (screen->channel)
      snprintf(fallback, sizeof(fallback), S_CHANNEL_FMT, unsigned(screen->channel->getChannelNumber()));
    else strlcpy(fallback, S_UNAVAILABLE, sizeof(fallback));
    name = fallback;
  }
  const bool state = screen->kind == DisplayKind::Relay || screen->kind == DisplayKind::Binary;
  bool on = false, heating = false, cooling = false;
  uint16_t iconColor = offline ? kBorder : state ? kCustomOff :
      screen->kind == DisplayKind::Humidity ? uint16_t(0x349F) :
      screen->kind == DisplayKind::Temperature || screen->kind == DisplayKind::TemperatureHumidity ||
      screen->kind == DisplayKind::Thermostat ? ILI9341_ORANGE : kAccent;
  if (!offline) {
    if (screen->kind == DisplayKind::Clock) {
      auto clock = SuplaDevice.getClock();
      if (clock && clock->isReady())
        snprintf(value, sizeof(value), "%02d:%02d", clock->getHour(), clock->getMin());
      else strlcpy(value, "--:--", sizeof(value));
    }
#ifdef SUPLA_HVAC
    else if (screen->kind == DisplayKind::Thermostat && screen->hvac) {
      DisplayThermostat reading;
      DisplayCommon::readThermostat(screen->hvac, reading);
      char current[16], target[16];
      getTempString(isfinite(reading.current) ? reading.current : TEMPERATURE_NOT_AVAILABLE, current, sizeof(current));
      getTempString(reading.setpoint == INT16_MIN ? TEMPERATURE_NOT_AVAILABLE : reading.setpoint * 0.01,
                    target, sizeof(target));
      const auto channel = screen->hvac->getChannel();
      heating = channel && channel->isHvacFlagHeating();
      cooling = channel && channel->isHvacFlagCooling();
      snprintf(value, sizeof(value), "%s>%s°C %s", current, target,
               reading.mode == SUPLA_HVAC_MODE_OFF ? "OFF" : reading.weekly ? "Auto" : S_MANUAL);
      if (reading.mode == SUPLA_HVAC_MODE_OFF) listValueColor = kCustomOff;
    }
#endif
    else if (screen->kind == DisplayKind::TemperatureHumidity) {
      auto measurement = *screen;
      measurement.kind = DisplayKind::Temperature;
      DisplayReading temperature, humidity;
      DisplayCommon::readScreen(measurement, temperature);
      measurement.kind = DisplayKind::Humidity;
      DisplayCommon::readScreen(measurement, humidity);
      char current[16], relative[16];
      getTempString(temperature.available && isfinite(temperature.numbers[0]) ?
                    temperature.numbers[0] : TEMPERATURE_NOT_AVAILABLE, current, sizeof(current));
      if (humidity.available && isfinite(humidity.numbers[0]) && humidity.numbers[0] >= 0 && humidity.numbers[0] <= 100)
        snprintf(relative, sizeof(relative), "%.1f", humidity.numbers[0]);
      else strlcpy(relative, "--", sizeof(relative));
      snprintf(value, sizeof(value), "%s°C / %s%%", current, relative);
    }
    else if (screen->kind == DisplayKind::ElectricitySummary) {
      auto ext = screen->channel ? screen->channel->getExtValue() : nullptr;
      auto meter = ext ? reinterpret_cast<TElectricityMeter_ExtendedValue_V3*>(ext->value) : nullptr;
      if (meter) {
        const DisplayKind metrics[] = {DisplayKind::Power, DisplayKind::ImportedEnergy, DisplayKind::Voltage, DisplayKind::Current};
        const uint32_t flags[] = {EM_VAR_POWER_ACTIVE, EM_VAR_FORWARD_ACTIVE_ENERGY, EM_VAR_VOLTAGE, EM_VAR_CURRENT};
        const char* units[] = {"W", "kWh", "V", "A"};
        const uint8_t precision[] = {0, 2, 0, 1};
        char fields[4][20];
        for (uint8_t i = 0; i < 4; ++i) {
          DisplayReading reading;
          auto measurement = *screen;
          measurement.kind = metrics[i];
          if (i == 1) {
            reading.available = true;
            for (uint8_t phase = 0; phase < 3; ++phase)
              reading.numbers[0] += meter->total_forward_active_energy[phase] / 100000.0;
          } else DisplayCommon::readScreen(measurement, reading);
          double number = reading.count > 1 ? reading.aggregate : reading.numbers[0];
          if (i == 0 && (meter->measured_values & EM_VAR_POWER_ACTIVE_KW)) number *= 1000;
          if (i == 3 && (meter->measured_values & EM_VAR_CURRENT_OVER_65A)) number *= 10;
          if (reading.available && !reading.error && (meter->measured_values & flags[i]) && isfinite(number))
            snprintf(fields[i], sizeof(fields[i]), "%.*f%s", precision[i], number, units[i]);
          else snprintf(fields[i], sizeof(fields[i]), "--%s", units[i]);
        }
        snprintf(value, sizeof(value), "%s %s %s %s", fields[0], fields[1], fields[2], fields[3]);
        snprintf(compact, sizeof(compact), "%s %s", fields[0], fields[1]);
      }
    }
    else if (screen->channel) {
      DisplayReading reading;
      auto ext = screen->channel->getExtValue();
      auto meter = ext && (screen->kind == DisplayKind::ImportedEnergy || screen->kind == DisplayKind::Power ||
                           screen->kind == DisplayKind::Voltage || screen->kind == DisplayKind::Current) ?
          reinterpret_cast<TElectricityMeter_ExtendedValue_V3*>(ext->value) : nullptr;
      if (screen->kind == DisplayKind::ImportedEnergy) {
        if (meter && (meter->measured_values & EM_VAR_FORWARD_ACTIVE_ENERGY)) {
          reading.available = true;
          for (uint8_t phase = 0; phase < 3; ++phase)
            reading.numbers[0] += meter->total_forward_active_energy[phase] / 100000.0;
        }
      } else DisplayCommon::readScreen(*screen, reading);
      double number = reading.count > 1 ? reading.aggregate : reading.numbers[0];
      const char* unit = reading.unit;
      uint8_t precision = 1;
      switch (screen->kind) {
        case DisplayKind::Temperature: unit = "°C"; break;
        case DisplayKind::Humidity: unit = "%"; break;
        case DisplayKind::Pressure: unit = "hPa"; precision = 0; break;
        case DisplayKind::Distance: unit = "m"; precision = 2; break;
        case DisplayKind::Voltage: unit = "V"; break;
        case DisplayKind::Current: unit = "A"; break;
        case DisplayKind::Power: unit = "W"; break;
        case DisplayKind::ImportedEnergy: unit = "kWh"; precision = 2; break;
        default: break;
      }
      if (meter) {
        if (screen->kind == DisplayKind::Power) {
          reading.available &= bool(meter->measured_values & EM_VAR_POWER_ACTIVE);
          if (meter->measured_values & EM_VAR_POWER_ACTIVE_KW) number *= 1000;
        } else if (screen->kind == DisplayKind::Current) {
          reading.available &= bool(meter->measured_values & EM_VAR_CURRENT);
          if (meter->measured_values & EM_VAR_CURRENT_OVER_65A) number *= 10;
        } else if (screen->kind == DisplayKind::Voltage)
          reading.available &= bool(meter->measured_values & EM_VAR_VOLTAGE);
      }
      const bool validNumber = isfinite(number) &&
          (screen->kind != DisplayKind::Temperature || number != TEMPERATURE_NOT_AVAILABLE) &&
          (screen->kind != DisplayKind::Humidity || (number >= 0 && number <= 100));
      if (reading.available && !reading.error && validNumber) {
        if (state) {
          on = number != 0;
          strlcpy(value, on ? "ON" : "OFF", sizeof(value));
          listValueColor = iconColor = on ? kCustomOn : kCustomOff;
        } else snprintf(value, sizeof(value), "%.*f%s", precision, number, unit);
      }
    }
  }

  const uint8_t* nameFont = pgm_read_byte(ArialMT_Win1250_Plain_24 + 1) <= height ?
                              ArialMT_Win1250_Plain_24 : ArialMT_Win1250_Plain_16;
  const int16_t measuredName = textWidth(name, nameFont);
  const int16_t reservedName = measuredName < width / 4 ? measuredName : width / 4;
  const int16_t maxValueWidth = width - 32 - 8 - 4 - reservedName;
  if (compact[0] && textWidth(value, ArialMT_Win1250_Plain_10) > maxValueWidth)
    strlcpy(value, compact, sizeof(value));
  const uint8_t* valueFont = ArialMT_Win1250_Plain_10;
  for (const auto* font : {ArialMT_Win1250_Plain_24, ArialMT_Win1250_Plain_16, ArialMT_Win1250_Plain_10}) {
    if (pgm_read_byte(font + 1) <= height && textWidth(value, font) <= maxValueWidth) {
      valueFont = font;
      break;
    }
  }
  if (textWidth(value, valueFont) > maxValueWidth) strlcpy(value, "--", sizeof(value));
  const int16_t valueWidth = textWidth(value, valueFont);
  listValueLeft = width - 4 - valueWidth;
  const int16_t textHeight = rowHeight < height ? rowHeight : height;
  drawText((textHeight - pgm_read_byte(valueFont + 1)) / 2, value, valueFont, listValueLeft, valueWidth);
  const int16_t nameWidth = listValueLeft - 8 - 32;
  drawText((textHeight - pgm_read_byte(nameFont + 1)) / 2, name, nameFont, 32,
            measuredName < nameWidth ? measuredName : nameWidth);

  const uint32_t iconKey = (uint32_t(screen->kind) << 16) | iconColor |
                           (uint32_t(on) << 24) | (uint32_t(heating) << 25) | (uint32_t(cooling) << 26) |
                           (uint32_t(screen->binaryIcon) << 27);
  if (iconValid[row] && iconKeys[row] == iconKey) return;
  tft->fillRect(0, top, 28, rowHeight, background);
  const int16_t x = 13, y = top + rowHeight / 2;
  switch (screen->kind) {
    case DisplayKind::Temperature:
    case DisplayKind::TemperatureHumidity:
    case DisplayKind::Thermostat:
    case DisplayKind::Humidity:
      drawMeasurementIcon(tft, screen->kind == DisplayKind::Humidity, x, y, 0.75f, iconColor, background);
      if (heating || cooling) tft->fillCircle(24, top + 6, 2, heating ? uint16_t(0xFC20) : uint16_t(0x3DDF));
      break;
    case DisplayKind::Relay:
      tft->fillRoundRect(x - 10, y - 5, 20, 10, 5, iconColor);
      if (!on) tft->fillRoundRect(x - 8, y - 3, 16, 6, 3, background);
      tft->fillCircle(x + (on ? 5 : -5), y, 3, on ? ILI9341_WHITE : iconColor);
      break;
    case DisplayKind::Binary:
      if (screen->binaryIcon) {
        const int16_t iconRadius = rowHeight >= 27 ? 12 : (rowHeight - 3) / 2;
        drawBinaryIcon(tft, screen->binaryIcon, x, y, iconRadius, iconColor, background, on);
        break;
      }
      tft->drawFastHLine(x - 10, y, 5, iconColor);
      tft->drawFastHLine(x + 5, y, 5, iconColor);
      tft->drawCircle(x - 4, y, 2, iconColor);
      tft->drawCircle(x + 4, y, 2, iconColor);
      tft->drawLine(x - 3, y, x + (on ? 3 : 2), y - (on ? 0 : 6), iconColor);
      break;
    case DisplayKind::Pressure:
    case DisplayKind::Clock:
      tft->drawCircle(x, y, 8, iconColor);
      tft->drawLine(x, y, x + 4, y - 4, iconColor);
      if (screen->kind == DisplayKind::Clock) tft->drawFastVLine(x, y - 5, 6, iconColor);
      else tft->fillCircle(x, y, 2, iconColor);
      break;
    case DisplayKind::Distance:
      tft->drawRect(x - 9, y - 5, 18, 10, iconColor);
      for (uint8_t i = 0; i < 4; ++i) tft->drawFastVLine(x - 6 + i * 4, y - 4, i & 1 ? 3 : 5, iconColor);
      break;
    case DisplayKind::Voltage:
    case DisplayKind::Current:
    case DisplayKind::Power:
    case DisplayKind::ImportedEnergy:
    case DisplayKind::ElectricitySummary:
      tft->fillTriangle(x + 2, y - 9, x - 6, y + 1, x + 2, y + 1, iconColor);
      tft->fillTriangle(x - 2, y + 9, x + 6, y - 1, x - 2, y - 1, iconColor);
      break;
    default:
      for (uint8_t i = 0; i < 3; ++i) tft->drawFastHLine(x - 7, y - 5 + i * 5, 14, iconColor);
      break;
  }
  iconKeys[row] = iconKey;
  iconValid[row] = true;
}

void TftIli9341::drawScreen(const oledStruct& screen) {
  char name[kMaxNameBytes + 16];
  const char* title = screenName(screen.screenIndex);
  if (!title[0] && !pagesEnabled) {
    if (!screen.channel && screen.kind != DisplayKind::Clock) snprintf(name, sizeof(name), "%s", S_NO_DATA);
    else if (screen.kind == DisplayKind::Clock) snprintf(name, sizeof(name), "%s", S_CLOCK);
    else snprintf(name, sizeof(name), S_CHANNEL_FMT, screen.channelSensor);
    title = name;
  }
  if (screen.kind == DisplayKind::ImportedEnergy && !pagesEnabled) {
    const char* metric = S_ENERGY;
    const char* custom = screenName(screen.screenIndex);
    if (custom[0]) snprintf(name, sizeof(name), "%s / %s", metric, custom);
    else snprintf(name, sizeof(name), "%s #%u", metric, screen.channelSensor);
    title = name;
  }
  const int16_t titleWidth = width * pixelScale;
  drawText(0, title, ArialMT_Win1250_Plain_16, 12, titleWidth - 24, titleWidth);
  if (screen.kind == DisplayKind::ElectricitySummary) {
    const bool offline = rowModes[row] == kOfflineMode;
    const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
    const int16_t tileWidth = tft->width() / columns;
    const int16_t bodyHeight = viewHeight() / rows - 12 - tileFooterHeight(row);
    const int16_t valueWidth = tileWidth - 24;
    const int16_t left = (row % columns) * tileWidth + 12;
    const int16_t top = clockBarHeight + (row / columns) * (viewHeight() / rows) + 12;
    const int16_t headerHeight = 10;
    const int16_t metricHeight = (bodyHeight - headerHeight) / 4;
    const uint8_t unitScale = metricHeight >= 18 && valueWidth >= 180 ? 2 : 1;
    const int16_t labelWidth = 18 * unitScale + 6;
    const uint8_t phaseCount = (!screen.channel ||
        (screen.channel->getFlags() & (SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED | SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED))) ? 1 : 3;
    const uint32_t flags[] = {EM_VAR_POWER_ACTIVE, EM_VAR_FORWARD_ACTIVE_ENERGY, EM_VAR_VOLTAGE, EM_VAR_CURRENT};
    const DisplayKind kinds[] = {DisplayKind::Power, DisplayKind::ImportedEnergy, DisplayKind::Voltage, DisplayKind::Current};
    const char* units[] = {"W", "kWh", "V", "A"};
    auto ext = !offline && screen.channel ? screen.channel->getExtValue() : nullptr;
    auto meter = ext ? reinterpret_cast<TElectricityMeter_ExtendedValue_V3*>(ext->value) : nullptr;
    const GFXfont* fonts[] = {&FreeSans24pt7b, &FreeSans18pt7b, &FreeSans12pt7b, nullptr};
    uint8_t metricFont = 0;
    tft->setTextSize(1);
    tft->setTextWrap(false);
    for (; metricFont < 3; ++metricFont) {
      int16_t x, y;
      uint16_t w, h;
      tft->setFont(fonts[metricFont]);
      tft->getTextBounds("9999.99", 0, 0, &x, &y, &w, &h);
      if (w <= (valueWidth - labelWidth) / 3 && h <= metricHeight) break;
    }
    tft->setFont(fonts[metricFont]);
    char values[4][3][24];
    uint16_t availableFields = 0;
    uint32_t contentKey = (2166136261UL ^ phaseCount ^ (uint32_t(offline) << 8) ^ (uint32_t(metricFont) << 16)) * 16777619UL;
    for (uint8_t i = 0; i < 4; ++i) {
      DisplayReading reading;
      if (meter && (meter->measured_values & flags[i])) {
        if (i == 1) {
          reading.available = true;
          for (uint8_t phase = 0; phase < 3; ++phase)
            reading.numbers[0] += meter->total_forward_active_energy[phase] / 100000.0;
        } else {
          auto measurement = screen;
          measurement.kind = kinds[i];
          DisplayCommon::readScreen(measurement, reading);
          for (uint8_t phase = 0; phase < reading.count; ++phase) {
            if (i == 0 && (meter->measured_values & EM_VAR_POWER_ACTIVE_KW)) reading.numbers[phase] *= 1000;
            if (i == 3 && (meter->measured_values & EM_VAR_CURRENT_OVER_65A)) reading.numbers[phase] *= 10;
          }
        }
      }
      const uint8_t cells = i == 1 ? 1 : phaseCount;
      const int16_t cellWidth = (valueWidth - labelWidth) / cells;
      for (uint8_t phase = 0; phase < cells; ++phase) {
        char* value = values[i][phase];
        strlcpy(value, "--", sizeof(values[i][phase]));
        if (reading.available && phase < reading.count && isfinite(reading.numbers[phase])) {
          availableFields |= 1U << (i * 3 + phase);
          int16_t x, y;
          uint16_t w, h;
          for (int8_t precision = i == 1 || i == 3 ? 2 : 1; precision >= 0; --precision) {
            snprintf(value, sizeof(values[i][phase]), "%.*f", precision, reading.numbers[phase]);
            tft->getTextBounds(value, 0, 0, &x, &y, &w, &h);
            if (w <= cellWidth - 2) break;
          }
          if (w > cellWidth - 2) {
            snprintf(value, sizeof(values[i][phase]), "%.2g", reading.numbers[phase]);
            tft->getTextBounds(value, 0, 0, &x, &y, &w, &h);
            if (w > cellWidth - 2) strlcpy(value, "--", sizeof(values[i][phase]));
          }
        }
        for (const char* c = value; *c; ++c) contentKey = (contentKey ^ uint8_t(*c)) * 16777619UL;
        contentKey = (contentKey ^ 0xFF) * 16777619UL;
      }
    }
    contentKey = (contentKey ^ availableFields) * 16777619UL;
    if (!valid[row] || !(nativeValues & (1U << row)) || valueHashes[row] != contentKey) {
      tft->fillRect(left, top, valueWidth, bodyHeight, offline ? kOfflineTile : customStyle ? kCustomTile : kTile);
      tft->setFont();
      tft->setTextColor(offline ? kBorder : kCustomUnit);
      if (offline) {
        tft->setCursor(left + labelWidth + (valueWidth - labelWidth - 42) / 2, top);
        tft->print("OFFLINE");
      } else {
        const int16_t cellWidth = (valueWidth - labelWidth) / phaseCount;
        for (uint8_t phase = 0; phase < phaseCount; ++phase) {
          tft->setCursor(left + labelWidth + phase * cellWidth + (cellWidth - 12) / 2, top);
          tft->print('L');
          tft->print(phase + 1);
        }
      }
      for (uint8_t i = 0; i < 4; ++i) {
        const int16_t lineTop = top + headerHeight + i * (bodyHeight - headerHeight) / 4;
        const int16_t lineHeight = (i + 1) * (bodyHeight - headerHeight) / 4 - i * (bodyHeight - headerHeight) / 4;
        drawTileUnit(tft, units[i], false, left, lineTop + (lineHeight - 8 * unitScale) / 2,
                     unitScale, offline ? kBorder : kCustomUnit);
        const uint8_t cells = i == 1 ? 1 : phaseCount;
        const int16_t cellWidth = (valueWidth - labelWidth) / cells;
        tft->setFont(fonts[metricFont]);
        for (uint8_t phase = 0; phase < cells; ++phase) {
          int16_t x, y;
          uint16_t w, h;
          tft->getTextBounds(values[i][phase], 0, 0, &x, &y, &w, &h);
          const bool available = availableFields & (1U << (i * 3 + phase));
          tft->setTextColor(offline ? kBorder : available ? kCustomValue : kCustomLabel);
          tft->setCursor(left + labelWidth + phase * cellWidth + (cellWidth - w) / 2 - x,
                         lineTop + (lineHeight - h) / 2 - y);
          tft->print(values[i][phase]);
        }
      }
      valueHashes[row] = contentKey;
    }
    tft->setFont();
    tft->setTextWrap(true);
    nativeValues |= 1U << row;
    return;
  }
  if (screen.kind == DisplayKind::TemperatureHumidity) {
    auto measurement = screen;
    measurement.kind = DisplayKind::Temperature;
    DisplayReading temperatureReading;
    DisplayCommon::readScreen(measurement, temperatureReading);
    measurement.kind = DisplayKind::Humidity;
    DisplayReading humidityReading;
    DisplayCommon::readScreen(measurement, humidityReading);
    const bool offline = rowModes[row] == kOfflineMode;
    char temperature[16], humidity[20];
    if (offline) strlcpy(temperature, "OFFLINE", sizeof(temperature));
    else getTempString(temperatureReading.available && isfinite(temperatureReading.numbers[0]) ?
                       temperatureReading.numbers[0] : TEMPERATURE_NOT_AVAILABLE, temperature, sizeof(temperature));
    if (!offline && humidityReading.available && humidityReading.numbers[0] >= 0 && humidityReading.numbers[0] <= 100)
      snprintf(humidity, sizeof(humidity), "%.1f", humidityReading.numbers[0]);
    else strlcpy(humidity, "--", sizeof(humidity));
    uint32_t contentKey = 2166136261UL ^ uint8_t(offline);
    for (const char* text : {temperature, humidity}) {
      for (const char* c = text; *c; ++c) contentKey = (contentKey ^ uint8_t(*c)) * 16777619UL;
      contentKey = (contentKey ^ 0xFF) * 16777619UL;
    }
    if (!valid[row] || !(nativeValues & (1U << row)) || valueHashes[row] != contentKey) {
      const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
      const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
      const int16_t tileWidth = tft->width() / columns;
      const int16_t tileHeight = viewHeight() / rows;
      const int16_t left = (row % columns) * tileWidth + 12;
      const int16_t top = clockBarHeight + (row / columns) * tileHeight + 12;
      const int16_t bodyWidth = tileWidth - 24;
      const int16_t bodyHeight = tileHeight - 12 - tileFooterHeight(row);
      const bool horizontal = tileWidth >= 280;
      const int16_t pairWidth = horizontal ? bodyWidth / 2 : bodyWidth;
      const int16_t pairHeight = horizontal ? bodyHeight : bodyHeight / 2;
      const uint8_t iconScale = pairHeight >= 64 && pairWidth >= 140 ? 2 : 1;
      const int16_t iconWidth = 18 * iconScale;
      const int16_t unitGap = offline ? 0 : 5;
      const uint8_t unitScale = pairHeight >= 20 ? 2 : 1;
      const int16_t availableWidth = pairWidth - iconWidth - 9 - unitGap;
      const int16_t unitWidths[] = {int16_t(offline ? 0 : 12 * unitScale), int16_t(offline ? 0 : 6 * unitScale)};
      const uint16_t background = offline ? kOfflineTile : customStyle ? kCustomTile : kTile;
      tft->fillRect(left, top, bodyWidth, bodyHeight, background);
      tft->setTextWrap(false);
      const GFXfont* font = nullptr;
      for (uint8_t candidate = 0; candidate < 4; ++candidate) {
        font = candidate == 0 ? &FreeSans24pt7b : candidate == 1 ? &FreeSans18pt7b :
                 candidate == 2 ? &FreeSans12pt7b : nullptr;
        tft->setFont(font);
        tft->setTextSize(1);
        bool fits = true;
        for (uint8_t i = 0; i < 2; ++i) {
          int16_t x, y;
          uint16_t w, h;
          tft->getTextBounds(i ? humidity : temperature, 0, 0, &x, &y, &w, &h);
          fits &= w + unitWidths[i] <= availableWidth && h <= pairHeight - 8;
        }
        if (fits) break;
      }
      for (uint8_t i = 0; i < 2; ++i) {
        const char* value = i ? humidity : temperature;
        tft->setFont(font);
        int16_t x, y;
        uint16_t w, h;
        tft->getTextBounds(value, 0, 0, &x, &y, &w, &h);
        if (w + unitWidths[i] > availableWidth || h > pairHeight - 8) {
          value = "--";
          tft->getTextBounds(value, 0, 0, &x, &y, &w, &h);
        }
        const int16_t pairLeft = left + (horizontal ? i * pairWidth : 0);
        const int16_t pairTop = top + (horizontal ? 0 : i * pairHeight);
        const int16_t iconX = pairLeft + (availableWidth - w - unitWidths[i]) / 2 + iconWidth / 2;
        const int16_t centerY = pairTop + pairHeight / 2;
        const uint16_t color = offline ? kBorder : i ? uint16_t(0x349F) : ILI9341_ORANGE;
        drawMeasurementIcon(tft, i != 0, iconX, centerY, iconScale, color, background);
        const bool available = i ? humidityReading.available : temperatureReading.available;
        tft->setTextColor(offline ? kBorder : available ? kCustomValue : kCustomLabel);
        tft->setCursor(iconX + iconWidth / 2 + 9 - x, pairTop + (pairHeight - h) / 2 - y);
        tft->print(value);
        if (!offline) {
          const int16_t unitX = iconX + iconWidth / 2 + 9 + w + unitGap;
          const int16_t unitY = centerY + (h > 8 * unitScale ? h : 8 * unitScale) / 2 - 8 * unitScale;
          drawTileUnit(tft, i ? "%" : "C", !i, unitX, unitY, unitScale, kCustomUnit);
        }
      }
      tft->setFont();
      tft->setTextSize(1);
      tft->setTextWrap(true);
      valueHashes[row] = contentKey;
    }
    nativeValues |= 1U << row;
    iconKeys[row] = kCombinedMeasurementsIcon;
    iconValid[row] = true;
    return;
  }
#ifdef SUPLA_HVAC
  if (rowModes[row] != kOfflineMode && screen.kind == DisplayKind::Thermostat && screen.hvac) {
    DisplayThermostat reading;
    DisplayCommon::readThermostat(screen.hvac, reading);
    int16_t minimum = screen.hvac->getTemperatureMainMin();
    int16_t maximum = screen.hvac->getTemperatureMainMax();
    if (minimum == INT16_MIN || maximum == INT16_MIN || minimum >= maximum) {
      minimum = 500;
      maximum = 4000;
    }
    const uint32_t limitsKey = (uint32_t(uint16_t(minimum)) << 16) | uint16_t(maximum);
    if (thermostatLimits[row] != limitsKey) {
      thermostatLimits[row] = limitsKey;
      iconValid[row] = valid[row] = false;
    }
    const auto dialStep = [&](float temperature) -> int16_t {
      const float low = minimum * 0.01f, high = maximum * 0.01f;
      return temperature <= low ? 0 : temperature >= high ? 260 :
          lroundf((temperature - low) * (260.0f / (high - low)));
    };
    const bool hasCurrent = reading.current >= -273.15f && reading.current <= 1000.0f;
    const int16_t currentStep = hasCurrent ? dialStep(reading.current) : -1;
    const int16_t targetStep = reading.setpoint == INT16_MIN ? -1 : dialStep(reading.setpoint * 0.01f);
    if ((tilesPerPage == 1 || tilesPerPage == 2) && gridLayout) {
      constexpr uint16_t tileBackground = 0x1082;
      constexpr uint16_t dialBackground = tileBackground;
      constexpr uint16_t trackColor = 0x4AAB;
      constexpr uint16_t labelColor = 0xDEFB;
      constexpr uint16_t toolbarColor = 0x18C3;
      constexpr uint16_t selectedColor = 0x2925;
      char current[16], target[16];
      getTempString(reading.current, current, sizeof(current));
      getTempString(reading.setpoint == INT16_MIN ? TEMPERATURE_NOT_AVAILABLE : reading.setpoint * 0.01f,
                    target, sizeof(target));
      const bool landscape = tft->width() > tft->height();
      const bool compact = tilesPerPage == 2;
      const bool showMenu = !compact && thermostatMenuEnabled();
      const auto geometry = thermostatGeometry(row, compact);
      const int16_t toolbarY = geometry.toolbarY, radius = geometry.radius;
      const int16_t cx = geometry.cx, cy = geometry.cy;
      const int16_t thickness = compact ? 5 : radius >= 80 ? 10 : 8;
      const int16_t currentAreaLeft = cx + radius + 14;
      const int16_t currentAreaWidth = tft->width() - currentAreaLeft - 16;
      const int16_t targetCenter = compact ? tft->width() * 3 / 4 + 10 :
          landscape ? (currentAreaLeft + tft->width() - 16) / 2 : 76;
      const auto channel = screen.hvac->getChannel();
      const bool heating = channel && channel->isHvacFlagHeating();
      const bool cooling = channel && channel->isHvacFlagCooling();
      const uint8_t activity = heating ? 2 : cooling ? 3 : reading.mode == SUPLA_HVAC_MODE_OFF ? 0 : 1;
      const uint16_t accent = activity == 0 ? trackColor : cooling || reading.mode == SUPLA_HVAC_MODE_COOL ?
                                0x3DDF : reading.weekly ? 0x4EE8 : 0xFC20;
      const uint32_t arcKey = (uint32_t(activity) << 18) | (uint32_t(reading.mode == SUPLA_HVAC_MODE_COOL) << 20) |
                              (uint32_t(reading.weekly) << 21) |
                              (uint32_t(currentStep + 1) << 9) | uint32_t(targetStep + 1);
      if (!iconValid[row] && !compact) {
        tft->fillRoundRect(8, clockBarHeight + 8, tft->width() - 16, viewHeight() - 16, 6, tileBackground);
        if (showMenu)
          tft->fillRoundRect(12, toolbarY, tft->width() - 24, 28, 9, toolbarColor);
      }
      if (!iconValid[row] || iconKeys[row] != arcKey) {
        const float halfThickness = thickness * 0.5f;
        const float midRadius = radius - halfThickness;
        const float markerRadius = halfThickness + (compact ? 1.5f : 2.0f);
        const float startX = cosf(140 * 0.0174532925f), startY = sinf(140 * 0.0174532925f);
        const float targetAngle = (140 + targetStep) * 0.0174532925f;
        const float targetX = cosf(targetAngle), targetY = sinf(targetAngle);
        float markerX[4] = {}, markerY[4] = {};
        bool markerValid[4] = {};
        for (uint8_t marker = 0; marker < 4; ++marker) {
          const bool currentMarker = (marker & 1) == 0;
          const int16_t step = marker < 2 ? (currentMarker ? currentStep : targetStep) :
              iconValid[row] ? int16_t((iconKeys[row] >> (currentMarker ? 9 : 0)) & 511) - 1 : -1;
          if (step < 0) continue;
          const float a = (140 + step) * 0.0174532925f;
          markerX[marker] = cosf(a) * midRadius;
          markerY[marker] = sinf(a) * midRadius;
          markerValid[marker] = true;
        }
        const auto circleCoverage = [](float x, float y, float r) -> float {
          if (fabsf(x) >= r + 0.5f || fabsf(y) >= r + 0.5f) return 0.0f;
          const float squared = x * x + y * y;
          if (squared >= (r + 0.5f) * (r + 0.5f)) return 0.0f;
          if (squared <= (r - 0.5f) * (r - 0.5f)) return 1.0f;
          return r + 0.5f - sqrtf(squared);
        };
        const auto blend = [](uint16_t background, uint16_t foreground, float coverage) -> uint16_t {
          if (coverage <= 0.0f) return background;
          if (coverage >= 1.0f) return foreground;
          const uint16_t alpha = lroundf(coverage * 255);
          const uint16_t inverse = 255 - alpha;
          const uint16_t red = ((foreground >> 11) * alpha + (background >> 11) * inverse + 127) / 255;
          const uint16_t green = (((foreground >> 5) & 63) * alpha + ((background >> 5) & 63) * inverse + 127) / 255;
          const uint16_t blue = ((foreground & 31) * alpha + (background & 31) * inverse + 127) / 255;
          return (red << 11) | (green << 5) | blue;
        };
        const int16_t extent = radius + 3;
        const int16_t bottom = ceilf(startY * midRadius + markerRadius + 0.5f);
        const float inner = midRadius - markerRadius - 1.0f;
        uint16_t pixels[320];
        tft->startWrite();
        for (int16_t dy = -extent; dy <= bottom; ++dy) {
          int16_t runStart = -1;
          for (int16_t dx = -extent; dx <= extent + 1; ++dx) {
            const int32_t squared = int32_t(dx) * dx + int32_t(dy) * dy;
            bool covered = false;
            uint16_t color = tileBackground;
            if (dx <= extent && squared >= inner * inner && squared <= int32_t(extent) * extent) {
              const bool inArc = dy <= 0 || fabsf(float(dx)) * 0.8390996f >= dy;
              float ringCoverage = inArc ? halfThickness + 0.5f - fabsf(sqrtf(float(squared)) - midRadius) : 0.0f;
              if (ringCoverage < 0.0f) ringCoverage = 0.0f;
              else if (ringCoverage > 1.0f) ringCoverage = 1.0f;
              const float startCoverage = circleCoverage(dx - startX * midRadius, dy - startY * midRadius, halfThickness);
              const float endCoverage = circleCoverage(dx + startX * midRadius, dy - startY * midRadius, halfThickness);
              float trackCoverage = ringCoverage > startCoverage ? ringCoverage : startCoverage;
              if (endCoverage > trackCoverage) trackCoverage = endCoverage;
              if (trackCoverage > 0.0f) {
                const float afterStart = startX * dy - startY * dx;
                const float beforeTarget = dx * targetY - dy * targetX;
                const bool inActiveArc = targetStep <= 180 ? afterStart >= 0 && beforeTarget >= 0 :
                                                            afterStart >= 0 || beforeTarget >= 0;
                float activeCoverage = inActiveArc ? ringCoverage : 0.0f;
                if (startCoverage > activeCoverage) activeCoverage = startCoverage;
                if (activity == 0 || targetStep <= 0) activeCoverage = 0.0f;
                color = blend(tileBackground, blend(trackColor, accent, activeCoverage / trackCoverage), trackCoverage);
                covered = true;
              }
              for (uint8_t marker = 0; marker < 4; ++marker) {
                if (!markerValid[marker]) continue;
                const bool currentMarker = (marker & 1) == 0;
                const float r = currentMarker ? (compact ? 2.5f : 3.5f) : markerRadius;
                const float x = dx - markerX[marker], y = dy - markerY[marker];
                const float coverage = circleCoverage(x, y, r);
                if (coverage <= 0.0f) continue;
                covered = true;
                if (marker >= 2) continue;
                color = blend(color, currentMarker ? ILI9341_WHITE : accent, coverage);
                color = blend(color, currentMarker ? uint16_t(0x4EE8) : uint16_t(ILI9341_WHITE),
                              circleCoverage(x, y, r - (currentMarker ? 1.2f : compact ? 1.5f : 2.0f)));
              }
            }
            const int16_t index = dx + extent;
            if (covered) {
              if (runStart < 0) runStart = index;
              pixels[index] = color;
            } else if (runStart >= 0) {
              tft->setAddrWindow(cx + runStart - extent, cy + dy, index - runStart, 1);
              tft->writePixels(pixels + runStart, index - runStart);
              runStart = -1;
            }
          }
        }
        tft->endWrite();
        tft->setFont(); tft->setTextSize(1); tft->setTextColor(labelColor);
        if (!compact) {
          const bool landscapeTouch = landscape && touchReady && touchEnabled();
          const int16_t limitsY = cy + radius * (landscapeTouch ? 64 : 72) / 100 + (landscapeTouch ? 0 : 4);
          char minimumText[12], maximumText[12];
          snprintf(minimumText, sizeof(minimumText), "%.1f", minimum * 0.01);
          snprintf(maximumText, sizeof(maximumText), "%.1f", maximum * 0.01);
          tft->setCursor(cx - radius * 77 / 100 - strlen(minimumText) * 3, limitsY); tft->print(minimumText);
          tft->setCursor(cx + radius * 77 / 100 - strlen(maximumText) * 3, limitsY); tft->print(maximumText);
          if (touchReady && touchEnabled()) {
            for (uint8_t button = 0; button < 2; ++button) {
              const auto bounds = thermostatButtonBounds(geometry, button, tft->width(), tft->height());
              const int16_t buttonX = bounds.x + bounds.width / 2;
              const int16_t buttonY = bounds.y + bounds.height / 2;
              tft->fillRoundRect(buttonX - 16, buttonY - 12, 32, 24, 6, toolbarColor);
              tft->fillRect(buttonX - 6, buttonY - 1, 13, 3, labelColor);
              if (button) {
                tft->fillRect(buttonX - 1, buttonY - 6, 3, 13, labelColor);
              }
            }
          }
        }
        iconKeys[row] = arcKey;
        iconValid[row] = true;
      }
      uint32_t contentKey = 2166136261UL;
      for (const char* text : {current, target})
        for (const char* c = text; *c; ++c) contentKey = (contentKey ^ uint8_t(*c)) * 16777619UL;
      contentKey = (contentKey ^ accent) * 16777619UL;
      contentKey = (contentKey ^ activity) * 16777619UL;
      if (!valid[row] || !(nativeValues & (1U << row)) || valueHashes[row] != contentKey) {
        const int16_t statusY = cy - radius * (compact ? 5 : 6) / 10;
        const int16_t statusSize = compact ? 6 : 11;
        tft->fillRect(cx - statusSize, statusY - statusSize, statusSize * 2, statusSize * 2, dialBackground);
        if (compact) {
          if (heating) {
            tft->fillTriangle(cx + 1, statusY - 5, cx - 3, statusY + 1, cx + 3, statusY + 1, accent);
            tft->fillCircle(cx, statusY + 1, 3, accent);
            tft->fillCircle(cx, statusY + 2, 1, dialBackground);
          } else if (cooling) {
            for (int angle = 0; angle < 180; angle += 60) {
              const float a = angle * 0.0174532925f;
              tft->drawLine(cx - lroundf(cosf(a) * 4), statusY - lroundf(sinf(a) * 4),
                            cx + lroundf(cosf(a) * 4), statusY + lroundf(sinf(a) * 4), accent);
            }
          } else if (activity == 0) {
            tft->drawCircle(cx, statusY, 4, labelColor);
            tft->fillRect(cx - 1, statusY - 5, 3, 3, dialBackground);
            tft->drawFastVLine(cx, statusY - 5, 5, labelColor);
          } else {
            tft->fillRect(cx - 3, statusY - 4, 2, 8, labelColor);
            tft->fillRect(cx + 1, statusY - 4, 2, 8, labelColor);
          }
        } else if (heating) {
          tft->fillTriangle(cx + 2, statusY - 8, cx - 6, statusY + 2, cx + 6, statusY + 2, accent);
          tft->fillCircle(cx, statusY + 2, 6, accent);
          tft->fillTriangle(cx + 1, statusY - 1, cx - 3, statusY + 4, cx + 3, statusY + 4, dialBackground);
          tft->fillCircle(cx, statusY + 4, 3, dialBackground);
        } else if (cooling) {
          for (int angle = 0; angle < 360; angle += 60) {
            const float a = angle * 0.0174532925f;
            const int16_t tipX = cx + lroundf(cosf(a) * 8), tipY = statusY + lroundf(sinf(a) * 8);
            tft->drawLine(cx, statusY, tipX, tipY, accent);
            for (int side = -1; side <= 1; side += 2) {
              const float b = (angle + side * 40) * 0.0174532925f;
              tft->drawLine(tipX, tipY, cx + lroundf(cosf(b) * 5), statusY + lroundf(sinf(b) * 5), accent);
            }
          }
        } else if (activity == 0) {
          tft->drawCircle(cx, statusY, 8, labelColor);
          tft->fillRect(cx - 3, statusY - 9, 7, 5, dialBackground);
          tft->drawFastVLine(cx, statusY - 9, 10, labelColor);
        } else {
          tft->fillRect(cx - 5, statusY - 6, 3, 12, labelColor);
          tft->fillRect(cx + 2, statusY - 6, 3, 12, labelColor);
        }
        const int16_t areaWidth = radius * (compact ? 15 : 16) / 10;
        const int16_t areaHeight = radius * (compact ? 5 : 6) / 10;
        const int16_t valueY = !compact && landscape && touchReady && touchEnabled() ?
            (cy < toolbarY - 70 ? cy : toolbarY - 70) : cy + (compact ? 3 : 5);
        const int16_t clearPadding = compact ? 1 : 3;
        const int16_t unitWidth = compact ? 12 : 15;
        const int16_t unitDotOffset = compact ? 3 : 4;
        const int16_t unitTextOffset = compact ? 6 : 8;
        tft->fillRoundRect(cx - areaWidth / 2, valueY - areaHeight / 2 - clearPadding,
                           areaWidth, areaHeight + clearPadding * 2,
                           !compact && landscape && touchReady && touchEnabled() ? 16 : 0, dialBackground);
        tft->setTextWrap(false);
        int16_t x, y; uint16_t w, h;
        const GFXfont* fonts[] = {&FreeSans24pt7b, &FreeSans18pt7b, &FreeSans12pt7b, nullptr};
        tft->setTextSize(1);
        for (uint8_t i = 0; i < 4; ++i) {
          tft->setFont(fonts[i]);
          tft->getTextBounds(target, 0, 0, &x, &y, &w, &h);
          if (w + unitWidth <= areaWidth && h <= areaHeight) break;
        }
        if (w + unitWidth > areaWidth) {
          strlcpy(target, "--.-", sizeof(target));
          tft->getTextBounds(target, 0, 0, &x, &y, &w, &h);
        }
        tft->setTextColor(reading.setpoint == INT16_MIN ? labelColor : ILI9341_WHITE);
        const int16_t baseline = valueY - h / 2 - y;
        const int16_t numberLeft = cx - (w + unitWidth) / 2;
        tft->setCursor(numberLeft - x, baseline);
        tft->print(target);
        tft->setTextSize(1); tft->setFont();
        const int16_t unitY = valueY - h / 2;
        tft->drawCircle(numberLeft + w + unitDotOffset, unitY + 2, 2, labelColor);
        tft->setCursor(numberLeft + w + unitTextOffset, unitY); tft->print("C");
        const int16_t targetY = compact ? cy - 13 : landscape ? cy - 9 : toolbarY - 27;
        const int16_t targetWidth = compact ? currentAreaWidth - 22 : landscape ? currentAreaWidth : 90;
        const bool largeReading = !compact && landscape && oledConfig.type == TFT_ST7796_4_0;
        const int16_t targetHeight = largeReading ? 40 : 32;
        tft->fillRect(compact ? currentAreaLeft : targetCenter - targetWidth / 2, targetY - targetHeight / 2,
                      compact ? currentAreaWidth : targetWidth, targetHeight, tileBackground);
        tft->setFont(largeReading ? &FreeSans24pt7b : compact || landscape ? &FreeSans18pt7b : &FreeSans12pt7b);
        tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        if (largeReading && w + unitWidth > targetWidth) {
          tft->setFont(&FreeSans18pt7b);
          tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        }
        if (w + unitWidth > targetWidth) {
          tft->setFont(&FreeSans12pt7b);
          tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        }
        const bool smallTarget = w + unitWidth > targetWidth;
        if (smallTarget) {
          tft->setFont();
          tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        }
        const int16_t targetLeft = targetCenter - (w + unitWidth) / 2;
        tft->setTextColor(ILI9341_WHITE);
        tft->setCursor(targetLeft - x, targetY - h / 2 - y); tft->print(current);
        tft->setFont();
        tft->drawCircle(targetLeft + w + unitDotOffset, targetY - h / 2 + 2, 2, labelColor);
        tft->setCursor(targetLeft + w + unitTextOffset, targetY - h / 2); tft->print("C");
        if (compact)
          drawMeasurementIcon(tft, false, targetLeft - 14, targetY, 1, ILI9341_ORANGE, tileBackground);
        else if (landscape)
          drawMeasurementIcon(tft, false, targetCenter, targetY - 39, 1, ILI9341_ORANGE, tileBackground);
        else
          drawMeasurementIcon(tft, false, 22, targetY - 2, 1, ILI9341_ORANGE, tileBackground);
        tft->setTextWrap(true);
        valueHashes[row] = contentKey;
      }
      const uint32_t modeKey = (uint32_t(reading.mode) << 5) | (uint32_t(activity) << 2) |
                               (reading.weekly ? 2 : 0) | (reading.active ? 1 : 0);
      if (!valid[row] || !(nativeValues & (1U << row)) || thermostatFooterHash[row] != modeKey) {
        const char* mode = reading.mode == SUPLA_HVAC_MODE_OFF ? S_HVAC_OFF : reading.weekly ? S_PROGRAM : S_MANUAL;
        const uint8_t* font = ArialMT_Win1250_Plain_10;
        const int16_t badgeWidth = textWidth(mode, font) + 16;
        const int16_t badgeY = compact ? cy + 10 : landscape ? cy + 21 : toolbarY - 41;
        const int16_t badgeCenter = compact ? targetCenter - 10 : landscape ? targetCenter : tft->width() - 62;
        tft->fillRect(badgeCenter - 48, badgeY, 96, 20, tileBackground);
        tft->setFont(); tft->setTextSize(1); tft->setTextColor(labelColor);
        tft->fillCircle(badgeCenter - badgeWidth / 2 + 4, badgeY + 10, 3, accent);
        const uint8_t first = pgm_read_byte(font + 2);
        const uint16_t chars = pgm_read_byte(font + 3);
        const uint8_t glyphHeight = pgm_read_byte(font + 1);
        const uint8_t pages = (glyphHeight + 7) / 8;
        int16_t textX = badgeCenter - badgeWidth / 2 + 14;
        const int16_t textY = badgeY + (20 - glyphHeight) / 2;
        utf8win1250(0);
        for (const uint8_t* ch = reinterpret_cast<const uint8_t*>(mode); *ch; ++ch) {
          const uint8_t code = static_cast<uint8_t>(utf8win1250(*ch));
          if (code < first || code - first >= chars) continue;
          const uint8_t* entry = font + 4 + (code - first) * 4;
          const uint16_t offset = (pgm_read_byte(entry) << 8) | pgm_read_byte(entry + 1);
          const uint8_t bytes = pgm_read_byte(entry + 2);
          if (offset != 0xFFFF) {
            const uint8_t* pixels = font + 4 + chars * 4 + offset;
            for (uint16_t i = 0; i < bytes; ++i) {
              const uint8_t bits = pgm_read_byte(pixels + i);
              for (uint8_t bit = 0; bit < 8; ++bit)
                if (bits & (1U << bit))
                  tft->drawPixel(textX + i / pages, textY + (i % pages) * 8 + bit, labelColor);
            }
          }
          textX += pgm_read_byte(entry + 3);
        }
        utf8win1250(0);
        if (showMenu) {
          const int16_t buttonWidth = (tft->width() - 24) / 2;
          const int16_t buttonY = toolbarY + 14;
          tft->fillRoundRect(12 + buttonWidth, toolbarY, buttonWidth, 28, 9, selectedColor);
          const auto stroke = [](float x, float y, float ax, float ay, float bx, float by, float r) -> bool {
            const float vx = bx - ax, vy = by - ay;
            float position = ((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy);
            if (position < 0.0f) position = 0.0f;
            else if (position > 1.0f) position = 1.0f;
            const float dx = x - ax - position * vx, dy = y - ay - position * vy;
            return dx * dx + dy * dy <= r * r;
          };
          constexpr float snowX[] = {1.0f, 0.5f, -0.5f};
          constexpr float snowY[] = {0.0f, 0.8660254f, 0.8660254f};
          uint16_t pixels[25];
          tft->startWrite();
          for (uint8_t icon = 0; icon < 2; ++icon) {
            const int16_t iconX = 12 + buttonWidth * icon + buttonWidth / 2;
            const uint16_t background = icon == 1 ? selectedColor : toolbarColor;
            const uint16_t foreground = icon == 0 ? (activity == 0 ? kMuted : ILI9341_WHITE) :
                                        icon == 1 && (heating || cooling) ? accent : labelColor;
            for (int16_t dy = -12; dy <= 12; ++dy) {
              for (int16_t dx = -12; dx <= 12; ++dx) {
                uint8_t covered = 0;
                for (uint8_t sy = 0; sy < 4; ++sy) {
                  const float py = dy + (sy + 0.5f) * 0.25f - 0.5f;
                  for (uint8_t sx = 0; sx < 4; ++sx) {
                    const float px = dx + (sx + 0.5f) * 0.25f - 0.5f;
                    const float squared = px * px + py * py;
                    bool inside = false;
                    if (icon == 0) {
                      inside = (squared >= 6.8f * 6.8f && squared <= 9.2f * 9.2f &&
                                (py >= 0.0f || fabsf(px) * 1.428148f >= -py)) ||
                               stroke(px, py, 0.0f, -9.0f, 0.0f, -1.5f, 1.2f);
                      const float capX = fabsf(px) - 4.588612f, capY = py + 6.553216f;
                      inside |= capX * capX + capY * capY <= 1.2f * 1.2f;
                    } else if (heating) {
                      const float taper = (py + 9.0f) / 11.0f;
                      inside = (taper >= 0.0f && taper <= 1.0f &&
                                px >= 1.5f - 7.0f * taper && px <= 1.5f + 4.0f * taper) ||
                               px * px + (py - 2.0f) * (py - 2.0f) <= 36.0f;
                      inside &= px * px + (py - 4.0f) * (py - 4.0f) >= 2.7f * 2.7f;
                    } else if (cooling) {
                      for (uint8_t axis = 0; axis < 3 && !inside; ++axis) {
                        const float radial = fabsf(px * snowX[axis] + py * snowY[axis]);
                        const float tangent = fabsf(-px * snowY[axis] + py * snowX[axis]);
                        const float beyondTip = fmaxf(radial - 8.5f, 0.0f);
                        inside = tangent * tangent + beyondTip * beyondTip <= 0.65f * 0.65f ||
                                 stroke(radial, tangent, 8.0f, 0.0f, 5.2f, 2.2f, 0.55f);
                      }
                    } else {
                      const float barX = fabsf(px) - 4.0f;
                      const float barY = fmaxf(fabsf(py) - 5.0f, 0.0f);
                      inside = barX * barX + barY * barY <= 4.0f;
                    }
                    if (inside) ++covered;
                  }
                }
                const uint16_t inverse = 16 - covered;
                const uint16_t red = ((foreground >> 11) * covered + (background >> 11) * inverse + 8) >> 4;
                const uint16_t green = (((foreground >> 5) & 63) * covered + ((background >> 5) & 63) * inverse + 8) >> 4;
                const uint16_t blue = ((foreground & 31) * covered + (background & 31) * inverse + 8) >> 4;
                pixels[dx + 12] = (red << 11) | (green << 5) | blue;
              }
              tft->setAddrWindow(iconX - 12, buttonY + dy, 25, 1);
              tft->writePixels(pixels, 25);
            }
          }
          tft->endWrite();
        }
        thermostatFooterHash[row] = modeKey;
      }
      nativeValues |= 1U << row;
      return;
    }
    if (customStyle) {
      char current[16], setpoint[16];
      getTempString(reading.current, current, sizeof(current));
      getTempString(reading.setpoint == INT16_MIN ? TEMPERATURE_NOT_AVAILABLE : reading.setpoint * 0.01f,
                    setpoint, sizeof(setpoint));
      const auto channel = screen.hvac->getChannel();
      const bool heating = channel && channel->isHvacFlagHeating();
      const bool cooling = channel && channel->isHvacFlagCooling();
      const uint8_t activity = heating ? 2 : cooling ? 3 : reading.mode == SUPLA_HVAC_MODE_OFF ? 0 : 1;
      const uint16_t accent = heating ? 0xFC20 : cooling ? 0x3DDF : kAccent;
      const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
      const int16_t tileWidth = tft->width() / columns;
      const int16_t left = (row % columns) * tileWidth;
      const int16_t top = clockBarHeight + (row / columns) * (viewHeight() / 2);
      const bool portrait = tft->height() > tft->width() && tilesPerPage != 1;
      const int16_t bodyHeight = viewHeight() / 2 - (portrait ? 56 : 12) - tileFooterHeight(row);
      const int16_t maxRadius = portrait ? 20 : tileWidth / (tileWidth < 160 ? 8 : 6);
      const int16_t radius = maxRadius < (bodyHeight - 8) / 2 ? maxRadius : (bodyHeight - 8) / 2;
      const int16_t availableWidth = tileWidth - 30 - radius * 2;
      const int16_t valueWidth = portrait ? tileWidth - 24 : availableWidth < 170 ? availableWidth : 170;
      const int16_t groupWidth = radius * 2 + 6 + valueWidth;
      const int16_t cx = portrait ? left + tileWidth / 2 : left + (tileWidth - groupWidth) / 2 + radius;
      const int16_t cy = top + (portrait ? 56 : 12) + bodyHeight / 2;
      const int16_t iconY = portrait ? top + 32 : cy;
      const int16_t valueLeft = portrait ? left + 12 : cx + radius + 6;
      const uint32_t iconKey = 0xA0000000UL | uint32_t(currentStep + 1) |
                               (uint32_t(targetStep + 1) << 9) | (uint32_t(activity) << 18) |
                               (uint32_t(reading.mode == SUPLA_HVAC_MODE_COOL) << 20);
      if (!iconValid[row] || iconKeys[row] != iconKey) {
        tft->fillRect(cx - radius - 4, iconY - radius - 4, radius * 2 + 8, radius * 2 + 8, kCustomTile);
        const float midRadius = radius - 1.0f;
        const float capX = 0.7660444f * midRadius, capY = 0.6427876f * midRadius;
        for (int16_t dy = -radius; dy <= radius; ++dy) {
          for (int16_t dx = -radius; dx <= radius; ++dx) {
            const float squared = float(dx) * dx + float(dy) * dy;
            if (squared < (midRadius - 1.5f) * (midRadius - 1.5f) ||
                squared > (midRadius + 1.5f) * (midRadius + 1.5f)) continue;
            const bool inArc = dy <= 0 || fabsf(float(dx)) * 0.8390996f >= dy;
            float coverage = inArc ? 1.5f - fabsf(sqrtf(squared) - midRadius) : 0.0f;
            const float capDx = fabsf(float(dx)) - capX, capDy = dy - capY;
            const float capCoverage = 1.5f - sqrtf(capDx * capDx + capDy * capDy);
            if (capCoverage > coverage) coverage = capCoverage;
            if (coverage <= 0.0f) continue;
            if (coverage > 1.0f) coverage = 1.0f;
            const uint16_t alpha = lroundf(coverage * 255), inverse = 255 - alpha;
            const uint16_t red = ((kCustomLabel >> 11) * alpha + (kCustomTile >> 11) * inverse + 127) / 255;
            const uint16_t green = (((kCustomLabel >> 5) & 63) * alpha + ((kCustomTile >> 5) & 63) * inverse + 127) / 255;
            const uint16_t blue = ((kCustomLabel & 31) * alpha + (kCustomTile & 31) * inverse + 127) / 255;
            tft->drawPixel(cx + dx, iconY + dy, (red << 11) | (green << 5) | blue);
          }
        }
        for (uint8_t marker = 0; marker < 2; ++marker) {
          const int16_t step = marker == 0 ? currentStep : targetStep;
          if (step < 0) continue;
          const float a = (140 + step) * 0.0174532925f;
          tft->fillCircle(cx + lroundf(cosf(a) * (radius - 1)), iconY + lroundf(sinf(a) * (radius - 1)),
                          2, marker == 0 ? 0x4EE8 : reading.mode == SUPLA_HVAC_MODE_COOL ? 0x3DDF : 0xFC20);
        }
        const int16_t scale = radius >= 30 ? 2 : 1;
        if (heating) {
          tft->fillTriangle(cx + 2 * scale, iconY - 8 * scale, cx - 5 * scale, iconY + 2 * scale, cx + 5 * scale, iconY + 2 * scale, accent);
          tft->fillCircle(cx, iconY + 2 * scale, 5 * scale, accent);
          tft->fillTriangle(cx + scale, iconY - scale, cx - 2 * scale, iconY + 4 * scale, cx + 2 * scale, iconY + 4 * scale, kCustomTile);
          tft->fillCircle(cx, iconY + 4 * scale, 2 * scale, kCustomTile);
        } else if (cooling) {
          for (int angle = 0; angle < 180; angle += 60) {
            const float a = angle * 0.0174532925f;
            tft->drawLine(cx - lroundf(cosf(a) * 6 * scale), iconY - lroundf(sinf(a) * 6 * scale),
                          cx + lroundf(cosf(a) * 6 * scale), iconY + lroundf(sinf(a) * 6 * scale), accent);
          }
        } else if (activity == 0) {
          tft->drawCircle(cx, iconY, 6 * scale, accent);
          tft->fillRect(cx - 2 * scale, iconY - 7 * scale, 5 * scale, 4 * scale, kCustomTile);
          tft->drawFastVLine(cx, iconY - 7 * scale, 8 * scale, accent);
        } else {
          tft->fillRect(cx - 4 * scale, iconY - 5 * scale, 3 * scale, 10 * scale, accent);
          tft->fillRect(cx + 2 * scale, iconY - 5 * scale, 3 * scale, 10 * scale, accent);
        }
        iconKeys[row] = iconKey;
        iconValid[row] = true;
      }
      uint32_t contentKey = 2166136261UL;
      for (const char* text : {current, setpoint})
        for (const char* c = text; *c; ++c) contentKey = (contentKey ^ uint8_t(*c)) * 16777619UL;
      contentKey = (contentKey ^ activity) * 16777619UL;
      if (!valid[row] || !(nativeValues & (1U << row)) || valueHashes[row] != contentKey) {
        tft->fillRect(valueLeft, top + (portrait ? 56 : 12), valueWidth, bodyHeight, kCustomTile);
        const int16_t unitWidth = 12;
        int16_t targetOffsetX = 0, targetOffsetY = 0;
        uint16_t targetWidth = strlen(setpoint) * 6, targetHeight = 8;
        const GFXfont* targetFont = nullptr;
        if (tilesPerPage == 2) {
          tft->setTextSize(1); tft->setFont(&FreeSans12pt7b);
          tft->getTextBounds(setpoint, 0, 0, &targetOffsetX, &targetOffsetY, &targetWidth, &targetHeight);
          if (targetWidth + 10 + unitWidth > valueWidth || targetHeight + 20 > bodyHeight) {
            tft->setFont();
            tft->getTextBounds(setpoint, 0, 0, &targetOffsetX, &targetOffsetY, &targetWidth, &targetHeight);
          } else targetFont = &FreeSans12pt7b;
        }
        tft->setTextSize(1); tft->setTextWrap(false);
        tft->setFont(tilesPerPage == 2 ? &FreeSans18pt7b : tileWidth >= 240 ? &FreeSans24pt7b : &FreeSans18pt7b);
        int16_t x, y; uint16_t w, h;
        tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        if (w + unitWidth > valueWidth || h + targetHeight + 8 > bodyHeight) {
          tft->setTextSize(1); tft->setFont(&FreeSans18pt7b);
          tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        }
        if (w + unitWidth > valueWidth || h + targetHeight + 8 > bodyHeight) {
          tft->setFont(&FreeSans12pt7b); tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        }
        if (w + unitWidth > valueWidth || h + targetHeight + 8 > bodyHeight) {
          tft->setFont(); tft->getTextBounds(current, 0, 0, &x, &y, &w, &h);
        }
        const int16_t textLeft = valueLeft + (valueWidth - w - unitWidth) / 2;
        const int16_t valueY = tilesPerPage == 2 ? top + (portrait ? 56 : 12) +
                                 (bodyHeight - h - 6 - targetHeight) / 2 : cy - h / 2;
        tft->setTextColor(hasCurrent ? kCustomValue : kCustomLabel);
        tft->setCursor(textLeft - x, valueY - y); tft->print(current);
        tft->setTextSize(1); tft->setFont(); tft->setTextColor(kCustomUnit);
        tft->drawCircle(textLeft + w + 3, valueY + h - 6, 2, kCustomUnit);
        tft->setCursor(textLeft + w + 6, valueY + h - 8); tft->print("C");
        const int16_t targetX = valueLeft + (valueWidth - targetWidth - 10 - unitWidth) / 2;
        const int16_t targetY = valueY + h + 6;
        const int16_t arrowY = targetY + (tilesPerPage == 2 ? targetHeight / 2 : 3);
        const int16_t direction = cooling ? -1 : 1;
        tft->drawLine(targetX, arrowY + direction * 2, targetX + 3, arrowY - direction * 2, accent);
        tft->drawLine(targetX + 3, arrowY - direction * 2, targetX + 6, arrowY + direction * 2, accent);
        tft->setTextColor(reading.setpoint == INT16_MIN ? kCustomLabel : kCustomUnit);
        tft->setFont(targetFont);
        tft->setCursor(targetX + 10 - targetOffsetX, targetY - targetOffsetY); tft->print(setpoint);
        tft->setFont();
        tft->drawCircle(targetX + 10 + targetWidth + 3, targetY + targetHeight - 6, 2, kCustomUnit);
        tft->setCursor(targetX + 10 + targetWidth + 6, targetY + targetHeight - 8); tft->print("C");
        tft->setTextWrap(true);
        valueHashes[row] = contentKey;
      }
      nativeValues |= 1U << row;
      return;
    }
  }
#endif
  DisplayReading reading;
  if (rowModes[row] == kOfflineMode) reading.error = "OFFLINE";
  else if (screen.kind == DisplayKind::Clock) reading.available = true;
  else if (!screen.channel && count && screens[currentFrame].kind == DisplayKind::Custom) reading.error = "--";
  else if (screen.kind == DisplayKind::ImportedEnergy) {
    auto ext = screen.channel ? screen.channel->getExtValue() : nullptr;
    if (ext) {
      auto meter = reinterpret_cast<TElectricityMeter_ExtendedValue_V3*>(ext->value);
      if (meter->measured_values & EM_VAR_FORWARD_ACTIVE_ENERGY) {
        reading.available = true;
        for (uint8_t phase = 0; phase < 3; ++phase)
          reading.numbers[0] += meter->total_forward_active_energy[phase] / 100000.0;
      }
    }
    if (!reading.available) reading.error = "--";
  }
  else DisplayCommon::readScreen(screen, reading);
  if (screen.kind == DisplayKind::Power && screen.forSecondaryValue && reading.available) {
    auto ext = screen.channel->getExtValue();
    auto meter = ext ? reinterpret_cast<TElectricityMeter_ExtendedValue_V3*>(ext->value) : nullptr;
    reading.count = 1;
    reading.available = meter && (meter->measured_values & EM_VAR_POWER_ACTIVE);
    if (reading.available)
      reading.numbers[0] = reading.aggregate * ((meter->measured_values & EM_VAR_POWER_ACTIVE_KW) ? 1000 : 1);
  }
  if (count && screens[currentFrame].kind == DisplayKind::Custom && !reading.available && !reading.error)
    reading.error = "--";
  const bool stateScreen = screen.kind == DisplayKind::Relay || screen.kind == DisplayKind::Binary;
  drawIcon(screen, !stateScreen || reading.numbers[0] != 0, reading.count == 1);
  const char* unit = reading.unit;
  uint8_t precision = 1;
  switch (screen.kind) {
    case DisplayKind::Temperature: unit = "°C"; break;
    case DisplayKind::Humidity: unit = "%"; break;
    case DisplayKind::Pressure: unit = "hPa"; precision = 0; break;
    case DisplayKind::Distance: unit = "m"; precision = 2; break;
    case DisplayKind::Voltage: unit = "V"; precision = reading.count == 1 ? 0 : 1; break;
    case DisplayKind::Current: unit = "A"; break;
    case DisplayKind::Power: unit = "W"; break;
    case DisplayKind::ImportedEnergy: unit = "kWh"; precision = 2; break;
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
      strlcpy(text[i], screen.kind == DisplayKind::Temperature ? "--.-" :
              screen.kind == DisplayKind::Voltage || screen.kind == DisplayKind::Current ||
              screen.kind == DisplayKind::Power || screen.kind == DisplayKind::ImportedEnergy ? "--" : "-1", sizeof(text[i]));
    else if (stateScreen)
      strlcpy(text[i], reading.numbers[0] ? "ON" : "OFF", sizeof(text[i]));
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
    const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
    const int16_t tileWidth = tft->width() / columns;
    const bool meter = screen.kind == DisplayKind::Voltage || screen.kind == DisplayKind::Current ||
                       screen.kind == DisplayKind::Power || screen.kind == DisplayKind::ImportedEnergy;
    const bool portrait = tft->height() > tft->width() && tilesPerPage != 1;
    const int16_t bodyHeight = viewHeight() / rows - (portrait ? 56 : 12) - tileFooterHeight(row);
    const int16_t maxRadius = portrait || meter ? 20 : tileWidth / (tileWidth < 160 ? 8 : 6);
    const int16_t radius = maxRadius < (bodyHeight - 8) / 2 ? maxRadius : (bodyHeight - 8) / 2;
    const int16_t valueLimit = meter ? 240 : 170;
    const int16_t valueWidth = portrait ? tileWidth - 24 : tileWidth - 30 - radius * 2 < valueLimit ? tileWidth - 30 - radius * 2 : valueLimit;
    const int16_t valueLeft = portrait ? 12 : (tileWidth - (radius * 2 + 6 + valueWidth)) / 2 + radius * 2 + 6;
    const uint16_t color = rowModes[row] == kOfflineMode ? kBorder :
        reading.error || !reading.available ? kCustomLabel : stateScreen ?
        (reading.numbers[0] ? kCustomOn : kCustomOff) : kCustomValue;
    if (reading.count == 1 && drawValue(text[0], unit, color))
      return;
    uint32_t contentKey = 2166136261UL;
    for (const char* c = value; *c; ++c) contentKey = (contentKey ^ uint8_t(*c)) * 16777619UL;
    contentKey = (contentKey ^ color) * 16777619UL;
    if (!(nativeValues & (1U << row)) || valueHashes[row] != contentKey) {
      const int16_t left = (row % columns) * tileWidth + valueLeft;
      const int16_t top = clockBarHeight + (row / columns) * (viewHeight() / rows) + (portrait ? 56 : 12);
      const int16_t lineHeight = bodyHeight / reading.count;
      tft->fillRect(left, top, valueWidth, bodyHeight,
                    rowModes[row] == kOfflineMode ? kOfflineTile : customStyle ? kCustomTile : kTile);
      tft->setTextSize(1); tft->setTextWrap(false); tft->setTextColor(color);
      const bool celsius = screen.kind == DisplayKind::Temperature && unit[0];
      const int16_t baseUnitWidth = celsius ? 12 : strlen(unit) * 6;
      const uint8_t unitScale = lineHeight >= 18 && 2 * baseUnitWidth + 24 <= valueWidth ? 2 : 1;
      const int16_t unitWidth = baseUnitWidth * unitScale;
      const int16_t unitHeight = unitWidth ? 8 * unitScale : 0;
      const int16_t gap = unitWidth ? 5 : 0;
      const int16_t numberWidth = valueWidth - unitWidth - gap;
      const GFXfont* valueFont = nullptr;
      for (const auto* font : {&FreeSans18pt7b, &FreeSans12pt7b}) {
        tft->setFont(font);
        bool fits = true;
        for (uint8_t i = 0; i < reading.count; ++i) {
          int16_t x, y;
          uint16_t w, h;
          tft->getTextBounds(text[i], 0, 0, &x, &y, &w, &h);
          fits &= w <= numberWidth && h <= lineHeight - 2;
        }
        if (fits) { valueFont = font; break; }
      }
      for (uint8_t i = 0; i < reading.count; ++i) {
        strlcpy(value, text[i], sizeof(value));
        int16_t x, y;
        uint16_t w, h;
        tft->setFont(valueFont);
        tft->getTextBounds(value, 0, 0, &x, &y, &w, &h);
        if (w > numberWidth && reading.available && !reading.error) {
          snprintf(value, sizeof(value), "%.3g", reading.numbers[i]);
          tft->getTextBounds(value, 0, 0, &x, &y, &w, &h);
        }
        if (w > numberWidth || h > lineHeight - 2) {
          strlcpy(value, "--", sizeof(value));
          tft->getTextBounds(value, 0, 0, &x, &y, &w, &h);
        }
        const int16_t textLeft = left + (valueWidth - w - gap - unitWidth) / 2;
        const int16_t bandHeight = h < unitHeight ? unitHeight : h;
        const int16_t baseline = top + i * lineHeight + (lineHeight - bandHeight) / 2 + bandHeight;
        tft->setTextColor(color);
        tft->setCursor(textLeft - x, baseline - h - y);
        tft->print(value);
        drawTileUnit(tft, unit, celsius, textLeft + w + gap, baseline - unitHeight, unitScale,
                     rowModes[row] == kOfflineMode ? kBorder : kCustomUnit);
      }
      tft->setFont(); tft->setTextWrap(true);
      valueHashes[row] = contentKey;
    }
    nativeValues |= 1U << row;
    return;
  }
}

void TftIli9341::drawPanel() {
  if (panelState == PanelState::Network) {
    const char* interface = "Offline";
    char address[16] = "--";
    for (auto network = Supla::Network::FirstInstance(); network; network = Supla::Network::NextInstance(network)) {
      if (!network->isReady() || !network->getIP()) continue;
      const IPAddress ip(network->getIP());
      snprintf(address, sizeof(address), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
      interface = network->getIntfType() == Supla::Network::IntfType::Ethernet ? "LAN" : "Wi-Fi";
      break;
    }
    char lines[3][48];
    snprintf(lines[0], sizeof(lines[0]), "%s: %s", S_NETWORK, interface);
    snprintf(lines[1], sizeof(lines[1]), "IP: %s", address);
    snprintf(lines[2], sizeof(lines[2]), "SUPLA: %s",
             SuplaDevice.getCurrentStatus() == STATUS_REGISTERED_AND_READY ? "OK" : "Offline");
    const uint8_t* font = ArialMT_Win1250_Plain_16;
    const int16_t lineHeight = (height - 8) / 3;
    for (const auto& line : lines) {
      if (pgm_read_byte(font + 1) > lineHeight || textWidth(line, font) > width - 8)
        font = ArialMT_Win1250_Plain_10;
    }
    for (uint8_t i = 0; i < 3; ++i)
      drawText(4 + i * lineHeight + (lineHeight - pgm_read_byte(font + 1)) / 2, lines[i], font);
    return;
  }
  const char* title;
  const char* value;
  const char* hint;
  getPanelText(title, value, hint);
  if (panelState == PanelState::ConfirmOff && touchReady && touchEnabled()) {
    const uint8_t* font = textWidth(title, ArialMT_Win1250_Plain_24) <= width - 16 ?
        ArialMT_Win1250_Plain_24 : ArialMT_Win1250_Plain_16;
    const int16_t titleY = height - pgm_read_byte(font + 1) - 8;
    if (height >= 64)
      drawText(titleY - pgm_read_byte(ArialMT_Win1250_Plain_10 + 1) - 6, S_HVAC_ROOM_THERMOSTAT,
               ArialMT_Win1250_Plain_10, 8, width - 16);
    drawText(titleY, title, font, 8, width - 16);
    return;
  }
#ifdef SUPLA_HVAC
  char temperature[24];
  if (panelState == PanelState::Thermostat && panelHvac) {
    DisplayThermostat reading;
    DisplayCommon::readThermostat(panelHvac, reading);
    char target[16];
    getTempString(reading.setpoint == INT16_MIN ? TEMPERATURE_NOT_AVAILABLE : reading.setpoint * 0.01f,
                  target, sizeof(target));
    snprintf(temperature, sizeof(temperature), "%s °C", target);
    value = temperature;
  }
#endif
  if (panelState == PanelState::Menu && tft->height() > tft->width()) {
    const uint8_t* menuFont = ArialMT_Win1250_Plain_16;
    drawText(6, title, menuFont);
    if (textWidth(value, menuFont) > width - 8 ||
        30 + pgm_read_byte(menuFont + 1) > height - 19)
      menuFont = ArialMT_Win1250_Plain_10;
    drawText(30, value, menuFont);
    drawText(height - 17, hint, ArialMT_Win1250_Plain_10);
    return;
  }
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
  if (pagesEnabled) return 1;
  if (screens[frame].kind == DisplayKind::Thermostat || screens[frame].kind == DisplayKind::Custom) return 1;
  uint8_t size = 0;
  for (uint8_t i = frame; i < count && size < configuredTiles(); ++i) {
    if (screens[i].kind == DisplayKind::Thermostat || screens[i].kind == DisplayKind::Custom) break;
    ++size;
  }
  return size;
}

void TftIli9341::changePage(int direction) {
  if (!count) return;
  if (touchReady) touchTracker.reset();
  uint8_t previous = 0;
  for (uint8_t frame = 0; frame < count; frame += pageSize(frame)) {
    if (frame > currentFrame) break;
    if (direction > 0 && currentFrame < frame + pageSize(frame)) {
      currentFrame = (frame + pageSize(frame)) % count;
      preparePage();
      lastFrame = millis();
      return;
    }
    if (frame < currentFrame) previous = frame;
  }
  if (currentFrame == 0) {
    for (uint8_t frame = 0; frame < count; frame += pageSize(frame)) previous = frame;
  }
  currentFrame = previous;
  preparePage();
  lastFrame = millis();
}

void TftIli9341::drawRow() {
  const size_t scratchSize = oledConfig.type == TFT_ST7796_4_0 ? sizeof(scratch) : 1200;
  memset(scratch, 0, scratchSize);
  const bool rotationChanged = tft->getRotation() != (tftConfig.rotation & 3);
  if (rotationChanged)
    tft->setRotation(tftConfig.rotation & 3);
  const bool custom = count && screens[currentFrame].kind == DisplayKind::Custom;
  preparePage();
  uint8_t tiles = custom ? customTiles() :
                        count && screens[currentFrame].kind == DisplayKind::Thermostat ? 1 : configuredTiles();
  if (pagesEnabled && count) {
    tiles = configuredPageTiles(screens[currentFrame].screenIndex);
  }
  const bool configMode = SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE;
  const bool panel = panelState != PanelState::Browse && panelState != PanelState::Screens;
  const bool style = custom && !configMode && !panel;
#ifdef SUPLA_LUA_TFT
  if (style && luaPage()) {
    drawLuaRow(rotationChanged);
    return;
  }
  if (renderedLuaPage) {
    renderedLuaPage = 0;
    clockBarHeight = headerHeight();
    height = 0;
    memset(tapTokens, 0, sizeof(tapTokens));
  }
#endif
  const bool list = tiles == 8 && !configMode && !panel && count;
  const uint16_t regionHeight = list ? (tileBounds(7, 8).height + 7) & ~7 :
      (viewHeight() / ((gridLayout && tilesPerPage == 1 ? 1 : 2) * pixelScale)) & ~7;
  const uint16_t maxHeight = (scratchSize * 8 / width) & ~7;
  const uint16_t expectedHeight = (style || gridLayout) && regionHeight > maxHeight ? maxHeight : regionHeight;
  const bool layoutChanged = rotationChanged || customStyle != style || tilesPerPage != tiles || height != expectedHeight ||
      ((style || gridLayout) && pixelScale != (list ? 1 : 2));
  if (layoutChanged) {
    tilesPerPage = tiles;
    for (uint8_t frame = 0; frame < count; frame += pageSize(frame)) {
      if (currentFrame < frame + pageSize(frame)) {
        currentFrame = frame;
        break;
      }
    }
    lastFrame = millis();
  }
  const bool grid = !configMode && !panel && count;
  if (grid != gridLayout || layoutChanged) {
    gridLayout = grid;
    customStyle = style;
    row = 0;
    pixelScale = list ? 1 : 2;
    const uint8_t columns = gridLayout && tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = list ? 8 : gridLayout && tilesPerPage == 1 ? 1 : 2;
    width = tft->width() / (columns * pixelScale);
    height = list ? regionHeight : (viewHeight() / (rows * pixelScale)) & ~7;
    if (gridLayout && height > ((scratchSize * 8 / width) & ~7))
      height = (scratchSize * 8 / width) & ~7;
    for (uint8_t i = 0; i < 8; ++i) {
      valid[i] = iconValid[i] = false;
      rowModes[i] = 255;
    }
    nativeValues = 0;
    tft->fillScreen(customStyle ? kCustomBackground : kBackground);
    clockMinute = 0xFFFE;
  }
  if (row == 0) firstFrame = currentFrame;
  const bool populated = count && row < (custom ? tilesPerPage : pageSize(firstFrame));
  const oledStruct* screen = populated ? (custom ? &customScreens[row] : &screens[firstFrame + row]) : nullptr;
  if (list) {
    drawListRow(screen);
    queueRow();
    drawClockBar();
    row = (row + 1) % 8;
    return;
  }
  const uint8_t nameMask = 1U << row;
  const bool named = screen && (!pagesEnabled || screenName(screen->screenIndex)[0]);
  if (bool(namedTiles & nameMask) != named) {
    namedTiles ^= nameMask;
    rowModes[row] = 255;
  }
  const bool offline = !configMode && !panel && screen && screen->channel && !screen->channel->isStateOnline();
  if (screen && iconValid[row] &&
      ((iconKeys[row] == kCombinedMeasurementsIcon) != (screen->kind == DisplayKind::TemperatureHumidity)))
    rowModes[row] = 255;
  drawTile(configMode ? 2 : panel ? 1 : populated ?
           (offline ? kOfflineMode : screen->kind == DisplayKind::Thermostat ? kThermostatMode : 0) : 3);
  if (configMode) {
    if (row == 0) {
      drawText(5, S_CONFIG_MODE, ArialMT_Win1250_Plain_10);
      drawText(height < 56 ? 18 : height - 34, WiFi.softAPSSID().c_str(), ArialMT_Win1250_Plain_10);
      drawText(height - 17, "192.168.4.1", ArialMT_Win1250_Plain_10);
    }
  }
  else if (panel) {
    if (row == 0)
      drawPanel();
    else if (touchReady && touchEnabled()) {
      if (panelState == PanelState::ConfirmOff) {
        const auto pixel = [&](int16_t x, int16_t y) {
          scratch[x + (y / 8) * width] |= 1U << (y & 7);
        };
        for (uint8_t button = 0; button < 2; ++button) {
          const auto bounds = confirmationButtonBounds(button);
          const int16_t left = bounds.x / pixelScale;
          const int16_t right = left + bounds.width / pixelScale - 1;
          const int16_t top = (bounds.y - clockBarHeight - viewHeight() / 2) / pixelScale;
          const int16_t bottom = top + bounds.height / pixelScale - 1;
          if (panelConfirm == bool(button)) {
            const int16_t center = (left + right) / 2;
            for (int16_t x = center - 8; x <= center + 8; ++x) {
              pixel(x, bottom - 3);
            }
          }
          const char* label = button ? S_YES : S_NO;
          const uint8_t* font = ArialMT_Win1250_Plain_16;
          drawText(top + (bounds.height / pixelScale - pgm_read_byte(font + 1)) / 2,
                   label, font, left + 2, right - left - 3);
        }
      } else {
        const auto pixel = [&](int16_t x, int16_t y) {
          if (x >= 0 && x < width && y >= 0 && y < height)
            scratch[x + (y / 8) * width] |= 1U << (y & 7);
        };
        const auto line = [&](int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
          const int16_t dx = x2 - x1, dy = y2 - y1;
          const int16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
          const int16_t steps = ax > ay ? ax : ay;
          for (int16_t step = 0; step <= steps; ++step) {
            const int16_t x = x1 + (steps ? dx * step / steps : 0);
            const int16_t y = y1 + (steps ? dy * step / steps : 0);
            pixel(x, y); pixel(x + 1, y); pixel(x, y + 1);
          }
        };
        for (uint8_t button = 0; button < 4; ++button) {
          if (panelState == PanelState::Network && (button == 0 || button == 2)) continue;
          const int16_t cx = button * width / 4 + width / 8;
          const int16_t cy = height / 2;
          if (button == 1) {
            line(cx - 6, cy, cx - 2, cy + 4);
            line(cx - 2, cy + 4, cx + 6, cy - 5);
          } else if (button == 3) {
#ifdef SUPLA_HVAC
            if (panelState == PanelState::Thermostat) {
              for (int16_t offset = -5; offset <= 5; offset += 5) {
                pixel(cx + offset, cy); pixel(cx + offset + 1, cy);
                pixel(cx + offset, cy + 1); pixel(cx + offset + 1, cy + 1);
              }
              continue;
            }
#endif
            line(cx - 6, cy, cx + 6, cy);
            line(cx - 6, cy, cx, cy - 6);
            line(cx - 6, cy, cx, cy + 6);
          } else if (panelState == PanelState::Menu) {
            const int16_t direction = button ? 1 : -1;
            line(cx - 5, cy, cx, cy + direction * 5);
            line(cx, cy + direction * 5, cx + 5, cy);
            line(cx, cy - direction * 5, cx, cy + direction * 5);
          } else {
            line(cx - 5, cy, cx + 5, cy);
            if (button) line(cx, cy - 5, cx, cy + 5);
          }
        }
      }
    }
  }
  else if (count) {
    if (populated)
      drawScreen(*screen);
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
  const uint16_t bytes = gridLayout && tilesPerPage != 8 ?
      width * pixelScale * ((pgm_read_byte(ArialMT_Win1250_Plain_16 + 1) + 7) / 8) : width * height / 8;
  for (uint16_t i = 0; i < bytes; i++)
    hash = (hash ^ scratch[i]) * 16777619UL;
  if (gridLayout && tilesPerPage == 8) {
    hash = (hash ^ listValueLeft) * 16777619UL;
    hash = (hash ^ listValueColor) * 16777619UL;
  }
  if (valid[row] && hashes[row] == hash)
    return;
  hashes[row] = hash;
  valid[row] = true;
  pendingRow = row;
  scanLine = gridLayout && tilesPerPage == 8 ? 0 : 4;
  pending = true;
}

bool TftIli9341::flush() {
  if (!pending)
    return false;
  uint16_t pixels[480];
  tft->startWrite();
  if (gridLayout && tilesPerPage == 8) {
    const uint16_t background = rowModes[pendingRow] == kOfflineMode ? kOfflineTile :
                                pendingRow & 1 ? kBackground : kCustomTile;
    const uint16_t nameColor = rowModes[pendingRow] == kOfflineMode ? kBorder : kCustomLabel;
    const auto bounds = tileBounds(pendingRow, 8);
    const uint16_t listHeight = bounds.height < height ? bounds.height : height;
    const uint16_t end = scanLine + 4 < listHeight ? scanLine + 4 : listHeight;
    for (; scanLine < end; ++scanLine) {
      for (uint16_t x = 28; x < width - 4; ++x) {
        const bool on = scratch[x + (scanLine / 8) * width] & (1U << (scanLine & 7));
        pixels[x - 28] = on ? (x >= listValueLeft ? listValueColor : nameColor) : background;
      }
      tft->setAddrWindow(28, bounds.y + scanLine, width - 32, 1);
      tft->writePixels(pixels, width - 32);
    }
    tft->endWrite();
    pending = scanLine < listHeight;
    return true;
  }
  const bool touchConfirm = panelState == PanelState::ConfirmOff && touchReady && touchEnabled();
  const auto confirmBounds = touchConfirm && pendingRow == 1 ? confirmationButtonBounds(0) : TileBounds{};
  const uint16_t end = scanLine + 4 < height - 4 ? scanLine + 4 : height - 4;
  for (; scanLine < end; scanLine++) {
    const bool selected = !touchConfirm && rowModes[pendingRow] == 1 && pendingRow == 0 &&
                          scanLine >= (height >= 64 ? 29 : 19) && scanLine < height - 17;
    const bool offline = rowModes[pendingRow] == kOfflineMode;
    const uint16_t background = touchConfirm ? kBackground :
        offline ? kOfflineTile : customStyle ? kCustomTile : selected ? kSelection : kTile;
    const bool single = gridLayout && tilesPerPage == 1;
    const bool thermostat = customStyle ? customScreens[pendingRow].kind == DisplayKind::Thermostat :
                            gridLayout && firstFrame < count && screens[firstFrame].kind == DisplayKind::Thermostat;
    const bool portrait = tft->height() > tft->width() && tilesPerPage != 1;
    const uint8_t titleEnd = 5 + pgm_read_byte(ArialMT_Win1250_Plain_16 + 1);
    if (gridLayout && scanLine >= 5 && scanLine < titleEnd) {
      if (!(namedTiles & (1U << pendingRow))) continue;
      const uint16_t titleWidth = width * pixelScale;
      const uint16_t lineWidth = titleWidth - 24;
      const uint8_t titleLine = scanLine - 5;
      for (uint16_t x = 12; x < titleWidth - 12; ++x) {
        const bool on = scratch[x + (titleLine / 8) * titleWidth] & (1U << (titleLine & 7));
        pixels[x - 12] = on ? (offline ? kBorder : thermostat && single ? ILI9341_WHITE : kCustomLabel) :
                            thermostat && single ? uint16_t(0x1082) : background;
      }
      const uint8_t columns = tilesPerPage == 4 ? 2 : 1;
      const uint8_t rows = tilesPerPage == 1 ? 1 : 2;
      const uint16_t x = (pendingRow % columns) * (tft->width() / columns) +
                         (tft->width() / columns - lineWidth) / 2;
      const uint16_t y = clockBarHeight + (pendingRow / columns) * (viewHeight() / rows) +
                         (thermostat && single ? 12 : viewHeight() / rows - 27) + titleLine;
      tft->setAddrWindow(x, y, lineWidth, 1);
      tft->writePixels(pixels, lineWidth);
      continue;
    }
    if (thermostat && single && (nativeValues & (1U << pendingRow))) continue;
    if (gridLayout && portrait && scanLine * pixelScale < 56) continue;
    if (gridLayout && scanLine * pixelScale >= viewHeight() / (tilesPerPage == 1 ? 1 : 2) - tileFooterHeight(pendingRow)) continue;
    const uint16_t foreground = touchConfirm ? ILI9341_WHITE : offline ? kBorder : customStyle ?
        (thermostat && !single && scanLine >= height - 20 ? kCustomLabel :
         ((iconKeys[pendingRow] >> 16) & 255) == 7 || ((iconKeys[pendingRow] >> 16) & 255) == 8 ? uint16_t(iconKeys[pendingRow]) : kCustomValue) :
        gridLayout ? kCustomValue : selected ? kAccent : scanLine < 24 ? kMuted : ILI9341_WHITE;
    if (gridLayout && (nativeValues & (1U << pendingRow))) continue;
    const int16_t tileWidth = tft->width() / (tilesPerPage == 4 ? 2 : 1);
    const int16_t bodyHeight = viewHeight() / (single ? 1 : 2) - (portrait ? 56 : 12) - tileFooterHeight(pendingRow);
    const int16_t maxRadius = portrait ? 20 : tileWidth / (tileWidth < 160 ? 8 : 6);
    const int16_t radius = maxRadius < (bodyHeight - 8) / 2 ? maxRadius : (bodyHeight - 8) / 2;
    const int16_t valueWidth = portrait ? tileWidth - 24 : tileWidth - 30 - radius * 2 < 170 ? tileWidth - 30 - radius * 2 : 170;
    const int16_t valueLeft = portrait ? 12 : (tileWidth - (radius * 2 + 6 + valueWidth)) / 2 + radius * 2 + 6;
    const uint16_t left = gridLayout ? (valueLeft + 1) / pixelScale :
                          (rowModes[pendingRow] == 0 || offline) && scanLine < 24 ? 24 : 4;
    const uint16_t right = gridLayout ? (valueLeft + valueWidth) / pixelScale : width - 4;
    const uint16_t lineWidth = (right - left) * pixelScale;
    for (uint16_t x = left; x < right; x++) {
      const bool on = scratch[x + (scanLine / 8) * width] & (1U << (scanLine & 7));
      uint16_t pixelBackground = background;
      if (touchConfirm && pendingRow == 1) {
        const uint8_t button = x >= width / 2;
        const int16_t localX = x - confirmBounds.x / pixelScale - button * width / 2;
        const int16_t localY = scanLine - (confirmBounds.y - clockBarHeight - viewHeight() / 2) / pixelScale;
        const int16_t buttonWidth = confirmBounds.width / pixelScale;
        const int16_t buttonHeight = confirmBounds.height / pixelScale;
        if (localX >= 0 && localX < buttonWidth && localY >= 0 && localY < buttonHeight) {
          const int16_t dx = localX < 6 ? 5 - localX : localX >= buttonWidth - 6 ? localX - buttonWidth + 6 : 0;
          const int16_t dy = localY < 6 ? 5 - localY : localY >= buttonHeight - 6 ? localY - buttonHeight + 6 : 0;
          if (dx * dx + dy * dy <= 36) pixelBackground = button ? 0xA240 : 0x2945;
        }
      }
      for (uint8_t i = 0; i < pixelScale; ++i)
        pixels[(x - left) * pixelScale + i] = on ? foreground : pixelBackground;
    }
    const uint8_t columns = gridLayout && tilesPerPage == 4 ? 2 : 1;
    const uint8_t rows = gridLayout && tilesPerPage == 1 ? 1 : 2;
    const uint16_t y = clockBarHeight + (pendingRow / columns) * (viewHeight() / rows) + scanLine * pixelScale;
    const uint16_t x = (pendingRow % columns) * (tft->width() / columns) + left * pixelScale;
    tft->setAddrWindow(x, y, lineWidth, pixelScale);
    for (uint8_t i = 0; i < pixelScale; ++i)
      tft->writePixels(pixels, lineWidth);
  }
  tft->endWrite();
  pending = scanLine < height - 4;
  return true;
}

void TftIli9341::identifyTouch(TouchEvent& event, const TftTouch::Point& point) {
  event.page = event.tile = event.screen = 255;
  if (!gridLayout || !count || currentFrame >= count || firstFrame != currentFrame) return;
  event.page = pagesEnabled ? screens[currentFrame].screenIndex : currentFrame;
  const bool custom = screens[currentFrame].kind == DisplayKind::Custom;
  const uint8_t tiles = custom ? tilesPerPage : pageSize(currentFrame);
  for (uint8_t tile = 0; tile < tiles; ++tile) {
    const auto bounds = tileBounds(tile, tilesPerPage);
    if (point.x < bounds.x || point.x >= bounds.x + bounds.width ||
        point.y < bounds.y || point.y >= bounds.y + bounds.height) continue;
    event.tile = tile;
#ifdef SUPLA_LUA_TFT
    if (luaPage()) return;
#endif
    event.screen = custom ? customScreens[tile].screenIndex : screens[currentFrame + tile].screenIndex;
    return;
  }
}

bool TftIli9341::handleTouchTap(const TouchEvent& event) {
  touchLastAction = "IGNORED";
  const auto inside = [&](int16_t x, int16_t y, int16_t w, int16_t h) {
    return touchStart.x >= x && touchStart.x < x + w && touchStart.y >= y && touchStart.y < y + h &&
           event.x >= x && event.x < x + w && event.y >= y && event.y < y + h;
  };
  if (panelState != PanelState::Browse && panelState != PanelState::Screens) {
    if (rowModes[1] != 1) return false;
    if (panelState == PanelState::ConfirmOff) {
      for (uint8_t button = 0; button < 2; ++button) {
        const auto bounds = confirmationButtonBounds(button);
        if (!inside(bounds.x, bounds.y, bounds.width, bounds.height)) continue;
        panelConfirm = button != 0;
        touchLastAction = panelConfirm ? "POWER OFF: YES" : "POWER OFF: NO";
        handlePanelAction(Supla::ON_PRESS, DISPLAY_PANEL_OK_SHORT, true);
        return true;
      }
      return false;
    }
    for (uint8_t button = 0; button < 4; ++button) {
      if (!inside(button * tft->width() / 4 + 8, clockBarHeight + viewHeight() / 2 + 8,
                  tft->width() / 4 - 16, viewHeight() / 2 - 16)) continue;
      if (button == 3) {
#ifdef SUPLA_HVAC
        if (panelState == PanelState::Thermostat) {
          touchLastAction = "MENU";
          panelState = PanelState::Menu;
          panelSelection = 0;
        } else
#endif
        {
          touchLastAction = "BACK";
          panelState = panelState == PanelState::Network ? PanelState::Menu : PanelState::Browse;
          panelActive = panelState == PanelState::Menu;
        }
        panelConfirm = panelError = false;
      } else {
        touchLastAction = button == 0 ? "MINUS" : button == 1 ? "OK" : "PLUS";
        handlePanelAction(Supla::ON_PRESS, button == 0 ? DISPLAY_PANEL_MINUS :
                          button == 1 ? DISPLAY_PANEL_OK_SHORT : DISPLAY_PANEL_PLUS, true);
      }
      return true;
    }
    return false;
  }
  if (inside(0, 0, tft->width(), clockBarHeight)) {
    touchLastAction = touchStart.x < 32 ? "MENU: GEAR" : "MENU: CLOCK";
    if (panelState == PanelState::Screens) panelState = PanelState::Browse;
    handlePanelAction(Supla::ON_PRESS, DISPLAY_PANEL_OK_LONG, true);
    return true;
  }
  if (event.tile == 255 || currentFrame >= count || !gridLayout) return false;
  const auto bounds = tileBounds(event.tile, tilesPerPage);
  if (!inside(bounds.x, bounds.y, bounds.width, bounds.height)) return false;
  if (panelState == PanelState::Screens) {
    touchLastAction = "OK";
    handlePanelAction(Supla::ON_PRESS, DISPLAY_PANEL_OK_SHORT, true);
    return true;
  }
  const bool custom = screens[currentFrame].kind == DisplayKind::Custom;
  if (event.tile >= (custom ? tilesPerPage : pageSize(currentFrame))) return false;
#ifdef SUPLA_LUA_TFT
  if (luaPage()) {
    if (event.page != (pagesEnabled ? screens[currentFrame].screenIndex : currentFrame) ||
        !pressedToken || tapTokens[event.tile] != pressedToken || !NxLua::tapTftTile(pressedToken)) return false;
    touchLastAction = "LUA: TAP";
    return true;
  }
#endif
  const auto& screen = custom ? customScreens[event.tile] : screens[currentFrame + event.tile];
  if (screen.screenIndex != event.screen || !screen.channel || !screen.channel->isStateOnline()) return false;
#ifdef SUPLA_TFT_RELAY_TOUCH
  if (screen.kind == DisplayKind::Relay) {
    if (touchRelayMoved) return false;
    const auto channel = screen.channel->getChannelNumber();
    bool localRelay = false;
#ifdef SUPLA_RELAY
    const auto relay = cm.relays.find(channel);
    localRelay = relay != cm.relays.end() && relay->second.ptr;
#endif
#ifdef SUPLA_VIRTUAL_RELAY
    localRelay = localRelay || VirtualRelays::isChannelUsed(channel);
#endif
#ifdef SUPLA_DIGITAL_IO_EXPANDER
    localRelay = localRelay || Supla::IoExpander::getOutputFlags(channel);
#endif
    if (!localRelay) return false;
    auto *element = Supla::Element::getElementByChannelNumber(channel);
    if (!element || element->getChannel() != screen.channel) return false;
    touchLastAction = "RELAY: TOGGLE";
    static_cast<Supla::Control::Relay *>(element)->handleAction(Supla::ON_PRESS, Supla::TOGGLE);
    return true;
  }
#endif
#ifdef SUPLA_HVAC
  if (screen.kind != DisplayKind::Thermostat || !screen.hvac) return false;
  if (tilesPerPage == 1) {
    const auto geometry = thermostatGeometry(0, false);
    for (uint8_t button = 0; button < 2; ++button) {
      const auto bounds = thermostatButtonBounds(geometry, button, tft->width(), tft->height());
      if (!inside(bounds.x, bounds.y, bounds.width, bounds.height)) continue;
      touchLastAction = button ? "PLUS" : "MINUS";
      handlePanelAction(Supla::ON_PRESS, button ? DISPLAY_PANEL_PLUS : DISPLAY_PANEL_MINUS, true);
      return true;
    }
    if (thermostatMenuEnabled()) {
      const int16_t buttonWidth = (tft->width() - 24) / 2;
      for (uint8_t button = 0; button < 2; ++button) {
        if (!inside(12 + button * buttonWidth, geometry.toolbarY, buttonWidth, 28)) continue;
        touchLastAction = button ? "AUTO/MANUAL" : "POWER";
        if (button == 1) {
          panelActive = true;
          panelHvac = screen.hvac;
          screen.hvac->handleAction(Supla::ON_PRESS, Supla::TOGGLE_MANUAL_WEEKLY_SCHEDULE_MODES);
        } else {
          handlePanelAction(Supla::ON_PRESS, DISPLAY_PANEL_OK_SHORT, true);
        }
        return true;
      }
    }
  }
  if (gridLayout && (tilesPerPage == 1 || tilesPerPage == 2)) {
    const bool compact = tilesPerPage == 2;
    const bool landscape = tft->width() > tft->height();
    const auto geometry = thermostatGeometry(event.tile, compact);
    const int16_t areaWidth = geometry.radius * (compact ? 15 : 16) / 10;
    const int16_t areaHeight = geometry.radius * (compact ? 5 : 6) / 10;
    const int16_t valueY = !compact && landscape && touchReady && touchEnabled() ?
        (geometry.cy < geometry.toolbarY - 70 ? geometry.cy : geometry.toolbarY - 70) :
        geometry.cy + (compact ? 3 : 5);
    if (!inside(geometry.cx - areaWidth / 2, valueY - areaHeight / 2 - 3,
                areaWidth, areaHeight + 6)) return false;
  }
  panelHvac = screen.hvac;
  touchLastAction = "THERMOSTAT PANEL";
  panelState = PanelState::Thermostat;
  panelActive = true;
  panelConfirm = panelError = false;
  return true;
#else
  return false;
#endif
}

#ifdef SUPLA_HVAC
TftIli9341::TouchTemperatureButton::TouchTemperatureButton(TftIli9341* owner)
    : Supla::Control::Button(static_cast<Supla::Io::Base*>(this), 0, false, false), owner(owner) {
  dontUseOnLoadConfig();
  setDebounceDelay(0);
  setSwNoiseFilterDelay(0);
  setHoldTime(500);
  repeatOnHoldEvery(200);
  addAction(0, this, Supla::ON_HOLD);
}

void TftIli9341::TouchTemperatureButton::handleAction(int event, int action) {
  if (event == Supla::ON_HOLD && pressed) owner->repeatTouchTemperature();
}

void TftIli9341::repeatTouchTemperature() {
  if (!touchHoldAction || !touchDown || !touchReady || !touchEnabled() || !enabled ||
      touchPage != currentFrame || touchPanelState != panelState ||
      SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE) return;
  touchHoldRepeated = true;
  touchLastAction = touchHoldAction == DISPLAY_PANEL_PLUS ? "HOLD: PLUS" : "HOLD: MINUS";
  handlePanelAction(Supla::ON_PRESS, touchHoldAction, true);
  lastInput = lastFrame = panelLastInput = millis();
  if (pending) valid[pendingRow] = false;
  pending = false;
  row = 0;
  lastDraw = millis() - 500;
}
#endif

void TftIli9341::pollTouch() {
  const uint32_t now = millis();
  if (now - lastTouchPoll < TftTouch::kPollIntervalMs) return;
  lastTouchPoll = now;
  if (!touchReady || !touchEnabled()) {
#ifdef SUPLA_HVAC
    touchTemperatureButton.pressed = false;
    touchHoldAction = 0;
#endif
    touchDown = false;
    touchTracker.reset();
    return;
  }
  TftTouch::RawPoint raw = {};
  bool down = false;
  if (touchIrq < 0 || digitalRead(touchIrq) == LOW) {
    // End RAMWR before the shared bus carries XPT2046 bytes.
    if (touchSharesSpi && oledConfig.type == TFT_ST7796_4_0)
      tft->sendCommand(ST77XX_NOP);
    digitalWrite(pins[2], HIGH);
    down = touchReader.read(raw);
  }
#ifdef SUPLA_TFT_RELAY_TOUCH
  const bool startRelayTouch = down && !touchDown && !touchTracker.isPressed();
#endif
  touchDown = down;
  if (down) {
    touchRaw = raw;
    touchRotation = tft->getRotation();
    touchWidth = tft->width();
    touchHeight = tft->height();
    touchPosition = TftTouch::mapPoint(raw, touchRotation, touchWidth, touchHeight, touchCalibration);
#ifdef SUPLA_TFT_RELAY_TOUCH
    if (startRelayTouch) {
      touchRelayStart = touchPosition;
      touchRelayMoved = false;
    } else {
      const int16_t dx = touchPosition.x - touchRelayStart.x;
      const int16_t dy = touchPosition.y - touchRelayStart.y;
      touchRelayMoved |= dx > 8 || dx < -8 || dy > 8 || dy < -8;
    }
#endif
    touchSampleAt = now;
    ++touchSamples;
  }
  if (down && idle) {
    touchLastAction = "WAKE";
    power(true);
    lastInput = lastFrame = now;
    touchTracker.reset();
#ifdef SUPLA_HVAC
    touchTemperatureButton.pressed = false;
    touchHoldAction = 0;
#endif
    return;
  }
  if (orderRevision != screenOrderRevision || hiddenScreens != oledConfig.hiddenScreens ||
      firstFrame != currentFrame || tft->getRotation() != (tftConfig.rotation & 3) ||
      SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE) {
#ifdef SUPLA_HVAC
    touchTemperatureButton.pressed = false;
    touchHoldAction = 0;
#endif
    touchTracker.reset();
    return;
  }
  bool holding = false;
#ifdef SUPLA_HVAC
  if (touchHoldAction && (touchPanelState != panelState || touchPage != currentFrame || !enabled ||
      (down && (touchPosition.x < touchHoldBounds.x || touchPosition.x >= touchHoldBounds.x + touchHoldBounds.width ||
                touchPosition.y < touchHoldBounds.y || touchPosition.y >= touchHoldBounds.y + touchHoldBounds.height)))) {
    touchTemperatureButton.pressed = false;
    touchHoldAction = 0;
  }
  holding = touchHoldAction != 0;
#endif
#ifdef SUPLA_LUA_TFT
  if (canvas && canvas->pressed && luaPage() == canvas->data.page && touchTracker.isPressed()) holding = true;
#endif
  const auto update = touchTracker.update(down, raw, now, tft->getRotation(), tft->width(), tft->height(), holding);
  if (down) {
    lastInput = lastFrame = now;
  }
#ifdef SUPLA_HVAC
  if (update.has(TftTouch::Event::Cancel) || update.has(TftTouch::Event::SwipeLeft) ||
      update.has(TftTouch::Event::SwipeRight)) touchHoldAction = 0;
  touchTemperatureButton.pressed = touchHoldAction && touchTracker.isPressed();
#endif
  if (!update.events) return;
  TouchEvent event;
  event.sequence = touchEvent.sequence + 1;
  event.events = update.events;
  event.x = update.point.x;
  event.y = update.point.y;
  if (update.has(TftTouch::Event::Press)) {
    touchStart = update.point;
    touchPanelState = panelState;
    touchTargetClockBar = clockBarHeight;
#ifdef SUPLA_HVAC
    touchTargetSingle = false;
    if (gridLayout && tilesPerPage == 1 && currentFrame < count
#ifdef SUPLA_LUA_TFT
        && !luaPage()
#endif
    ) {
      const auto& screen = screens[currentFrame].kind == DisplayKind::Custom ? customScreens[0] : screens[currentFrame];
      if (screen.kind == DisplayKind::Thermostat && screen.hvac && screen.channel && screen.channel->isStateOnline()) {
        touchTargetSingle = true;
        touchTargetToolbar = thermostatMenuEnabled();
        touchTargetGeometry = thermostatGeometry(0, false);
      }
    }
#endif
    identifyTouch(event, update.point);
    touchPage = event.page;
    touchTile = event.tile;
    touchScreen = event.screen;
#ifdef SUPLA_LUA_TFT
    pressedToken = event.tile < 8 ? tapTokens[event.tile] : 0;
#endif
#ifdef SUPLA_HVAC
    touchHoldAction = 0;
    touchHoldRepeated = false;
    if (!idle && (panelState == PanelState::Browse || panelState == PanelState::Thermostat)) {
      for (uint8_t button = 0; button < 2; ++button) {
        TileBounds bounds = {};
        if (panelState == PanelState::Browse) {
          if (!touchTargetSingle) break;
          bounds = thermostatButtonBounds(touchTargetGeometry, button, tft->width(), tft->height());
        } else {
          if (!panelHvac || rowModes[1] != 1) break;
          bounds = {int16_t(button * tft->width() / 2 + 8), int16_t(clockBarHeight + viewHeight() / 2 + 8),
                    int16_t(tft->width() / 4 - 16), int16_t(viewHeight() / 2 - 16)};
        }
        if (event.x < bounds.x || event.x >= bounds.x + bounds.width ||
            event.y < bounds.y || event.y >= bounds.y + bounds.height) continue;
        touchHoldBounds = bounds;
        touchHoldAction = button ? DISPLAY_PANEL_PLUS : DISPLAY_PANEL_MINUS;
        touchTemperatureButton.pressed = true;
        break;
      }
    }
#endif
  } else {
    event.page = touchPage;
    event.tile = touchTile;
    event.screen = touchScreen;
  }
  touchEvent = event;
#ifdef SUPLA_LUA_TFT
  if (canvasTouch(update, now)) return;
#endif
  if (update.has(TftTouch::Event::Tap)
#ifdef SUPLA_HVAC
      && !touchHoldRepeated
#endif
      ) {
    SUPLA_LOG_DEBUG("TFT touch: page=%u tile=%u screen=%u x=%d y=%d",
                   event.page, event.tile, event.screen, event.x, event.y);
    touchLastAction = "IGNORED: PANEL CHANGED";
    if (touchPanelState == panelState && handleTouchTap(event)) {
      lastInput = lastFrame = panelLastInput = now;
      if (pending) valid[pendingRow] = false;
      pending = false;
      row = 0;
      lastDraw = now - 500;
      touchTracker.reset();
    }
  }
  if (touchSwipeEnabled() && (panelState == PanelState::Browse || panelState == PanelState::Screens) &&
      (update.has(TftTouch::Event::SwipeLeft) || update.has(TftTouch::Event::SwipeRight))) {
    touchLastAction = update.has(TftTouch::Event::SwipeLeft) ? "NEXT PAGE" : "PREVIOUS PAGE";
    const uint8_t previous = currentFrame;
    changePage(update.has(TftTouch::Event::SwipeLeft) ? 1 : -1);
    if (currentFrame != previous) {
      touchPageRedraw = true;
      if (pending) valid[pendingRow] = false;
      pending = false;
      row = 0;
      lastDraw = now - 500;
    }
  }
  if (update.has(TftTouch::Event::Release)) {
#ifdef SUPLA_HVAC
    touchTemperatureButton.pressed = false;
    touchHoldAction = 0;
#endif
    touchPage = touchTile = touchScreen = 255;
  }
}

void TftIli9341::iterateAlways() {
  if (!tft)
    return;
  pollTouch();
  const bool flushing = flush();
  if (flushing) return;
#ifdef SUPLA_LUA_TFT
  syncLuaPages();
#endif
  const uint8_t barHeight = headerHeight();
  if (hiddenScreens != oledConfig.hiddenScreens || clockMode != configuredClock() ||
      clockBarHeight != barHeight || orderRevision != screenOrderRevision) {
    clockMode = configuredClock();
    collectScreens();
#ifdef SUPLA_LUA_TFT
    luaPageCount = renderedLuaPage = 0;
    luaSession = 0;
    syncLuaPages();
    memset(tapTokens, 0, sizeof(tapTokens));
    pressedToken = 0;
#endif
    clockBarHeight = headerHeight();
    currentFrame = firstFrame = row = 0;
    panelState = PanelState::Browse;
    panelActive = panelConfirm = panelError = false;
#ifdef SUPLA_HVAC
    panelHvac = nullptr;
#endif
    nativeValues = 0;
    for (uint8_t i = 0; i < 8; ++i) {
      valid[i] = iconValid[i] = false;
      rowModes[i] = 255;
    }
    lastFrame = millis();
    tft->fillScreen(customStyle ? kCustomBackground : kBackground);
    clockMinute = 0xFFFE;
  }
  const uint32_t now = millis();
  if (panelActive && now - panelLastInput >= 15000) {
    panelState = PanelState::Browse;
    panelActive = panelConfirm = panelError = false;
  }
  if (!touchPageRedraw && now - lastDraw < (gridLayout ? 500U / tilesPerPage : 250U))
    return;
  lastDraw = now;
  const bool configMode = SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE;
  if (configMode) {
    panelState = PanelState::Browse;
    panelActive = false;
  }
  const bool awake = configMode || panelActive || !oledConfig.backlightTime ||
                     now - lastInput < uint32_t(oledConfig.backlightTime) * 1000;
  power(awake);
  if (!enabled)
    return;
  if (!configMode && row == 0 && !panelActive && count && oledConfig.screenTime && now - lastFrame >= uint32_t(oledConfig.screenTime) * 1000) {
    changePage(1);
  }
  drawRow();
  if (row == 0) touchPageRedraw = false;
}

#ifdef SUPLA_HVAC
Supla::Control::HvacBase* TftIli9341::selectedHvac() {
#ifdef SUPLA_LUA_TFT
  if (luaPage()) return nullptr;
#endif
  preparePage();
  if (currentFrame >= count) return nullptr;
  if (screens[currentFrame].kind != DisplayKind::Custom) return screens[currentFrame].hvac;
  const auto& screen = customScreens[0];
  if ((pagesEnabled ? configuredPageTiles(screens[currentFrame].screenIndex) : customTiles()) != 1 || screen.kind != DisplayKind::Thermostat ||
      !screen.channel || !screen.channel->isStateOnline()) return nullptr;
  return screen.hvac;
}
#endif

void TftIli9341::handleAction(int event, int action) {
  if (!tft)
    return;
  if (action >= DISPLAY_PANEL_MINUS && action <= DISPLAY_PANEL_OK_SHORT) {
    if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE)
      return;
    if (idle) {
      power(true);
      lastInput = lastFrame = millis();
      return;
    }
    handlePanelAction(event, action);
    power(true);
    lastInput = lastFrame = millis();
    return;
  }
  if (action == DISPLAY_NEXT_FRAME) {
    const bool waking = idle;
    power(true);
    lastInput = lastFrame = millis();
    if (!waking && count) changePage(1);
    return;
  }
#ifdef SUPLA_HVAC
  auto hvac = selectedHvac();
  if (hvac && (action == Supla::DECREASE_TEMPERATURE || action == Supla::INCREASE_TEMPERATURE ||
               action == Supla::TOGGLE || action == Supla::TOGGLE_MANUAL_WEEKLY_SCHEDULE_MODES)) {
    const bool waking = idle;
    power(true);
    lastInput = lastFrame = millis();
    if (waking) return;
    if (action == Supla::DECREASE_TEMPERATURE || action == Supla::INCREASE_TEMPERATURE)
      hvac->setButtonTemperatureStep(10);
    hvac->handleAction(0, action);
  }
#endif
}

void TftIli9341::sendOption(Supla::WebSender* sender) {
  sender->selectOption(TFT_ILI9341_2_8, "TFT ILI9341 — SPI", oledConfig.type == TFT_ILI9341_2_8);
  sender->selectOption(TFT_ST7796_4_0, "TFT ST7796 — SPI", oledConfig.type == TFT_ST7796_4_0);
  sender->selectOption(TFT_ST7789_2_8, "TFT ST7789 — SPI (CYD v3)", oledConfig.type == TFT_ST7789_2_8);
}

void TftIli9341::sendTouchDiagnostics(Supla::WebSender* sender) {
  auto details = sender->tag("details");
  details.close();
  sender->tag("summary").attr("style", "cursor:pointer").body(S_TOUCH_DIAGNOSTICS);
  auto box = sender->tag("div");
  box.attr("id", "tft_touch_diagnostics").close();
  sender->tag("p").body(S_TOUCH_DIAGNOSTICS_HINT);
  char value[256];
  const auto field = [&](const char* id, const char* label) {
    sender->labeledField(id, label, [&]() {
      sender->tag("output").attr("id", id).attr("style", "display:block;overflow-wrap:anywhere").body(value);
    });
  };
  const auto* display = activeTft;
  const char* panel = "BROWSE";
  const char* blocked = !touchEnabled() ? "DISABLED" : !display || !display->touchReady ? "NOT READY" : "NONE";
  if (display) {
    switch (display->panelState) {
      case PanelState::ConfirmOff: panel = "CONFIRM OFF"; break;
      case PanelState::Menu: panel = "MENU"; break;
      case PanelState::Screens: panel = "SCREENS"; break;
      case PanelState::Network: panel = "NETWORK"; break;
#ifdef SUPLA_HVAC
      case PanelState::Thermostat: panel = "THERMOSTAT"; break;
      case PanelState::Mode: panel = "MODE"; break;
      case PanelState::Schedule: panel = "SCHEDULE"; break;
#endif
      default: break;
    }
    if (display->touchReady && touchEnabled()) {
      if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE) blocked = "CONFIG MODE";
      else if (display->orderRevision != screenOrderRevision || display->hiddenScreens != oledConfig.hiddenScreens ||
               display->firstFrame != display->currentFrame) blocked = "LAYOUT";
      else if (display->tft && display->tft->getRotation() != (tftConfig.rotation & 3)) blocked = "ROTATION";
    }
  }
  snprintf(value, sizeof(value), "enabled=%u, ready=%u, down=%u, block=%s, panel=%s",
           unsigned(touchEnabled()), unsigned(display && display->touchReady),
           unsigned(display && display->touchDown), blocked, panel);
  field("tft_touch_diag_status", S_STATUS);
  const bool sampled = display && display->touchSamples;
  if (sampled)
    snprintf(value, sizeof(value), "X=%u, Y=%u, Z=%u, n=%lu", unsigned(display->touchRaw.x),
             unsigned(display->touchRaw.y), unsigned(display->touchRaw.pressure),
             static_cast<unsigned long>(display->touchSamples));
  else strlcpy(value, "--", sizeof(value));
  field("tft_touch_diag_raw", S_TOUCH_DIAGNOSTICS_RAW);
  if (sampled && display->tft)
    snprintf(value, sizeof(value), "X=%d, Y=%d; rotation=%u; screen=%dx%d", display->touchPosition.x,
             display->touchPosition.y, unsigned(display->touchRotation * 90),
             int(display->touchWidth), int(display->touchHeight));
  else strlcpy(value, "--", sizeof(value));
  field("tft_touch_diag_position", S_TOUCH_DIAGNOSTICS_POSITION);
  if (display && display->touchEvent.sequence) {
    const auto& event = display->touchEvent;
    const char* name = (event.events & uint8_t(TftTouch::Event::Tap)) ? "TAP" :
        (event.events & uint8_t(TftTouch::Event::SwipeLeft)) ? "SWIPE LEFT" :
        (event.events & uint8_t(TftTouch::Event::SwipeRight)) ? "SWIPE RIGHT" :
        (event.events & uint8_t(TftTouch::Event::Press)) ? "PRESS" :
        (event.events & uint8_t(TftTouch::Event::Release)) ? "RELEASE" : "CANCEL";
    snprintf(value, sizeof(value), "#%lu %s (0x%02X), X=%d, Y=%d; page=%u, tile=%u, source=%u",
             static_cast<unsigned long>(event.sequence), name, unsigned(event.events), event.x, event.y,
             unsigned(event.page), unsigned(event.tile), unsigned(event.screen));
  } else strlcpy(value, "--", sizeof(value));
  field("tft_touch_diag_event", S_TOUCH_DIAGNOSTICS_EVENT);
  strlcpy(value, display ? display->touchLastAction : "NONE", sizeof(value));
  field("tft_touch_diag_action", S_TOUCH_DIAGNOSTICS_ACTION);
  if (sampled)
    snprintf(value, sizeof(value), "%lu ms", static_cast<unsigned long>(millis() - display->touchSampleAt));
  else strlcpy(value, "--", sizeof(value));
  field("tft_touch_diag_age", S_TOUCH_DIAGNOSTICS_AGE);
  const auto calibration = display ? display->touchCalibration : configuredTouchCalibration();
  snprintf(value, sizeof(value), "X=%u..%u, Y=%u..%u; swapXY=%u, reverseX=%u, reverseY=%u",
           unsigned(calibration.minX), unsigned(calibration.maxX), unsigned(calibration.minY), unsigned(calibration.maxY),
           unsigned(calibration.swapXY), unsigned(calibration.reverseX), unsigned(calibration.reverseY));
  field("tft_touch_diag_calibration", S_TOUCH_DIAGNOSTICS_CALIBRATION);
  strlcpy(value, "--", sizeof(value));
  if (display && display->tft && display->touchEvent.sequence) {
    snprintf(value, sizeof(value), "clock: height=%u", unsigned(display->touchTargetClockBar));
#ifdef SUPLA_HVAC
    if (display->touchTargetSingle) {
      const auto geometry = display->touchTargetGeometry;
      const auto minus = thermostatButtonBounds(geometry, 0, display->touchWidth, display->touchHeight);
      const auto plus = thermostatButtonBounds(geometry, 1, display->touchWidth, display->touchHeight);
      snprintf(value, sizeof(value), "-: x=%d..%d, y=%d..%d; +: x=%d..%d, y=%d..%d; toolbar=%u: y=%d..%d; clock: height=%u",
               minus.x, minus.x + minus.width - 1, minus.y, minus.y + minus.height - 1,
               plus.x, plus.x + plus.width - 1, plus.y, plus.y + plus.height - 1,
               unsigned(display->touchTargetToolbar), geometry.toolbarY, geometry.toolbarY + 27,
               unsigned(display->touchTargetClockBar));
    }
#endif
  }
  field("tft_touch_diag_targets", S_TOUCH_DIAGNOSTICS_TARGETS);
  box.end();
  sender->tag("button").attr("type", "button").attr("id", "tft_touch_diag_refresh").body(S_TOUCH_DIAGNOSTICS_REFRESH);
  sender->tag("p").attr("id", "tft_touch_diag_error").attr("hidden", "hidden").body(S_TOUCH_DIAGNOSTICS_ERROR);
  sender->tag("script").body([&]() {
    sender->send(R"JS((()=>{
const button=document.getElementById('tft_touch_diag_refresh'),error=document.getElementById('tft_touch_diag_error');
button.addEventListener('click',async()=>{
button.disabled=true;error.hidden=true;
try{
const response=await fetch(location.pathname,{cache:'no-store',credentials:'same-origin'});
if(!response.ok)throw Error();
const page=new DOMParser().parseFromString(await response.text(),'text/html');
const data=page.getElementById('tft_touch_diagnostics');
if(!data)throw Error();
document.getElementById('tft_touch_diagnostics').replaceWith(data);
}catch(e){error.hidden=false}finally{button.disabled=false}
});
})())JS");
  });
  details.end();
}

void TftIli9341::sendConfig(Supla::WebSender* sender) {
  auto spi = sender->tag("fieldset");
  spi.attr("id", "tft_spi").attr("style", "border:0;padding:0;margin:0").close();
  auto colors = sender->tag("fieldset");
  colors.attr("id", "st7796_colors").attr("style", "border:0;padding:0;margin:0").close();
  labeledFieldP(sender, "st7796_invert_colors", PSTR(S_TFT_INVERT_COLORS), [&]() {
    sender->selectInput("st7796_invert_colors", "st7796_invert_colors", [&]() {
      const bool inverted = oledConfig.channelView & ST7796_INVERT_COLORS;
      selectOptionP(sender, 0, PSTR(S_NO), !inverted);
      selectOptionP(sender, 1, PSTR(S_YES), inverted);
    });
  });
  colors.end();
  int8_t configuredPins[6];
  if (readTftPins(configuredPins) && configuredPins[5] >= 0) {
    labeledFieldP(sender, "tft_idle_brightness", PSTR(S_TFT_IDLE_BRIGHTNESS), [&]() {
      const uint8_t maximum = (oledConfig.brightness * 100U + 127) / 255;
      const uint8_t value = tftOptions & 0x7F;
      sender->numberInput("tft_idle_brightness", {0, maximum, value < maximum ? value : maximum, 1});
    });
    sender->tag("p").body(flashText(sender, PSTR(S_TFT_IDLE_HINT)));
  }
  labeledFieldP(sender, "tft_number_enabled", PSTR(S_TFT_SCREEN_NUMBER), [&]() {
    sender->checkboxInput(nullptr, "tft_number_enabled", screenNumberEnabled());
  });
  sender->voidTag("input").attr("type", "hidden").attr("name", "tft_number")
      .attr("id", "tft_number_value").attr("value", screenNumberEnabled() ? "1" : "0").finish();
  labeledFieldP(sender, "tft_rotation", PSTR(S_ORIENTATION), [&]() {
    sender->selectInput("tft_rotation", "tft_rotation", [&]() {
      selectOptionP(sender, 0, PSTR("0° - " S_PORTRAIT), (tftConfig.rotation & 3) == 0);
      selectOptionP(sender, 1, PSTR("90° - " S_LANDSCAPE), (tftConfig.rotation & 3) == 1);
      selectOptionP(sender, 2, PSTR("180° - " S_PORTRAIT_INV), (tftConfig.rotation & 3) == 2);
      selectOptionP(sender, 3, PSTR("270° - " S_LANDSCAPE_INV), (tftConfig.rotation & 3) == 3);
    });
  });
  if (!pagesEnabled) labeledFieldP(sender, "tft_layout", PSTR(S_LAYOUT), [&]() {
    sender->selectInput("tft_layout", "tft_layout", [&]() {
      selectOptionP(sender, 1, PSTR(S_TILES_1), configuredTiles() == 1);
      selectOptionP(sender, 2, PSTR(S_TILES_2), configuredTiles() == 2);
      selectOptionP(sender, 4, PSTR(S_TILES_4), configuredTiles() == 4);
    });
  });
  labeledFieldP(sender, "tft_clock", PSTR(S_CLOCK), [&]() {
    sender->selectInput("tft_clock", "tft_clock", [&]() {
      selectOptionP(sender, 0, PSTR(S_HVAC_OFF), configuredClock() == 0);
      if (!pagesEnabled) selectOptionP(sender, 1, PSTR(S_TILE), configuredClock() == 1);
      selectOptionP(sender, 2, PSTR(S_TOP_BAR), configuredClock() == 2);
    });
  });
  labeledFieldP(sender, "tft_connection", PSTR(S_CONN_INDICATOR), [&]() {
    sender->selectInput("tft_connection", "tft_connection", [&]() {
      selectOptionP(sender, 1, PSTR(S_SHOW_CONN_STATUS), connectionIndicatorEnabled());
      selectOptionP(sender, 0, PSTR(S_HIDE), !connectionIndicatorEnabled());
    });
  });
#ifdef SUPLA_HVAC
  labeledFieldP(sender, "tft_thermostat_menu", PSTR(S_HVAC_ROOM_THERMOSTAT " - " S_MENU), [&]() {
    sender->selectInput("tft_thermostat_menu", "tft_thermostat_menu", [&]() {
      selectOptionP(sender, 0, PSTR(S_HIDE), !thermostatMenuEnabled());
      selectOptionP(sender, 1, PSTR(S_SHOW), thermostatMenuEnabled());
    });
  });
#endif
  sender->tag("h3").body(S_TOUCH);
  labeledFieldP(sender, "tft_touch_enabled", PSTR(S_ENABLE_TOUCH), [&]() {
    sender->checkboxInput(nullptr, "tft_touch_enabled", touchEnabled());
  });
  auto touch = sender->tag("fieldset");
  touch.attr("id", "tft_touch_settings").attr("style", "border:0;padding:0;margin:0").close();
  sender->tag("p").body(S_TFT_WIRING);
  labeledFieldP(sender, "tft_touch_inverted", PSTR(S_TOUCH_INVERTED), [&]() {
    sender->selectInput("tft_touch_inverted", "tft_touch_inverted", [&]() {
      selectOptionP(sender, 0, PSTR(S_NO), !(tftConfig.rotation & kTouchInverted));
      selectOptionP(sender, 1, PSTR(S_YES), tftConfig.rotation & kTouchInverted);
    });
  });
  labeledFieldP(sender, "tft_touch_swipe_enabled", PSTR(S_TOUCH_SWIPE), [&]() {
    sender->checkboxInput(nullptr, "tft_touch_swipe_enabled", touchSwipeEnabled());
  });
  sender->tag("input").attr("type", "hidden").attr("id", "tft_touch_swipe_value")
      .attr("name", "tft_touch_swipe").attr("value", touchSwipeEnabled() ? "1" : "0");
  sender->tag("p").body(S_GPIO_FUNCTIONS ": SPI MISO");
  touch.end();
  sender->tag("input").attr("type", "hidden").attr("id", "tft_touch_value")
      .attr("name", "tft_touch").attr("value", touchEnabled() ? "1" : "0");
  sendTouchDiagnostics(sender);
  sender->tag("script").body([&]() {
    sender->send(R"JS((()=>{
const enabled=document.getElementById('tft_touch_enabled'),settings=document.getElementById('tft_touch_settings');
const swipe=document.getElementById('tft_touch_swipe_enabled');
const normal=document.getElementById('tft_brightness')||document.getElementById('oled_brightness'),idle=document.getElementById('tft_idle_brightness'),number=document.getElementById('tft_number_enabled');
const update=()=>{settings.hidden=!enabled.checked;settings.disabled=!enabled.checked;
document.getElementById('tft_touch_value').value=enabled.checked?'1':'0';
document.getElementById('tft_touch_swipe_value').value=swipe.checked?'1':'0';
document.getElementById('tft_number_value').value=number.checked?'1':'0';
if(idle){idle.max=normal.id==='tft_brightness'?Number(normal.value):Math.round(Number(normal.value)*100/255);if(Number(idle.value)>Number(idle.max))idle.value=idle.max}};
enabled.addEventListener('change',update);swipe.addEventListener('change',update);
number.addEventListener('change',update);normal.addEventListener('input',update);update();
})())JS");
  });
  if (pagesEnabled) sender->tag("p").body(S_TFT_LAYOUT_HINT);
  sender->tag("p").body(flashText(sender, PSTR(S_TFT_GPIO_HINT)));
  spi.end();
  sender->tag("script").body([&]() {
    sender->send(R"JS((()=>{const t=document.getElementById('oled_type'),s=document.getElementById('tft_spi');
const c=document.getElementById('st7796_colors');
const u=()=>{s.hidden=t.value!='4'&&t.value!='5'&&t.value!='6';s.disabled=s.hidden;
c.hidden=t.value!='5';c.disabled=c.hidden};t.addEventListener('change',u);u()})())JS");
  });
}

void TftIli9341::sendScreenOrder(Supla::WebSender* sender) {
  const char* kinds[] = {S_TEMPERATURE, S_HUMIDITY, S_PRESSURE, S_DISTANCE, S_ADC_MEASUREMENT,
                         S_VOLTAGE, S_CURRENT, S_POWER, S_HVAC_ROOM_THERMOSTAT, S_FN_RELAY, S_FN_BINARY_SENSOR, S_CLOCK, S_ENERGY, S_CUSTOM, S_TEMP_HUMIDITY, S_ENERGY " (W / kWh / V / A)"};
  sender->tag("h3").body(S_PAGES);
  sender->tag("p").body(S_TFT_PAGES_HINT);
  if (!pagesEnabled)
    sender->tag("p").body(S_TFT_LEGACY_HINT);
  sender->send("<style>#tft_pages_editor .form-field{border-top:0}"
               "#tft_pages_editor .tft-tiles>div+div>.form-field:first-child{"
               "border-top:1px solid #00d150}</style>");
  sender->tag("template").attr("id", "tft_sources").body([&]() {
    sender->send("<div><div><label>" S_SOURCE "</label>");
    sender->selectInput(nullptr, nullptr, [&]() {
      sender->selectOption(-1, S_EMPTY_TILE, true);
      sender->selectOption(int(uint32_t(DisplayKind::Clock) << 16), S_CLOCK, false);
      for (auto element = Supla::Element::begin(); element; element = element->next()) {
        auto channel = element->getChannel();
        if (!channel) continue;
        oledStruct available[4];
        const uint8_t count = DisplayCommon::collectScreens(available, 0, true, 4, channel);
        for (uint8_t i = 0; i < count; ++i) {
          const auto original = available[i].kind;
          const bool combined = original == DisplayKind::Temperature &&
                                channel->getChannelType() == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR;
          for (uint8_t pass = 0; pass < (original == DisplayKind::Voltage ? 3 : combined ? 2 : 1); ++pass) {
            if (pass) available[i].kind = combined ? DisplayKind::TemperatureHumidity :
                                         pass == 1 ? DisplayKind::ImportedEnergy : DisplayKind::ElectricitySummary;
            char option[80];
            snprintf(option, sizeof(option), "#%u - %s", unsigned(available[i].channel->getChannelNumber()), kinds[uint8_t(available[i].kind)]);
            sender->selectOption(int(customSource(available[i])), option, false);
            if (original == DisplayKind::Power &&
                !(available[i].channel->getFlags() & (SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED | SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED))) {
              strlcat(option, " (L1 + L2 + L3)", sizeof(option));
              sender->selectOption(int(customSource(available[i]) | kSecondarySource), option, false);
            }
          }
        }
      }
    });
    sender->send("</div><div><label>" S_NAME "</label>"
                 "<input type=\"text\" maxlength=\"48\"></div>"
                 "<div class='tft-binary-icon' hidden><label>" S_TFT_BINARY_ICON "</label>");
    sender->selectInput(nullptr, nullptr, [&]() {
      sender->selectOption(ContactIcon, S_TFT_BINARY_ICON_CONTACT, true);
      sender->selectOption(DoorIcon, S_TFT_BINARY_ICON_DOOR, false);
      sender->selectOption(WindowIcon, S_TFT_BINARY_ICON_WINDOW, false);
      sender->selectOption(BellIcon, S_TFT_BINARY_ICON_BELL, false);
      sender->selectOption(MailboxIcon, S_TFT_BINARY_ICON_MAILBOX, false);
    });
    sender->send("</div></div>");
  });
  sender->tag("template").attr("id", "tft_page_template").body([&]() {
    sender->send(R"HTML(<div class="button-settings" style="margin:0 -10px;padding:0 10px"><h4></h4>
<div><label>)HTML" S_LAYOUT R"HTML(</label><select class="tft-layout">
<option value="1">)HTML" S_TILES_1 R"HTML(</option><option value="2">)HTML" S_TILES_2 R"HTML(</option><option value="4">)HTML" S_TILES_4 R"HTML(</option><option value="8">)HTML" S_TILES_8 R"HTML(</option></select></div>
<div><label>)HTML" S_VISIBILITY R"HTML(</label><select class="tft-visibility">
<option value="1">)HTML" S_SHOW R"HTML(</option><option value="0">)HTML" S_HIDE R"HTML(</option></select></div><div class="tft-tiles"></div>
<div class="form-field" style="display:flex;gap:6px">
<button type="button" data-action="up" style="flex:1;margin:0">)HTML" S_MOVE_UP R"HTML(</button>
<button type="button" data-action="down" style="flex:1;margin:0">)HTML" S_MOVE_DOWN R"HTML(</button>
<button type="button" data-action="remove" style="flex:1;margin:0">)HTML" S_REMOVE R"HTML(</button></div></div>)HTML");
  });
  auto pages = sender->tag("div");
  pages.attr("id", "tft_pages_editor").close();
  uint8_t sourceIndex = 0;
  for (uint16_t pos = 0; pos < pageBytes;) {
    const uint8_t header = pageData[pos++], mask = pageData[pos++];
    char layout[4];
    snprintf(layout, sizeof(layout), "%u", pageTiles(header));
    auto page = sender->tag("div");
    page.attr("data-layout", layout).attr("data-show", header & 32 ? "0" : "1").close();
    for (uint8_t slot = 0; slot < pageTiles(header); ++slot) {
      if (!(mask & (1U << slot))) continue;
      const uint32_t source = (uint32_t(pageData[pos] & 31) << 16) | pageData[pos + 1] | (uint32_t(pageData[pos + 2]) << 8);
      const uint8_t icon = pageData[pos] >> 5;
      pos += 3;
      char slotText[4], sourceText[12], iconText[4];
      snprintf(slotText, sizeof(slotText), "%u", slot);
      snprintf(sourceText, sizeof(sourceText), "%lu", static_cast<unsigned long>(source));
      snprintf(iconText, sizeof(iconText), "%u", icon);
      sender->tag("span").attr("data-slot", slotText).attr("data-source", sourceText)
          .attr("data-icon", iconText)
          .attr("data-name", screenName(sourceIndex++)).body("");
    }
    page.end();
  }
  pages.end();
  sender->tag("input").attr("type", "hidden").attr("name", "tft_pages").attr("id", "tft_pages_value").attr("disabled", "disabled");
  sender->tag("button").attr("type", "button").attr("id", "tft_page_add").body(S_ADD_PAGE);
  sender->tag("p").attr("id", "tft_pages_count").body("");
  sender->tag("script").body([&]() {
    sender->send(R"JS((()=>{
const root=document.getElementById('tft_pages_editor'),input=document.getElementById('tft_pages_value');
const clone=id=>document.getElementById(id).content.firstElementChild.cloneNode(true);
const addButton=document.getElementById('tft_page_add'),counter=document.getElementById('tft_pages_count');
let dirty=false,fieldId=0;
const pages=()=>[...root.children];
const isBinary=source=>source.value!='-1'&&((Number(source.value)>>>16)&15)===10;
const refresh=()=>{
  let count=0;
  pages().forEach((page,index)=>{
    page.querySelector('h4').textContent=')JS" S_PAGE R"JS( '+(index+1);
    page.style.borderTop=index?'1px solid #00d150':'';
    page.tiles.forEach((tile,slot)=>{
      tile.box.hidden=slot>=+page.layout.value;
      if(!tile.box.hidden&&tile.source.value!='-1')count++;
      tile.name.disabled=tile.source.value=='-1';
      tile.icon.disabled=!isBinary(tile.source);
      tile.icon.parentElement.style.display=tile.icon.disabled?'none':'';
    });
    page.querySelector('[data-action="up"]').disabled=index===0;
    page.querySelector('[data-action="down"]').disabled=index===root.children.length-1;
  });
  addButton.disabled=root.children.length>=32;
  counter.textContent=root.children.length+'/32 )JS" S_PAGES R"JS(, '+count+'/32 )JS" S_TILES R"JS(';
  return count;
};
const add=(layout=1,show=true,saved=[])=>{
  if(root.children.length>=32)return;
  const page=clone('tft_page_template');
  page.layout=page.querySelector('.tft-layout');page.layout.value=layout;
  page.visible=page.querySelector('.tft-visibility');page.visible.value=show?1:0;page.tiles=[];
  for(let slot=0;slot<8;slot++){
    const box=clone('tft_sources'),source=box.querySelector('select'),name=box.querySelector('input');
    const icon=box.querySelector('.tft-binary-icon select');icon.parentElement.hidden=false;
    const old=saved.find(tile=>+tile.slot===slot);
    if(old){
      source.value=old.source;name.value=old.name;icon.value=old.icon;
      if(source.value!==old.source)source.add(new Option(')JS" S_UNAVAILABLE R"JS(',old.source,true,true));
    }
    box.querySelectorAll('label').forEach(label=>label.textContent=')JS" S_TILE R"JS( '+(slot+1)+' - '+label.textContent);
    page.querySelector('.tft-tiles').append(box);page.tiles.push({box,source,name,icon});
  }
  page.querySelectorAll('label').forEach(label=>{
    label.parentElement.className='form-field button-settings-field';
    const control=label.nextElementSibling;control.id='tft_field_'+fieldId++;label.htmlFor=control.id;
  });
  root.append(page);
  return page;
};
const stored=pages();root.replaceChildren();
stored.forEach(page=>add(+page.dataset.layout,page.dataset.show==='1',[...page.children].map(tile=>tile.dataset)));refresh();
addButton.onclick=()=>{const page=add();if(page){dirty=true;refresh();page.layout.focus()}};
root.onchange=()=>{dirty=true;refresh()};
root.oninput=event=>{
  const field=event.target;if(field.matches('input'))field.value=[...field.value].slice(0,24).join('');dirty=true;
};
root.onclick=event=>{
  const button=event.target.closest('button'),page=button&&button.closest('.button-settings');
  if(!page||page.parentElement!==root)return;
  const action=button.dataset.action;
  if(action==='up'&&page.previousElementSibling)root.insertBefore(page,page.previousElementSibling);
  if(action==='down'&&page.nextElementSibling)root.insertBefore(page.nextElementSibling,page);
  if(action==='remove')page.remove();
  dirty=true;refresh();
};
input.form.addEventListener('submit',event=>{
  if(!dirty)return;
  if(refresh()>32){event.preventDefault();alert(')JS" S_TFT_TILE_LIMIT R"JS(');return}
  const bytes=[],names=[],encoder=new TextEncoder();let index=0;
  pages().forEach((page,id)=>{
    const tiles=page.tiles.slice(0,+page.layout.value);
    const mask=tiles.reduce((mask,tile,slot)=>mask|(tile.source.value!='-1'?1<<slot:0),0);
    bytes.push(id|(+page.visible.value?0:32)|({1:0,2:64,4:128,8:192}[+page.layout.value]),mask);
    tiles.forEach(tile=>{
      if(tile.source.value=='-1')return;
      const source=+tile.source.value,icon=isBinary(tile.source)?+tile.icon.value:0;
      bytes.push(((source>>>16)&31)|(icon<<5),source&255,(source>>>8)&255);
      const name=encoder.encode([...tile.name.value].slice(0,24).join(''));
      if(name.length)names.push(index,name.length,...name,0);index++;
    });
  });
  if(names.length)bytes.push(0,names.length&255,names.length>>>8,...names);
  input.value=bytes.map(byte=>byte.toString(16).padStart(2,'0')).join('');input.disabled=false;
});
})())JS");
  });
}

bool TftIli9341::handleConfig(const char* key, const char* value) {
  const bool touchCs = strcmp(key, "tft_touch_cs") == 0;
  const bool touchIrqPin = strcmp(key, "tft_touch_irq") == 0;
  const bool touchEnable = strcmp(key, "tft_touch") == 0;
  const bool touchSwipe = strcmp(key, "tft_touch_swipe") == 0;
  const bool touchInverted = strcmp(key, "tft_touch_inverted") == 0;
  if (touchCs || touchIrqPin || touchEnable || touchSwipe || touchInverted) {
    if (!isSupported(oledConfig.type)) return false;
    char* end = nullptr;
    const long number = strtol(value, &end, 10);
    if (end == value || *end) return false;
    if (touchCs || touchIrqPin) {
      if (number < -1 || number >= GPIO_NUM_MAX) return false;
      return Supla::Html::DeviceParameter::setPinRole(touchCs ? CHANNEL_TOUCH_CS : CHANNEL_TOUCH_IRQ, number);
    }
    if (number != 0 && number != 1) return false;
    if (touchEnable && number) {
      int8_t cs, irq, miso, mosi, sck;
      if (!readTouchPins(cs, irq, miso, mosi, sck)) {
        WebMessage::error(PSTR(S_ERR_INVALID_TFT_GPIO));
        return false;
      }
    }
    const uint8_t previous = tftConfig.rotation;
    if (touchEnable)
      tftConfig.rotation = (tftConfig.rotation & ~kTouchEnabled) | (number ? kTouchEnabled : 0);
    else if (touchInverted)
      tftConfig.rotation = (tftConfig.rotation & ~kTouchInverted) | (number ? kTouchInverted : 0);
    else
      tftConfig.rotation = (tftConfig.rotation & ~kTouchSwipeDisabled) | (number ? 0 : kTouchSwipeDisabled);
    if (previous == tftConfig.rotation) return true;
    if (!saveTftConfig()) {
      tftConfig.rotation = previous;
      return false;
    }
    if (touchEnable || touchInverted) WebMessage::requireRestart();
    return true;
  }
  if (strcmp(key, "tft_pages") == 0) {
    if (!isSupported(oledConfig.type)) return false;
    const size_t length = strlen(value);
    if ((length & 1) || length > 2 * (kMaxPageBytes + kMaxNamesSize + 3)) return false;
    const uint16_t size = length / 2;
    std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[size ? size : 1]);
    if (!data) return false;
    for (uint16_t i = 0; i < size; ++i) {
      uint8_t byte = 0;
      for (uint8_t digit = 0; digit < 2; ++digit) {
        const char c = value[i * 2 + digit];
        const int n = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                      c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (n < 0) return false;
        byte = (byte << 4) | n;
      }
      data[i] = byte;
    }
    const int bytes = validatePages(data.get(), size, 3);
    if (bytes < 0) return false;
    const uint16_t namesSize = bytes < size ? size - bytes - 3 : 0;
    if (pagesEnabled && pageBytes == bytes && screenNamesSize == namesSize &&
        memcmp(pageData, data.get(), bytes) == 0 &&
        (!namesSize || memcmp(screenNames.get(), data.get() + bytes + 3, namesSize) == 0)) return true;
    std::unique_ptr<uint8_t[]> names(namesSize ? new (std::nothrow) uint8_t[namesSize] : nullptr);
    if (namesSize && !names) return false;
    if (namesSize) memcpy(names.get(), data.get() + bytes + 3, namesSize);
    auto cfg = Supla::Storage::ConfigInstance();
    std::unique_ptr<char[]> stored(new (std::nothrow) char[size + 2 + (tftOptions != 0)]);
    if (!cfg || !stored) return false;
    stored[0] = (tftConfig.versionAndLayout & 0xC0) | 3;
    stored[1] = tftConfig.rotation;
    memcpy(stored.get() + 2, data.get(), size);
    if (tftOptions) {
      stored[1] |= kOptionsPresent;
      stored[size + 2] = tftOptions;
    }
    if (!cfg->setBlob("tftConfig", stored.get(), size + 2 + (tftOptions != 0))) return false;
    memcpy(pageData, data.get(), bytes);
    pageBytes = bytes;
    pagesEnabled = true;
    screenNames = std::move(names);
    screenNamesSize = namesSize;
    tftConfig.versionAndLayout = uint8_t(stored[0]);
    ++screenOrderRevision;
    cfg->saveWithDelay(1000);
    return true;
  }
  const bool layout = strcmp(key, "tft_layout") == 0;
  const bool clock = strcmp(key, "tft_clock") == 0;
  const bool connection = strcmp(key, "tft_connection") == 0;
  const bool idleBrightnessField = strcmp(key, "tft_idle_brightness") == 0;
  const bool screenNumberField = strcmp(key, "tft_number") == 0;
#ifdef SUPLA_HVAC
  const bool thermostatMenu = strcmp(key, "tft_thermostat_menu") == 0;
#else
  constexpr bool thermostatMenu = false;
#endif
  if (layout || clock || connection || thermostatMenu || idleBrightnessField || screenNumberField || strcmp(key, "tft_rotation") == 0) {
    if (!isSupported(oledConfig.type))
      return false;
    char* end = nullptr;
    const long number = strtol(value, &end, 10);
    const long maximum = idleBrightnessField ? 100 : connection || thermostatMenu || screenNumberField ? 1 : clock ? 2 : 3;
    if (end == value || *end || (layout ? number != 1 && number != 2 && number != 4 : number < 0 || number > maximum))
      return false;
    const auto previous = tftConfig;
    const uint8_t previousOptions = tftOptions;
    if (idleBrightnessField) {
      int8_t configuredPins[6];
      if (!readTftPins(configuredPins) || configuredPins[5] < 0) return false;
      const uint8_t limit = (oledConfig.brightness * 100U + 127) / 255;
      tftOptions = (tftOptions & 0x80) | (number < limit ? number : limit);
    } else if (screenNumberField)
      tftOptions = (tftOptions & 0x7F) | (number ? 0x80 : 0);
    else if (connection)
      tftConfig.rotation = (tftConfig.rotation & 0x7F) | (number ? 0 : 0x80);
    else if (thermostatMenu)
      tftConfig.rotation = (tftConfig.rotation & 0xFB) | (number ? 0x04 : 0);
    else if (clock)
      tftConfig.versionAndLayout = (tftConfig.versionAndLayout & 0x3F) | (number << 6);
    else if (layout && !pagesEnabled)
      tftConfig.versionAndLayout = (tftConfig.versionAndLayout & 0xC0) | 1 | (number == 1 ? 0x10 : number == 2 ? 0x20 : 0);
    else if (layout)
      return true;
    else
      tftConfig.rotation = (tftConfig.rotation & 0xFC) | number;
    if (memcmp(&previous, &tftConfig, sizeof(previous)) == 0 && previousOptions == tftOptions) return true;
    if (!saveTftConfig()) {
      tftConfig = previous;
      tftOptions = previousOptions;
      return false;
    }
    if (thermostatMenu) ++screenOrderRevision;
    return true;
  }
  return false;
}

void TftIli9341::loadConfig() {
  auto cfg = Supla::Storage::ConfigInstance();
  tftConfig = {};
  tftOptions = 0;
  screenNames.reset();
  screenNamesSize = 0;
  screenOrderCount = 0;
  customSettings = 0;
  extraHiddenScreens = 0;
  groupedScreens = 0;
  pagesEnabled = false;
  pageBytes = 0;
  for (auto& source : customSources) source = kEmptySource;
  if (!cfg) return;
  int size = cfg->getBlobSize("tftConfig");
  if (size < 2 || size > int(sizeof(TftConfigBlob) + kMaxPageBytes + 3 + kMaxNamesSize + 1)) return;
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[size]);
  if (!data || !cfg->getBlob("tftConfig", reinterpret_cast<char*>(data.get()), size)) return;
  uint8_t options = 0;
  if (data[1] & kOptionsPresent) {
    if (size < 3) return;
    options = data[--size];
    if ((options & 0x7F) > 100) return;
    data[1] &= ~kOptionsPresent;
  }
  TftConfigBlob stored;
  memcpy(&stored, data.get(), sizeof(stored));
  const uint8_t version = stored.versionAndLayout & 0x0F;
  if (version == 2 || version == 3) {
    if ((stored.versionAndLayout & 0x30) || (stored.versionAndLayout & 0xC0) == 0xC0) return;
    const int bytes = validatePages(data.get() + 2, size - 2, version);
    if (bytes < 0) return;
    const uint16_t namesSize = bytes + 2 < size ? size - bytes - 5 : 0;
    std::unique_ptr<uint8_t[]> names(namesSize ? new (std::nothrow) uint8_t[namesSize] : nullptr);
    if (namesSize && !names) return;
    if (namesSize) memcpy(names.get(), data.get() + bytes + 5, namesSize);
    memcpy(pageData, data.get() + 2, bytes);
    pageBytes = bytes;
    screenNames = std::move(names);
    screenNamesSize = namesSize;
    tftConfig = stored;
    tftOptions = options;
    pagesEnabled = true;
    return;
  }
  if ((stored.versionAndLayout & 0x0F) != 1 || (stored.versionAndLayout & 0x30) == 0x30 ||
      (stored.versionAndLayout & 0xC0) == 0xC0) return;
  int orderEnd = sizeof(stored);
  for (; orderEnd < size && data[orderEnd] != 254 && data[orderEnd] != 253; ++orderEnd) {}
  if (orderEnd - int(sizeof(stored)) > TFT_MAX_FRAMES + 2) return;
  for (int i = sizeof(stored); i < orderEnd; ++i) {
    if (data[i] >= TFT_MAX_FRAMES + 2) return;
    for (int j = sizeof(stored); j < i; ++j) if (data[i] == data[j]) return;
  }
  uint8_t settings = 0;
  uint32_t extraHidden = 0;
  uint32_t grouped = 0;
  uint16_t namesSize = 0;
  std::unique_ptr<uint8_t[]> names;
  uint32_t slots[4] = {kEmptySource, kEmptySource, kEmptySource, kEmptySource};
  if (orderEnd < size) {
    if (orderEnd + 2 > size) return;
    settings = data[orderEnd + 1];
    const bool legacy = data[orderEnd] == 254;
    if (legacy ? (settings & 0x78) || (settings & 7) > 4 : (settings & ~31) || (settings & 6) == 6) return;
    uint8_t assigned = 0;
    for (int i = orderEnd + 2; i < size; i += 3) {
      if (i + 3 > size) return;
      if (data[i] == 0xA0) {
        namesSize = data[i + 1] | (uint16_t(data[i + 2]) << 8);
        if (legacy || namesSize > kMaxNamesSize || i + 3 + namesSize != size ||
            !validNames(data.get() + i + 3, namesSize)) return;
        if (namesSize) {
          names.reset(new (std::nothrow) uint8_t[namesSize]);
          if (!names) return;
          memcpy(names.get(), data.get() + i + 3, namesSize);
        }
        break;
      }
      if (data[i] == 0x80 || data[i] == 0x81) {
        const uint8_t half = data[i] & 1;
        const uint8_t flag = 32U << half;
        const uint16_t mask = data[i + 1] | (uint16_t(data[i + 2]) << 8);
        if (legacy || (assigned & flag) || !mask) return;
        assigned |= flag;
        grouped |= uint32_t(mask) << (half * 16);
        continue;
      }
      if ((data[i] & 0xC0) == 0xC0) {
        if (legacy || (assigned & 16)) return;
        assigned |= 16;
        extraHidden = (data[i] & 63) | (uint32_t(data[i + 1]) << 6) | (uint32_t(data[i + 2]) << 14);
        continue;
      }
      const uint8_t slot = data[i] >> 5;
      const uint8_t kind = data[i] & 31;
      if (slot >= 4 || (assigned & (1U << slot)) ||
          (kind != 31 && ((kind & 15) > (legacy ? 10 : 14) || (kind & 15) == 11 || (kind & 15) == 13 || kind == 30))) return;
      assigned |= 1U << slot;
      slots[slot] = kind == 31 ? kEmptySource : (uint32_t(kind) << 16) | data[i + 1] | (uint32_t(data[i + 2]) << 8);
    }
    if (legacy) {
      settings = 0;
    }
  }
  screenNames = std::move(names);
  screenNamesSize = namesSize;
  tftConfig = stored;
  tftOptions = options;
  screenOrderCount = orderEnd - sizeof(stored);
  memcpy(screenOrder, data.get() + sizeof(stored), screenOrderCount);
  customSettings = settings;
  extraHiddenScreens = extraHidden;
  groupedScreens = grouped;
  memcpy(customSources, slots, sizeof(slots));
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
    if (channel.type != CHANNEL_BUTTON)
      continue;

    auto function = getButtonFunction(channel.gpio);
    const bool panelButton = function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK;
    if (panelButton) {
      const uint8_t index = function - BUTTON_FUNCTION_PANEL_MINUS;
      if (panelBound[index])
        continue;
    }
    auto button = panelButton ? cm.panelButtons[function - BUTTON_FUNCTION_PANEL_MINUS] : cm.getButtonByChannelNumber(channel.suplaChannelNumber);
    if (!button)
      continue;
    if (panelButton) {
      bindPanelButton(function, button);
      panelBound[function - BUTTON_FUNCTION_PANEL_MINUS] = true;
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
      panelBound[index] = true;
    }
  }
  panelNavigationOnly = !(panelBound[0] && panelBound[1] && panelBound[2]);
#endif
}

void TftIli9341::handlePanelAction(int event, int action, bool touch) {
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

  if (panelNavigationOnly && !touch) {
    panelState = PanelState::Browse;
    panelConfirm = panelError = false;
    if (event != Supla::ON_HOLD && action != DISPLAY_PANEL_OK_LONG)
      changePage(1);
    return;
  }

#ifdef SUPLA_HVAC
  if (panelState == PanelState::Browse) {
    panelHvac = selectedHvac();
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
  if (panelState == PanelState::Browse
#ifdef SUPLA_HVAC
      || panelState == PanelState::Thermostat
#endif
  ) {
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
        rowModes[0] = 255;
        rowModes[1] = 255;
      }
    }
    else if (!off) {
      panelHvac->setButtonTemperatureStep(10);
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
      panelHvac = selectedHvac();
#endif
    return;
  }
  if (panelState == PanelState::Network) {
    if (ok) panelState = PanelState::Menu;
    return;
  }
  if (panelState == PanelState::Menu) {
    if (!ok) {
#ifdef SUPLA_HVAC
      const int itemCount = panelHvac ? 6 : 5;
#else
      const int itemCount = 5;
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
    else if (panelSelection == 3) {
      panelState = PanelState::Network;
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
    else if (panelSelection == 4 && panelHvac) {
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
        rowModes[0] = 255;
        rowModes[1] = 255;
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
  title = S_MENU;
  value = "";
  hint = "OK: " S_SELECT;
  if (panelState == PanelState::Menu) {
    const char* items[] = {S_HVAC_MODE, S_SCREENS, S_CONFIG_MODE, S_NETWORK,
#ifdef SUPLA_HVAC
                           panelHvac ? "Auto / " S_MANUAL : S_EXIT,
#endif
                           S_EXIT};
    value = items[panelSelection];
  }
  else if (panelState == PanelState::ConfirmOff) {
    title = S_TURN_OFF_CONFIRM;
    value = panelConfirm ? S_YES : S_NO;
  }
#ifdef SUPLA_HVAC
  else if (panelState == PanelState::Thermostat) {
    title = S_HVAC_ROOM_THERMOSTAT;
    hint = "OK: ON / OFF";
  }
  else if (panelState == PanelState::Mode) {
    const char* modes[] = {S_HVAC_HEAT, S_HVAC_COOL, S_HVAC_HEAT_COOL, S_HVAC_OFF};
    title = S_HVAC_MODE;
    value = modes[panelMode];
    hint = "OK: " S_SAVE;
  }
  else if (panelState == PanelState::Schedule) {
    title = "Auto / " S_MANUAL;
    value = panelMode ? "Auto" : S_MANUAL;
    hint = "OK: " S_SAVE;
  }
#endif
  if (panelError)
    hint = S_SAVE_FAILED;
}

void TftIli9341::getTempString(double value, char* buf, size_t len) {
  if (value == TEMPERATURE_NOT_AVAILABLE)
    strlcpy(buf, "--.-", len);
  else
    snprintf(buf, len, "%.1f", value);
}


#endif
