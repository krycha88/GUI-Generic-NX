// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_OLED
#include "oled.h"
#include "../language/language.h"
#include "../device/storage.h"
#include "../sensor/i2c_sensor_parameter.h"
#include "../io_expander/io_expander.h"

#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

#include <SSD1306Wire.h>
#include <SH1106Wire.h>

#ifdef SUPLA_THERMOSTAT
#include <supla/control/hvac_base.h>
#include "../control/ThermostatGUI.h"
#endif

#include <supla/actions.h>
#include <supla/network/network.h>
#include <supla/events.h>
#include <supla/control/button.h>

#include <SuplaDevice.h>
#include <supla/log_wrapper.h>
#include <supla/clock/clock.h>
#include <supla/sensor/therm_hygro_press_meter.h>
#include <supla/sensor/distance.h>

#include "../device/device_config.h"
#include "../device/device_utils.h"
#include "../device/channel_manager.h"

extern ChannelManager cm;

#define BUF_SIZE 16
#define S_ERROR  "-1"


OLEDDisplay* SuplaOled::display = nullptr;
OLEDDisplayUi* SuplaOled::ui = nullptr;
SuplaOled* SuplaOled::instance = nullptr;
FrameCallback SuplaOled::frames[MAX_FRAMES] = {nullptr};
oledStruct SuplaOled::oled[MAX_FRAMES] = {};
uint8_t SuplaOled::screenChannels[MAX_FRAMES] = {};
uint8_t SuplaOled::screenSlots[MAX_FRAMES] = {};
uint8_t SuplaOled::frameCount = 0;
uint8_t SuplaOled::oledType = 0;

#if defined(ARDUINO_ARCH_ESP8266) && defined(SUPLA_DIRECT_LINKS)
static bool oledTlsPaused = false;
static bool oledBuffersReleased = false;

void SuplaOled::setTlsPaused(bool paused) {
  oledTlsPaused = paused;
  if (paused && display && display->buffer) {
    display->end();
    oledBuffersReleased = true;
  }
}
#endif

int SuplaOled::getWidthUnit(OLEDDisplay* display, const char* value) {
  int width = display->getStringWidth(value);

  if (strcmp(value, S_ERROR) == 0)
    return (display->getWidth() / 2) + (width / 4);

  return (display->getWidth() / 2) + (width / 2);
}

int SuplaOled::getWidthValue(OLEDDisplay* display, const char* value) {
  int width = display->getStringWidth(value);

  if (strcmp(value, S_ERROR) == 0)
    return (display->getWidth() / 2) - (width / 5);

  return (display->getWidth() / 2) - (width / 2);
}

int SuplaOled::getQuality() {
  if (WiFi.status() != WL_CONNECTED)
    return -1;

  int dBm = WiFi.RSSI();

  if (dBm <= -100)
    return 0;
  if (dBm >= -50)
    return 100;

  return 2 * (dBm + 100);
}

void SuplaOled::displayUiSignal(OLEDDisplay* display) {
  int x = display->getWidth() - 17;
  int y = 0;
  int value = getQuality();

  display->setColor(BLACK);
  display->fillRect(x, y, 46, 16);
  display->setColor(WHITE);
  if (value == -1) {
    display->setFont(ArialMT_Win1250_Plain_10);
    display->drawString(x + 1, y, "x");
  }
  else {
    if (value > 0)
      display->fillRect(x, y + 6, 3, 4);

    if (value >= 25)
      display->fillRect(x + 4, y + 4, 3, 6);

    if (value >= 50)
      display->fillRect(x + 8, y + 2, 3, 8);

    if (value >= 75)
      display->fillRect(x + 12, y, 3, 10);
  }
}

void SuplaOled::msOverlay(OLEDDisplay* display, OLEDDisplayUiState* state) {
  if (state->currentFrame < frameCount && oled[state->currentFrame].gridType) {
    displayUiSignal(display);
    return;
  }
  displayUiSuplaClock(display);
  displayUiSignal(display);
}

void SuplaOled::displayUiSuplaStatus(OLEDDisplay* display) {
  if (!display)
    return;

  int x = 0;
  int y = display->getHeight() / 3;
  display->clear();

  // opcjonalnie możesz wyświetlić signal
  displayUiSignal(display);

  display->setFont(ArialMT_Win1250_Plain_10);
  display->setTextAlignment(TEXT_ALIGN_LEFT);
  display->setColor(WHITE);

  // Pobranie statusu SUPLA
  if (SuplaDevice.prepareLastStateLog()) {
    bool firstElement = true;
    char buf[128];  // bufor na wyświetlany status
    buf[0] = 0;

    while (char* lastState = SuplaDevice.getLastStateLog()) {
      if (!firstElement) {
        strlcat(buf, ", ", sizeof(buf));
      }
      firstElement = false;
      strlcat(buf, lastState, sizeof(buf));
    }

    display->drawStringMaxWidth(x, y, display->getWidth(), buf);
  }

  display->display();
}

void SuplaOled::displayUiSuplaClock(OLEDDisplay* display) {
  if (display->getWidth() > 64) {
    char clockBuff[6];
    auto suplaClock = SuplaDevice.getClock();

    if (suplaClock->isReady()) {
      sprintf_P(clockBuff, PSTR("%02d:%02d"), suplaClock->getHour(), suplaClock->getMin());

      display->setColor(WHITE);
      display->setFont(ArialMT_Plain_10);
      display->setTextAlignment(TEXT_ALIGN_LEFT);

      display->drawString(0, display->getHeight() - 10, clockBuff);
    }
  }
}

void SuplaOled::displayConfigMode(OLEDDisplay* display) {
  if (!display)
    return;

  display->clear();
  display->setFont(ArialMT_Win1250_Plain_10);
  display->setTextAlignment(TEXT_ALIGN_LEFT);
  display->setColor(WHITE);

  // --- Ostatni status SUPLA ---
  char* lastState = nullptr;
  if (SuplaDevice.prepareLastStateLog()) {
    while (char* state = SuplaDevice.getLastStateLog()) {
      lastState = state;  // zachowujemy tylko ostatni element
    }
  }

  // Wyświetlenie statusu na samej górze
  if (lastState) {
    display->drawStringMaxWidth(0, 0, display->getWidth(), lastState);
  }

  // --- AP i IP trochę wyżej od dołu ---
  int fontHeight = 13;                                                 // wysokość czcionki
  int offsetFromBottom = 30;                                           // px od dolnej krawędzi
  int yBottom = display->getHeight() - offsetFromBottom - fontHeight;  // AP

  display->drawString(0, yBottom, WiFi.softAPSSID());
  display->drawString(0, yBottom + fontHeight, "192.168.4.1");  // IP poniżej AP

  display->display();
}

void SuplaOled::displayUiBlank(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  (void)state;
  (void)x;
  (void)y;
  // display->drawXbm(10, 17, supla_logo_width, supla_logo_height, supla_logo_bits);
  display->setTextAlignment(TEXT_ALIGN_LEFT);
  display->setFont(ArialMT_Win1250_Plain_16);
  display->drawString(10, display->getHeight() / 2, F("SUPLA"));
}

void SuplaOled::displayUiGeneral(
    OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y, double value, const char* unit, const uint8_t* xbm) {
  char buf[16];
  snprintf_P(buf, sizeof(buf), PSTR("%.1f"), value);
  displayUiGeneral(display, state, x, y, buf, unit, xbm);
}

void SuplaOled::displayUiGeneral(
    OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y, const char* value, const char* unit, const uint8_t* xbm) {
  display->setColor(WHITE);

  char full[32];

  if (unit && unit[0] != '\0') {
    snprintf_P(full, sizeof(full), xbm == temp_bits ? PSTR("%s%s") : PSTR("%s %s"), value, unit);
  }
  else {
    strncpy(full, value, sizeof(full));
    full[sizeof(full) - 1] = 0;
  }

  const uint8_t frame = state->currentFrame;
  const uint8_t screen = oled[frame].screenIndex;
  const char* name = (screen < OLED_MAX_FRAMES && oled[frame].hasName) ? oledConfig.text[screen] : "";
  const int16_t width = display->getWidth();
  const int16_t height = display->getHeight();
  const bool compact = width <= 64;
  const char* text = compact ? value : full;
  display->setFont(ArialMT_Win1250_Plain_10);
  const int16_t unitHeight = pgm_read_byte(ArialMT_Win1250_Plain_10 + 1);
  const int16_t unitSpace = compact && unit && unit[0] ? display->getStringWidth(unit) + 2 : 0;
  const uint8_t* font = compact ? ArialMT_Win1250_Plain_16 : ArialMT_Win1250_Plain_24;
  display->setFont(font);
  int16_t textWidth = display->getStringWidth(text, strlen(text)) + unitSpace;
  if (compact && textWidth > width - 2) {
    font = ArialMT_Win1250_Plain_10;
    display->setFont(font);
    textWidth = display->getStringWidth(text, strlen(text)) + unitSpace;
  }
  if (xbm != nullptr && width > 64 && textWidth + 36 > width) {
    font = ArialMT_Win1250_Plain_16;
    display->setFont(font);
    textWidth = display->getStringWidth(full, strlen(full));
  }
  const bool showIcon = xbm != nullptr && width > 64 && textWidth + 36 <= width;
  const int16_t iconSpace = showIcon ? 36 : 0;
  const int16_t fontHeight = pgm_read_byte(font + 1);
  const int16_t blockHeight = showIcon && fontHeight < 32 ? 32 : fontHeight;
  const int16_t blockX = x + (width - iconSpace - textWidth) / 2;
  const int16_t blockY = compact ? y + 12 + (height - 24 - blockHeight) / 2
                               : y + (height - blockHeight) / 2 + (name[0] ? 5 : 0);

  if (showIcon)
    display->drawXbm(blockX, blockY + (blockHeight - 32) / 2, 32, 32, xbm);

  if (compact) {
    display->setTextAlignment(TEXT_ALIGN_LEFT);
    display->drawString(blockX, blockY, value);
    if (unitSpace) {
      display->setFont(ArialMT_Win1250_Plain_10);
      display->drawString(blockX + textWidth - unitSpace + 2, blockY + fontHeight - unitHeight, unit);
    }
  }
  else {
    display->setTextAlignment(TEXT_ALIGN_CENTER);
    display->drawString(blockX + iconSpace + textWidth / 2, blockY + (blockHeight - fontHeight) / 2, full);
  }
  if (name[0] != '\0') {
    display->setFont(ArialMT_Win1250_Plain_10);
    if (compact) {
      char label[64];
      strlcpy(label, name, sizeof(label));
      const int16_t availableWidth = width - 19;
      if (display->getStringWidth(name) > availableWidth) {
        for (size_t length = strlen(label); length > 0;) {
          --length;
          if ((static_cast<uint8_t>(label[length]) & 0xC0) == 0x80)
            continue;
          label[length] = '\0';
          if (display->getStringWidth(label) + display->getStringWidth("...") <= availableWidth)
            break;
        }
        strlcat(label, "...", sizeof(label));
      }
      display->setTextAlignment(TEXT_ALIGN_LEFT);
      display->drawString(x, y, label);
    }
    else {
      display->drawString(x + width / 2, y + (height >= 64 ? 12 : 4), name);
    }
  }
}

void SuplaOled::displayUiThreeValues(
    OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y, double value1, double value2, double value3, const char* unit) {
  (void)state;
  display->setColor(WHITE);
  display->setTextAlignment(TEXT_ALIGN_LEFT);

  char buf1[BUF_SIZE], buf2[BUF_SIZE], buf3[BUF_SIZE];
  snprintf_P(buf1, BUF_SIZE, (abs(value1) >= 100) ? PSTR("%.0f") : PSTR("%.1f"), value1);
  snprintf_P(buf2, BUF_SIZE, (abs(value2) >= 100) ? PSTR("%.0f") : PSTR("%.1f"), value2);
  snprintf_P(buf3, BUF_SIZE, (abs(value3) >= 100) ? PSTR("%.0f") : PSTR("%.1f"), value3);

  //   String name = ConfigManager->get(KEY_NAME_SENSOR)->getElement(state->currentFrame);
  //   if (!name.isEmpty()) {
  //     display->setFont(ArialMT_Win1250_Plain_10);
  //     int16_t nameWidth = getWidthValue(display, name);
  //     display->drawString(x + nameWidth, y + display->getHeight() / 2 - 16, name);
  //   }

  display->setFont(ArialMT_Win1250_Plain_16);

  int16_t screenWidth = display->getWidth();
  int16_t value1Width = display->getStringWidth(buf1);
  int16_t value2Width = display->getStringWidth(buf2);
  int16_t value3Width = display->getStringWidth(buf3);

  int16_t totalValuesWidth = value1Width + value2Width + value3Width;
  int16_t remainingSpace = screenWidth - totalValuesWidth;
  int16_t gap = remainingSpace / 4;

  int16_t xOffset = x + (screenWidth - totalValuesWidth - (gap * 2)) / 2;
  int16_t verticalOffset = y + display->getHeight() / 2;

  display->drawString(xOffset, verticalOffset, buf1);
  xOffset += value1Width + gap;
  display->drawString(xOffset, verticalOffset, buf2);
  xOffset += value2Width + gap;
  display->drawString(xOffset, verticalOffset, buf3);

  if (unit && unit[0] != '\0') {
    int16_t unitWidth = display->getStringWidth(unit);
    int16_t unitOffset = screenWidth - unitWidth - 5;
    display->drawString(unitOffset, verticalOffset, unit);
  }
}

void SuplaOled::displayRelay(OLEDDisplay* display, OLEDDisplayUiState* state) {
  (void)state;
  uint8_t relayIndex = 0;
  size_t maxIterations = 8;
  char buf[4];

  display->setFont(ArialMT_Win1250_Plain_10);
  display->setTextAlignment(TEXT_ALIGN_LEFT);

  for (auto element = Supla::Element::begin(); element != nullptr; element = element->next()) {
    if (auto channel = element->getChannel()) {
      if (channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY) {
        bool isOn = channel->getValueBool();

        int posX = relayIndex * 15;

        snprintf_P(buf, sizeof(buf), PSTR("%d"), relayIndex + 1);

        if (isOn) {
          display->setColor(WHITE);
          display->fillRect(posX, 1, 10, 10);

          display->setColor(BLACK);
          display->drawString(posX + 2, 0, buf);
        }
        else {
          display->setColor(WHITE);
          display->drawRect(posX, 1, 10, 10);
          display->drawString(posX + 2, 0, buf);
        }

        relayIndex++;
        if (relayIndex >= maxIterations)
          break;
      }
    }
  }

  display->setColor(WHITE);
}

void SuplaOled::displayDistance(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  if (state->currentFrame >= frameCount)
    return;
  DisplayReading reading;
  DisplayCommon::readScreen(oled[state->currentFrame], reading);
  char value[16];
  if (reading.error)
    strlcpy(value, reading.error, sizeof(value));
  else
    getDistanceString(reading.numbers[0], value, sizeof(value));
  displayUiGeneral(display, state, x, y, value, reading.error ? "" : "m", distance_bits);
}

void SuplaOled::displayTemperature(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  if (state->currentFrame >= frameCount)
    return;
  DisplayReading reading;
  DisplayCommon::readScreen(oled[state->currentFrame], reading);
  char value[BUF_SIZE];
  if (reading.error)
    strlcpy(value, reading.error, sizeof(value));
  else
    getTempString(reading.numbers[0], value, sizeof(value));
  displayUiGeneral(display, state, x, y, value, reading.error ? "" : "\xC2\xB0" "C", temp_bits);
}

void SuplaOled::displayDoubleHumidity(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  if (state->currentFrame >= frameCount)
    return;
  DisplayReading reading;
  DisplayCommon::readScreen(oled[state->currentFrame], reading);
  char value[BUF_SIZE];
  if (reading.error)
    strlcpy(value, reading.error, sizeof(value));
  else
    getHumidityString(reading.numbers[0], value, sizeof(value));
  displayUiGeneral(display, state, x, y, value, reading.error ? "" : "%", humidity_bits);
}

void SuplaOled::displayPressure(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  if (state->currentFrame >= frameCount)
    return;
  DisplayReading reading;
  DisplayCommon::readScreen(oled[state->currentFrame], reading);
  char value[BUF_SIZE];
  if (reading.error)
    strlcpy(value, reading.error, sizeof(value));
  else
    getPressureString(reading.numbers[0], value, sizeof(value));
  displayUiGeneral(display, state, x, y, value, reading.error ? "" : "hPa", pressure_bits);
}

void SuplaOled::displayGeneral(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  if (state->currentFrame >= frameCount)
    return;
  DisplayReading reading;
  DisplayCommon::readScreen(oled[state->currentFrame], reading);
  if (reading.error)
    displayUiGeneral(display, state, x, y, reading.error, "");
  else
    displayUiGeneral(display, state, x, y, reading.numbers[0], reading.unit);
}

bool SuplaOled::readElectricityMeterValues(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y, DisplayReading& reading) {
  if (state->currentFrame >= frameCount)
    return false;
  DisplayCommon::readScreen(oled[state->currentFrame], reading);
  if (reading.error) {
    displayUiGeneral(display, state, x, y, reading.error, "");
    return false;
  }
  return true;
}

void SuplaOled::displayEnergyVoltage(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  DisplayReading reading;
  if (!readElectricityMeterValues(display, state, x, y, reading))
    return;
  if (reading.count == 3 && oledType != OLED_SSD1306_0_66) {
    displayUiThreeValues(display, state, x, y, reading.numbers[0], reading.numbers[1], reading.numbers[2], "");
    return;
  }
  char value[BUF_SIZE];
  snprintf(value, sizeof(value), "%.0f", reading.aggregate);
  displayUiGeneral(display, state, x, y, value, "V");
}

void SuplaOled::displayEnergyCurrent(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  DisplayReading reading;
  if (!readElectricityMeterValues(display, state, x, y, reading))
    return;
  if (reading.count == 3 && oledType != OLED_SSD1306_0_66) {
    displayUiThreeValues(display, state, x, y, reading.numbers[0], reading.numbers[1], reading.numbers[2], "");
    return;
  }
  char value[BUF_SIZE];
  snprintf(value, sizeof(value), "%.1f", reading.aggregate);
  displayUiGeneral(display, state, x, y, value, "A");
}

void SuplaOled::displayEnergyPowerActive(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  DisplayReading reading;
  if (!readElectricityMeterValues(display, state, x, y, reading))
    return;
  if (reading.count == 3 && oledType != OLED_SSD1306_0_66) {
    displayUiThreeValues(display, state, x, y, reading.numbers[0], reading.numbers[1], reading.numbers[2], "");
    return;
  }
  char value[BUF_SIZE];
  snprintf(value, sizeof(value), "%.1f", reading.aggregate);
  displayUiGeneral(display, state, x, y, value, "W");
}

#ifdef SUPLA_HVAC
Supla::Control::HvacBase* SuplaOled::getActiveThermostat() {
  if (!ui || frameCount == 0)
    return nullptr;

  const uint8_t frame = ui->getUiState()->currentFrame;
  if (frame >= frameCount)
    return nullptr;

  return oled[frame].hvac;
}

void SuplaOled::displayThermostat(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  if (state->currentFrame >= frameCount)
    return;
  auto hvac = oled[state->currentFrame].hvac;
  if (!hvac)
    return;

  auto channel = hvac->getChannel();
  if (!channel)
    return;

  DisplayThermostat reading;
  DisplayCommon::readThermostat(hvac, reading);
  char current[16], setpoint[16], auxiliary[16];
  getTempString(reading.current, current, sizeof(current));
  getTempString(reading.setpoint == INT16_MIN ? TEMPERATURE_NOT_AVAILABLE : reading.setpoint * 0.01f, setpoint, sizeof(setpoint));
  getTempString(reading.auxiliary, auxiliary, sizeof(auxiliary));
  const int mode = reading.mode;
  const bool showAuxiliary = display->getWidth() >= 128 && display->getHeight() >= 64 && reading.hasAuxiliary;

  const int16_t width = display->getWidth();
  const int16_t height = display->getHeight();

  // ============================================================
  // NAGŁÓWEK
  // ============================================================

  display->setColor(WHITE);
  display->setTextAlignment(TEXT_ALIGN_CENTER);
  display->setFont(ArialMT_Win1250_Plain_10);

  const int16_t modeY = showAuxiliary ? y : y + 1;
  if (showAuxiliary)
    state->isIndicatorDrawn = false;
  display->drawString(x + width / 2, modeY, reading.modeText);

  // ============================================================
  // SYGNALIZACJA PRACY
  // ============================================================

  if (mode != SUPLA_HVAC_MODE_OFF && reading.active) {
    int16_t tx = x + (width * 3) / 4 + 12;
    if (tx + 10 > x + width)
      tx = x + width - 10;
    const int16_t ty = showAuxiliary ? y + 37 : y + height - 10;

    if (mode == SUPLA_HVAC_MODE_COOL) {
      // ▼ COOL
      display->fillTriangle(tx, ty, tx + 10, ty, tx + 5, ty + 5);
    }
    else {
      // ▲ HEAT
      display->fillTriangle(tx, ty + 5, tx + 10, ty + 5, tx + 5, ty);
    }
  }

  // ============================================================
  // P / M
  // ============================================================

  if (mode != SUPLA_HVAC_MODE_OFF) {
    display->setFont(ArialMT_Win1250_Plain_10);
    display->setTextAlignment(TEXT_ALIGN_LEFT);
    display->drawString(x + width - 35, modeY, reading.weekly ? "P" : "M");
  }

  // ============================================================
  // TEMPERATURY
  // ============================================================

  display->setTextAlignment(TEXT_ALIGN_CENTER);
  display->setFont((width <= 64) ? ArialMT_Win1250_Plain_16 : ArialMT_Win1250_Plain_24);
  const int16_t temperatureHeight = pgm_read_byte(((width <= 64) ? ArialMT_Win1250_Plain_16 : ArialMT_Win1250_Plain_24) + 1);
  const int16_t temperatureY = showAuxiliary ? y + 12 : y + (height - temperatureHeight) / 2;

  display->drawString(x + width / 4, temperatureY, current);

  display->drawString(x + (width * 3) / 4, temperatureY, setpoint);

  // ============================================================
  // SET
  // ============================================================

  display->setFont(ArialMT_Win1250_Plain_10);

  if (showAuxiliary) {
    char line[32];
    display->drawString(x + width / 4, y + 37, "now");
    display->drawString(x + (width * 3) / 4, y + 37, "set");
    snprintf_P(line, sizeof(line),
               PSTR("Aux: %s\xC2\xB0"
                    "C"),
               auxiliary);
    display->setTextAlignment(TEXT_ALIGN_RIGHT);
    display->drawString(x + width - 2, y + 50, line);
  }
  else {
    display->drawString(x + (width * 3) / 4, y + height - 10, "set");
  }
}

#endif

SuplaOled::SuplaOled(int8_t sdaPin, int8_t sclPin) : Supla::Element(), sda(sdaPin), scl(sclPin) {
  instance = this;
  SUPLA_LOG_DEBUG("SuplaOled::onInit START");

  // Reset
  frameCount = 0;
  display = nullptr;
  oledType = 0;
}

uint8_t SuplaOled::getAvailableScreenCount() {
  if (ui && instance)
    return instance->getScreenCount();
  collectFrames();
  return frameCount;
}

uint8_t SuplaOled::getScreenConfigSlot(uint8_t screen) {
  return screen < MAX_FRAMES ? screenSlots[screen] : 255;
}

int SuplaOled::getScreenChannel(uint8_t screen) {
  if (screen >= MAX_FRAMES) return -1;
  if (screenChannels[screen] == 255) return -1;
  if (screenChannels[screen] == 254) return -2;
  if (screenChannels[screen] == 253) return -3;
  return screenChannels[screen];
}

void SuplaOled::displayNetworkInfo(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  state->isIndicatorDrawn = false;
  y += 14;
  display->setColor(WHITE);
  display->setTextAlignment(TEXT_ALIGN_CENTER);
  display->setFont(ArialMT_Win1250_Plain_16);
  display->drawString(x + display->getWidth() / 2, y + 2, "SUPLA");
  display->setFont(ArialMT_Win1250_Plain_10);
  const char* interface = "Offline";
  char address[17] = "No IP";
  for (auto network = Supla::Network::FirstInstance(); network; network = Supla::Network::NextInstance(network)) {
    if (!network->isReady() || !network->getIP()) continue;
    const IPAddress ip(network->getIP());
    snprintf(address, sizeof(address), display->getWidth() > 64 ? "%u.%u.%u.%u" : "%u.%u.\n%u.%u",
             ip[0], ip[1], ip[2], ip[3]);
    interface = network->getIntfType() == Supla::Network::IntfType::Ethernet ? "LAN" : "Wi-Fi";
    break;
  }
  display->drawString(x + display->getWidth() / 2, y + 18, interface);
  display->drawString(x + display->getWidth() / 2, y + 28, address);
}

void SuplaOled::displayChannelGrid(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  state->isIndicatorDrawn = false;
  const auto &frame = oled[state->currentFrame];
  const bool inputs = frame.gridType == 2;
  const uint8_t columns = display->getWidth() >= 128 ? 8 : 4;
  const uint8_t rows = display->getHeight() >= 64 ? 4 : 3;
  const uint8_t capacity = columns * rows;
  const int cellWidth = display->getWidth() / columns;
  const int cellHeight = (display->getHeight() - 16) / rows;
  display->setFont(ArialMT_Win1250_Plain_10);
  display->setTextAlignment(TEXT_ALIGN_LEFT);
  display->setColor(WHITE);
  char text[24];
  snprintf(text, sizeof(text), "%s / %u", inputs ? "IN" : "OUT",
           frame.gridOffset / capacity + 1);
  const char* title = frame.screenIndex < OLED_MAX_FRAMES ? oledConfig.text[frame.screenIndex] : "";
  display->drawString(x, y, title[0] ? title : text);
  auto drawCell = [&](uint16_t label, bool active) {
    if (label <= frame.gridOffset || label > frame.gridOffset + capacity) return;
    const uint8_t cell = label - frame.gridOffset - 1;
    const int left = x + (cell % columns) * cellWidth;
    const int top = y + 16 + (cell / columns) * cellHeight;
    display->setColor(WHITE);
    if (active) display->fillRect(left, top, cellWidth - 1, cellHeight - 1);
    else display->drawRect(left, top, cellWidth - 1, cellHeight - 1);
    display->setColor(active ? BLACK : WHITE);
    snprintf(text, sizeof(text), "%u", label);
    display->drawString(left + 1, top - 1, text);
  };
  uint16_t index = 0;
#ifdef SUPLA_IO_EXPANDER
  if (!inputs) {
    for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
      const auto pin = Supla::IoExpander::getPinConfig(i);
      if (!pin) break;
      if (pin->function != Supla::IoExpander::PIN_RELAY
#ifdef SUPLA_ROLLERSHUTTER
          && pin->function != Supla::IoExpander::PIN_ROLLER_SHUTTER_UP
          && pin->function != Supla::IoExpander::PIN_ROLLER_SHUTTER_DOWN
#endif
          ) continue;
      if (!Supla::Channel::GetByChannelNumber(pin->suplaChannel)) continue;
      const uint16_t label = Supla::IoExpander::outputNumber(*pin);
      if (label > index) index = label;
      const auto output = DeviceIo::resolveIoPin(pin->pin,
          !(pin->flags & Supla::IoExpander::FLAG_INVERTED), pin->deviceSlot);
      drawCell(label, output.isSet() && output.readActive(pin->suplaChannel));
    }
  }
#endif
  for (auto channel = Supla::Channel::Begin(); channel; channel = channel->next()) {
    if (!channel || !gridChannel(channel, inputs)) continue;
    bool expander = false;
    uint16_t label = index + 1;
#ifdef SUPLA_IO_EXPANDER
    uint16_t inputNumber = 0;
    for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
      const auto pin = Supla::IoExpander::getPinConfig(i);
      if (!pin) break;
      if (!inputs && pin->function != Supla::IoExpander::PIN_NONE &&
          pin->suplaChannel == channel->getChannelNumber()) {
        expander = true;
        break;
      }
      if (pin->function == Supla::IoExpander::PIN_BUTTON ||
          pin->function == Supla::IoExpander::PIN_BINARY_SENSOR) {
        ++inputNumber;
        if (inputs && pin->suplaChannel == channel->getChannelNumber()) {
          label = inputNumber;
          break;
        }
      }
    }
#endif
    if (expander) continue;
#ifdef SUPLA_ROLLERSHUTTER
    bool roller = false;
    if (!inputs) {
      for (const auto &entry : cm.rollers) {
        const auto &rs = entry.second;
        if (!rs.ptr || rs.ptr->getChannel() != channel) continue;
        const auto up = DeviceIo::resolveIoPin(rs.relayUpPin, rs.relayUpActiveHigh);
        const auto down = DeviceIo::resolveIoPin(rs.relayDownPin, rs.relayDownActiveHigh);
        drawCell(++index, up.isSet() && up.readActive(channel->getChannelNumber()));
        drawCell(++index, down.isSet() && down.readActive(channel->getChannelNumber()));
        roller = true;
        break;
      }
    }
    if (roller) continue;
#endif
    ++index;
    bool active = channel->getValueBool();
    if (channel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER) {
      const auto buttonState = DisplayCommon::buttonForChannel(channel->getChannelNumber())->getLastState();
      active = buttonState == Supla::Control::PRESSED || buttonState == Supla::Control::TO_PRESSED;
    }
    drawCell(label, active);
  }
  display->setColor(WHITE);
}

void SuplaOled::collectFrames() {
  const uint8_t measurementCount = DisplayCommon::collectScreens(oled);
  frameCount = 0;
  for (uint8_t i = 0; i < MAX_FRAMES; ++i)
    oled[i] = {};
  oled[frameCount].gridType = 3;
  oled[frameCount].channelSensor = 253;
  ++frameCount;
  const uint8_t capacity = oledConfig.type == OLED_SSD1306_0_66 ? 12 : 32;
  for (uint8_t type = 1; type <= 2; ++type) {
    uint16_t count = 0;
    for (auto channel = Supla::Channel::Begin(); channel; channel = channel->next())
      if (gridChannel(channel, type == 2)) ++count;
#ifdef SUPLA_ROLLERSHUTTER
    if (type == 1)
      for (const auto &entry : cm.rollers)
        if (entry.second.ptr) ++count;
#endif
#ifdef SUPLA_IO_EXPANDER
    uint16_t expanderOutputs = 0;
    uint16_t inputNumber = 0;
    for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
      const auto pin = Supla::IoExpander::getPinConfig(i);
      if (!pin) break;
      if (type == 1 && (pin->function == Supla::IoExpander::PIN_RELAY
#ifdef SUPLA_ROLLERSHUTTER
          || pin->function == Supla::IoExpander::PIN_ROLLER_SHUTTER_UP
          || pin->function == Supla::IoExpander::PIN_ROLLER_SHUTTER_DOWN
#endif
          ) && Supla::Channel::GetByChannelNumber(pin->suplaChannel)) {
        const uint16_t label = Supla::IoExpander::outputNumber(*pin);
        if (label > expanderOutputs) expanderOutputs = label;
        if (pin->function == Supla::IoExpander::PIN_RELAY ||
            pin->function == Supla::IoExpander::PIN_ROLLER_SHUTTER_UP) --count;
      }
      if (pin->function == Supla::IoExpander::PIN_BUTTON ||
          pin->function == Supla::IoExpander::PIN_BINARY_SENSOR) {
        ++inputNumber;
        if (type == 2 && inputNumber > count && Supla::Channel::GetByChannelNumber(pin->suplaChannel))
          count = inputNumber;
      }
    }
    count += expanderOutputs;
#endif
    for (uint16_t offset = 0; offset < count && frameCount < OLED_MAX_FRAMES; offset += capacity) {
      oled[frameCount].gridType = type;
      oled[frameCount].gridOffset = offset;
      oled[frameCount].channelSensor = type == 1 ? 255 : 254;
      ++frameCount;
    }
  }

  const uint8_t overviewCount = frameCount;
  frameCount = DisplayCommon::collectScreens(oled, frameCount, false);
  for (uint8_t i = 0; i < overviewCount; ++i) {
    const uint8_t slot = measurementCount + i;
    oled[i].screenIndex = slot < OLED_MAX_FRAMES ? slot : 255;
  }
  for (uint8_t i = 0; i < frameCount; i++) {
    if (oled[i].gridType)
      frames[i] = oled[i].gridType == 3 ? displayNetworkInfo : displayChannelGrid;
    else {
      switch (oled[i].kind) {
        case DisplayKind::Temperature: frames[i] = displayTemperature; break;
        case DisplayKind::Humidity: frames[i] = displayDoubleHumidity; break;
        case DisplayKind::Pressure: frames[i] = displayPressure; break;
        case DisplayKind::Distance: frames[i] = displayDistance; break;
        case DisplayKind::General: frames[i] = displayGeneral; break;
        case DisplayKind::Voltage: frames[i] = displayEnergyVoltage; break;
        case DisplayKind::Current: frames[i] = displayEnergyCurrent; break;
        case DisplayKind::Power: frames[i] = displayEnergyPowerActive; break;
#ifdef SUPLA_HVAC
        case DisplayKind::Thermostat: frames[i] = displayThermostat; break;
#endif
        default: frames[i] = displayUiBlank; break;
      }
    }
    if (i < MAX_FRAMES) {
      screenChannels[i] = oled[i].channelSensor;
      screenSlots[i] = oled[i].screenIndex;
    }
  }
}

void SuplaOled::onInit() {
  if (sda == -1 || scl == -1) {
    SUPLA_LOG_WARNING("SDA/SCL not defined, OLED disabled");
    return;
  }

  SUPLA_LOG_DEBUG("Using SDA pin: %d", sda);
  SUPLA_LOG_DEBUG("Using SCL pin: %d", scl);

  // Wybór magistrali I2C
  const auto location = getI2CSensorLocation(I2C_OLED);
  if (!location.bus) return;
  HW_I2C i2cBus = I2C_ONE;
  long i2cFrequency = 700000;
#ifdef SUPLA_SECOND_I2C
  if (location.bus == 2) {
    i2cBus = I2C_TWO;
    i2cFrequency = 100000;
  }
#endif

  switch (oledConfig.type) {
    case OLED_SSD1306_0_96:
      display = new SSD1306Wire(location.address, sda, scl, GEOMETRY_128_64, i2cBus, i2cFrequency);
      oledType = OLED_SSD1306_0_96;
      break;
    case OLED_SH1106_1_3:
      display = new SH1106Wire(location.address, sda, scl, GEOMETRY_128_64, i2cBus, i2cFrequency);
      oledType = OLED_SH1106_1_3;
      break;
    case OLED_SSD1306_0_66:
      display = new SSD1306Wire(location.address, sda, scl, GEOMETRY_64_48, i2cBus, i2cFrequency);
      oledType = OLED_SSD1306_0_66;
      break;
    default:
      SUPLA_LOG_ERROR("Unsupported OLED type");
      return;
  }

  SUPLA_LOG_INFO("OLED: %s", (oledType == OLED_SH1106_1_3) ? "SH1106 1.3\"" : "SSD1306");

  // Dodanie zegara
  SuplaDevice.addClock(new Supla::Clock);

  // Overlays
  overlays[0] = {msOverlay};

  ui = new OLEDDisplayUi(display);

  ui->setFrames(frames, frameCount);

  // Add overlays
  ui->setOverlays(overlays, overlaysCount);

  collectFrames();

  screenCount = frameCount;
  uint8_t visibleCount = 0;
  for (uint8_t i = 0; i < frameCount; ++i) {
    if (DisplayCommon::isScreenHidden(oled[i].screenIndex))
      continue;
    frames[visibleCount] = frames[i];
    oled[visibleCount] = oled[i];
    ++visibleCount;
  }
  frameCount = visibleCount;


  bindButtons();


  // Brak kanałów → pusty ekran
  if (frameCount == 0) {
    frames[0] = SuplaOled::displayUiBlank;
    frameCount = 1;
  }
  // Animacje
  setupAnimate();

  ui->setTargetFPS(15);
  ui->setFrameAnimation(SLIDE_LEFT);
  ui->setFrames(frames, frameCount);
  ui->setOverlays(overlays, overlaysCount);

  SUPLA_LOG_DEBUG("OLED UI prepared; display buffer initialization deferred");
}

void SuplaOled::initializeDisplay() {
  if (uiInitialized || !ui || !display)
    return;

  ui->init();

  display->setBrightness(oledConfig.brightness);
  timeLastChangeOled = millis();
  timeLastChangeFrame = timeLastChangeOled;
  display->flipScreenVertically();
  display->setFontTableLookupFunction(&utf8win1250);
  uiInitialized = true;

  SUPLA_LOG_DEBUG("SuplaOled::onInit END");
}

void SuplaOled::iterateAlways() {
#if defined(ARDUINO_ARCH_ESP8266) && defined(SUPLA_DIRECT_LINKS)
  if (oledTlsPaused)
    return;
  if (oledBuffersReleased) {
    static uint32_t lastRestoreAttempt = 0;
    const uint32_t now = millis();
    if (static_cast<uint32_t>(now - lastRestoreAttempt) < 1000)
      return;
    lastRestoreAttempt = now;
    if (!display->allocateBuffer()) {
      // allocateBuffer frees the front buffer on back-buffer failure without clearing its pointer.
      display->buffer = nullptr;
      return;
    }
    display->resetDisplay();
    oledBuffersReleased = false;
  }
#endif
  // tryb konfiguracji
  int currentStatus = SuplaDevice.getCurrentStatus();
  if (!uiInitialized) {
    if (currentStatus != STATUS_REGISTERED_AND_READY && currentStatus != STATUS_NETWORK_DISCONNECTED)
      return;

    initializeDisplay();
    if (!uiInitialized)
      return;
  }

  if (currentStatus == STATUS_NETWORK_DISCONNECTED) {
    panelState = PanelState::Browse;
    panelActive = false;
    if (!isDisplayEnabled()) enableDisplay(true);
    displayUiSuplaStatus(display);
    return;
  }

  if (currentStatus == STATUS_CONFIG_MODE) {
    panelState = PanelState::Browse;
    panelConfirm = false;
    panelActive = false;
    displayConfigMode(display);
    return;
  }

  if (panelActive && millis() - panelLastInput >= 15000) {
    ui->getUiState()->frameState = FIXED;
    panelState = PanelState::Browse;
    panelConfirm = false;
    panelActive = false;
    panelError = false;
  }
  if (drawPanel())
    return;

  // odczyt z konfiguracji OLED
  int backlightTime = oledConfig.backlightTime;  // w sekundach
  int screenTime = oledConfig.screenTime;        // w sekundach

  // automatyczne wyłączanie podświetlenia
  if (currentStatus == STATUS_REGISTERED_AND_READY || currentStatus == STATUS_INITIALIZED ||
      currentStatus == STATUS_REGISTER_IN_PROGRESS) {
    const uint32_t now = millis();
    if (panelState == PanelState::Browse && backlightTime != 0 && now - timeLastChangeOled >= static_cast<uint32_t>(backlightTime) * 1000 && this->isDisplayEnabled()) {
      this->enableDisplay(false);
    }

    // automatyczna zmiana ramek
    ui->disableAutoTransition();
    if (panelState == PanelState::Browse && this->isDisplayEnabled() && screenTime > 0 && getFrameCount() > 1 &&
        now - timeLastChangeFrame >= static_cast<uint32_t>(screenTime) * 1000) {
      ui->nextFrame();
      timeLastChangeFrame = now;
    }

    // aktualizacja UI
    ui->update();
  }
  else {
    displayUiSuplaStatus(display);
  }
}

void SuplaOled::setupAnimate() {
  if (getFrameCount() == 1) {
    ui->disableAllIndicators();
    ui->disableAutoTransition();
  }
  else if (getFrameCount() <= 6) {
    ui->setIndicatorPosition(BOTTOM);
    ui->setIndicatorDirection(LEFT_RIGHT);

    // if (ConfigManager->get(KEY_OLED_ANIMATION)->getValueInt() > 0) {
    //   ui->enableAutoTransition();
    //   ui->setTimePerFrame(ConfigManager->get(KEY_OLED_ANIMATION)->getValueInt() * 1000);
    // }
    // else {
    ui->disableAutoTransition();
    ui->setTimePerTransition(250);
    // }
  }
  else {
    ui->disableAllIndicators();
  }
}

void SuplaOled::handlePanelAction(int event, int action) {
  if (!ui || !uiInitialized || SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE)
    return;
  uint8_t frame = ui->getUiState()->currentFrame;
  const bool expired = panelActive && millis() - panelLastInput >= 15000;
  if (!expired && event == Supla::ON_HOLD && action != OLED_PANEL_OK_LONG && panelState != PanelState::Browse)
    return;
  const bool wasDisplayEnabled = isDisplayEnabled();
  enableDisplay(true);
  if (!wasDisplayEnabled) {
    timeLastChangeFrame = millis();
    return;
  }
  updatePanelAction(event, action, frame);
  if (expired || action == OLED_PANEL_OK_LONG)
    ui->getUiState()->frameState = FIXED;
  ui->switchToFrame(frame);
}

bool SuplaOled::drawPanel() {
  if (panelState == PanelState::Browse || panelState == PanelState::Screens)
    return false;
  const uint32_t now = millis();
  if (now - panelLastDraw < 100)
    return true;
  panelLastDraw = now;

  display->clear();
  display->setColor(WHITE);
  display->setFont(ArialMT_Win1250_Plain_10);
  display->setTextAlignment(TEXT_ALIGN_CENTER);
  const int center = display->getWidth() / 2;
  const char* title;
  const char* value;
  const char* hint;
  getPanelText(title, value, hint);
  display->drawString(center, 0, title);
  display->drawRect(0, 14, display->getWidth(), 17);
  const uint16_t valueWidth = display->getStringWidth(value, strlen(value));
  if (valueWidth > display->getWidth() - 4) {
    const uint32_t age = now - panelLastInput;
    const int offset = age < 1000 ? 0 : ((age - 1000) / 40) % (valueWidth + display->getWidth());
    display->setTextAlignment(TEXT_ALIGN_LEFT);
    display->drawString(2 - offset, 16, value);
    display->setTextAlignment(TEXT_ALIGN_CENTER);
  }
  else {
    display->drawString(center, 16, value);
  }
  display->drawString(center, display->getHeight() - 13, hint);
  display->display();
  return true;
}

void SuplaOled::handleAction(int event, int action) {
  if (action >= OLED_PANEL_MINUS && action <= OLED_PANEL_OK_SHORT) {
    handlePanelAction(event, action);
    return;
  }
  if (action == OLED_NEXT_FRAME) {
    if (ui) {
      ui->nextFrame();
      timeLastChangeFrame = millis();
    }
    return;
  }

#ifdef SUPLA_HVAC
  auto hvac = getActiveThermostat();
  if (hvac) {
    switch (action) {
      case Supla::DECREASE_TEMPERATURE:
      case Supla::INCREASE_TEMPERATURE:
      case Supla::TOGGLE:
      case Supla::TOGGLE_MANUAL_WEEKLY_SCHEDULE_MODES:
        hvac->handleAction(0, action);
        break;
      default:
        break;
    }
  }
#endif
}

void SuplaOled::enableDisplay(bool isOn) {
  if (isOn) {
    display->setBrightness(oledConfig.brightness);
    display->displayOn();
    ui->disableAutoTransition();
    timeLastChangeFrame = millis();
  }
  else {
    display->displayOff();
  }

  oledON = isOn;
  timeLastChangeOled = millis();
}



bool SuplaOled::gridChannel(Supla::Channel* channel, bool inputs) {
  if (!inputs) return channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY;
  return channel->getChannelType() == SUPLA_CHANNELTYPE_SENSORNO ||
      (channel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER &&
       DisplayCommon::buttonForChannel(channel->getChannelNumber()));
}

void SuplaOled::bindButtons() {
#ifdef SUPLA_BUTTON
  auto bindPanelButton = [&](ButtonFunction function, Supla::Control::Button *button) {
    if (!button)
      return;
    bool configHold = false;
#ifdef SUPLA_IO_EXPANDER
    configHold = Supla::IoExpander::usesConfigHold(button);
#endif
    if (function == BUTTON_FUNCTION_PANEL_MINUS || function == BUTTON_FUNCTION_PANEL_PLUS) {
      const int action = function == BUTTON_FUNCTION_PANEL_MINUS ? OLED_PANEL_MINUS : OLED_PANEL_PLUS;
      button->addAction(action, this, Supla::ON_PRESS);
      if (!configHold) button->addAction(action, this, Supla::ON_HOLD);
      return;
    }
    if (function == BUTTON_FUNCTION_PANEL_OK) {
      if (!configHold) button->addAction(OLED_PANEL_OK_LONG, this, Supla::ON_HOLD);
      button->addAction(OLED_PANEL_OK_SHORT, this, Supla::CONDITIONAL_ON_RELEASE);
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

void SuplaOled::updatePanelAction(int event, int action, uint8_t& currentFrame) {
  if (SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE)
    return;

  const uint32_t now = millis();
  if (panelActive && now - panelLastInput >= 15000) {
    panelState = PanelState::Browse;
    panelConfirm = false;
    panelError = false;
  }
  if (event == Supla::ON_HOLD && action != OLED_PANEL_OK_LONG && panelState != PanelState::Browse)
    return;
  panelActive = true;
  panelLastInput = now;

#ifdef SUPLA_HVAC
  if (panelState == PanelState::Browse) {
    panelHvac = currentFrame < frameCount ? oled[currentFrame].hvac : nullptr;
  }
#endif
  panelError = false;
  if (action == OLED_PANEL_OK_LONG) {
    panelState = panelState == PanelState::Browse ? PanelState::Menu : PanelState::Browse;
    panelSelection = 1;
    panelConfirm = false;
    panelLastDraw = now - 100;
    if (panelState == PanelState::Browse)
      currentFrame = 0;
    return;
  }

  const bool ok = action == OLED_PANEL_OK_SHORT;
  const int direction = action == OLED_PANEL_MINUS ? -1 : 1;
  if (panelState == PanelState::Browse) {
#ifdef SUPLA_HVAC
    if (!panelHvac)
#endif
    {
      if (!ok && event != Supla::ON_HOLD && frameCount > 0) {
        const int current = currentFrame;
        currentFrame = (current + frameCount + direction) % frameCount;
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
    else if (frameCount > 0) {
      const int current = currentFrame;
      currentFrame = (current + frameCount + direction) % frameCount;
    }
#ifdef SUPLA_HVAC
    if (ok)
      panelHvac = currentFrame < frameCount ? oled[currentFrame].hvac : nullptr;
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

void SuplaOled::getPanelText(const char*& title, const char*& value, const char*& hint) const {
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
    hint = S_SAVE_FAILED;
}

void SuplaOled::formatValue(double value, double unavailable, uint8_t precision, char* buf, size_t len) {
  if (value == unavailable)
    strlcpy(buf, "-1", len);
  else
    snprintf(buf, len, "%.*f", precision, value);
}

void SuplaOled::getHumidityString(double value, char* buf, size_t len) {
  formatValue(value, HUMIDITY_NOT_AVAILABLE, 1, buf, len);
}

void SuplaOled::getPressureString(double value, char* buf, size_t len) {
  formatValue(value, PRESSURE_NOT_AVAILABLE, 0, buf, len);
}

void SuplaOled::getDistanceString(double value, char* buf, size_t len) {
  formatValue(value, DISTANCE_NOT_AVAILABLE, 2, buf, len);
}

void SuplaOled::getTempString(double value, char* buf, size_t len) {
  if (value == TEMPERATURE_NOT_AVAILABLE)
    strlcpy(buf, "--.-", len);
  else
    snprintf(buf, len, "%.1f", value);
}


#endif
