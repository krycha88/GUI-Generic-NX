// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_OLED
#include "oled.h"
#include "../device/storage.h"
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

OledConfigBlob oledConfig;

namespace {
Supla::Control::Button* gridButton(uint8_t channel) {
#ifdef SUPLA_BUTTON
  if (auto button = cm.getButtonByChannelNumber(channel)) return button;
#endif
#ifdef SUPLA_IO_EXPANDER
  return Supla::IoExpander::getButtonByChannelNumber(channel);
#else
  return nullptr;
#endif
}

uint8_t oledPanelChannel(uint8_t function) {
  for (uint16_t number = 0; number < SUPLA_CHANNELMAXCOUNT; ++number)
    if (gridButton(number) && getButtonFunctionByChannel(number) == function) return number;
  return 255;
}

bool gridChannel(Supla::Channel* channel, bool inputs) {
  if (!inputs) return channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY;
  return channel->getChannelType() == SUPLA_CHANNELTYPE_SENSORNO ||
      (channel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER &&
       gridButton(channel->getChannelNumber()));
}

bool isOledScreenHidden(int screen) {
  return screen >= 0 && screen < OLED_MAX_FRAMES && (oledConfig.hiddenScreens & (1U << screen));
}
}

OLEDDisplay* SuplaOled::display = nullptr;
OLEDDisplayUi* SuplaOled::ui = nullptr;
SuplaOled* SuplaOled::instance = nullptr;
FrameCallback SuplaOled::frames[MAX_FRAMES] = {nullptr};
oledStruct SuplaOled::oled[MAX_FRAMES] = {};
uint8_t SuplaOled::screenChannels[OLED_MAX_FRAMES] = {};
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

void SuplaOled::formatValue(double value, double notAvailable, uint8_t precision, char* buf, size_t len) {
  if (value == notAvailable) {
    strncpy(buf, S_ERROR, len);
    buf[len - 1] = '\0';
    return;
  }

  snprintf_P(buf, len, PSTR("%.*f"), precision, value);
}

void SuplaOled::getTempString(double v, char* buf, size_t len) {
  if (v == TEMPERATURE_NOT_AVAILABLE) {
    snprintf_P(buf, len, PSTR("--.-"));
    return;
  }
  formatValue(v, TEMPERATURE_NOT_AVAILABLE, 1, buf, len);
}

void SuplaOled::getHumidityString(double v, char* buf, size_t len) {
  formatValue(v, HUMIDITY_NOT_AVAILABLE, 1, buf, len);
}

void SuplaOled::getPressureString(double v, char* buf, size_t len) {
  formatValue(v, PRESSURE_NOT_AVAILABLE, 0, buf, len);
}

void SuplaOled::getDistanceString(double v, char* buf, size_t len) {
  formatValue(v, DISTANCE_NOT_AVAILABLE, 2, buf, len);
}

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
  if (state->currentFrame < frameCount && oled[state->currentFrame].gridType) return;
  displayUiSuplaClock(display);
  displayUiSignal(display);
  displayRelay(display, state);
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
  const uint8_t* font = ArialMT_Win1250_Plain_24;
  display->setFont(font);
  int16_t textWidth = display->getStringWidth(full, strlen(full));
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
  const int16_t blockY = y + (height - blockHeight) / 2 + (name[0] ? 5 : 0);

  if (showIcon)
    display->drawXbm(blockX, blockY + (blockHeight - 32) / 2, 32, 32, xbm);

  display->setTextAlignment(TEXT_ALIGN_CENTER);
  display->drawString(blockX + iconSpace + textWidth / 2, blockY + (blockHeight - fontHeight) / 2, full);
  if (name[0] != '\0') {
    display->setFont(ArialMT_Win1250_Plain_10);
    display->drawString(x + width / 2, y + (height >= 64 ? 12 : 4), name);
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

void SuplaOled::displayTemperature(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  auto channel = oled[state->currentFrame].channel;
  if (state->currentFrame >= frameCount)
    return;

  char buf[BUF_SIZE];
  getTempString(channel->getLastTemperature(), buf, sizeof(buf));

  displayUiGeneral(display, state, x, y, buf, "°C", temp_bits);
}

void SuplaOled::displayDoubleHumidity(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  auto channel = oled[state->currentFrame].channel;
  if (state->currentFrame >= frameCount)
    return;

  if (channel && (channel->getChannelType() == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR ||
                  channel->getChannelType() == SUPLA_CHANNELTYPE_HUMIDITYSENSOR)) {
    char buf[BUF_SIZE];
    getHumidityString(channel->getValueDoubleSecond(), buf, sizeof(buf));

    displayUiGeneral(display, state, x, y, buf, "%", humidity_bits);
  }
}

void SuplaOled::displayPressure(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  auto channel = oled[state->currentFrame].channel;
  if (state->currentFrame >= frameCount)
    return;

  if (!channel)
    return;

  char buf[BUF_SIZE];
  getPressureString(channel->getValueDouble(), buf, sizeof(buf));

  displayUiGeneral(display, state, x, y, buf, "hPa", pressure_bits);
}

void SuplaOled::displayDistance(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  auto channel = oled[state->currentFrame].channel;
  if (state->currentFrame >= frameCount)
    return;
  if (channel && channel->getChannelType() == SUPLA_CHANNELTYPE_DISTANCESENSOR) {
    char buf[BUF_SIZE];
    getDistanceString(channel->getValueDouble(), buf, sizeof(buf));
    displayUiGeneral(display, state, x, y, buf, "m", distance_bits);
  }
}

void SuplaOled::displayGeneral(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  auto channel = oled[state->currentFrame].channel;
  if (state->currentFrame >= frameCount)
    return;

  if (channel) {
    if (oled[state->currentFrame].forSecondaryValue) {
      displayUiGeneral(display, state, x, y, channel->getValueDoubleSecond());
    }
    else {
      displayUiGeneral(display, state, x, y, channel->getValueDouble());
    }
  }
}

bool SuplaOled::readElectricityMeterValues(OLEDDisplay* display,
                                           OLEDDisplayUiState* state,
                                           int16_t& x,
                                           int16_t& y,
                                           TSuplaChannelExtendedValue*& extValue,
                                           TElectricityMeter_ExtendedValue_V3*& emValue,
                                           _supla_int_t& flags) {
  auto channel = oled[state->currentFrame].channel;
  if (state->currentFrame >= frameCount) {
    return false;
  }

  if (!channel) {
    displayUiGeneral(display, state, x, y, "Channel error");
    return false;
  }

  extValue = channel->getExtValue();
  if (extValue == nullptr) {
    displayUiGeneral(display, state, x, y, "Ext value error");
    return false;
  }

  emValue = reinterpret_cast<TElectricityMeter_ExtendedValue_V3*>(extValue->value);
  if (emValue == nullptr || emValue->m_count < 1) {
    displayUiGeneral(display, state, x, y, "Data error");
    return false;
  }

  flags = channel->getFlags();
  return true;
}

void SuplaOled::displayEnergyVoltage(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  TSuplaChannelExtendedValue* extValue;
  TElectricityMeter_ExtendedValue_V3* emValue;
  _supla_int_t flags;

  if (!readElectricityMeterValues(display, state, x, y, extValue, emValue, flags)) {
    return;
  }

  char buf[BUF_SIZE];

  if (flags & (SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED | SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED)) {
    double voltage = emValue->m[0].voltage[0] / 100.0;
    snprintf_P(buf, sizeof(buf), PSTR("%.0f"), voltage);
    displayUiGeneral(display, state, x, y, buf, "V");
  }
  else {
    if (oledType == OLED_SSD1306_0_66) {
      double avg = (emValue->m[0].voltage[0] + emValue->m[0].voltage[1] + emValue->m[0].voltage[2]) / 3.0 / 100.0;

      snprintf_P(buf, sizeof(buf), PSTR("%.0f"), avg);
      displayUiGeneral(display, state, x, y, buf, "V");
    }
    else {
      double v1 = emValue->m[0].voltage[0] / 100.0;
      double v2 = emValue->m[0].voltage[1] / 100.0;
      double v3 = emValue->m[0].voltage[2] / 100.0;

      displayUiThreeValues(display, state, x, y, v1, v2, v3, "");
    }
  }
}

void SuplaOled::displayEnergyCurrent(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  TSuplaChannelExtendedValue* extValue;
  TElectricityMeter_ExtendedValue_V3* emValue;
  _supla_int_t flags;

  if (!readElectricityMeterValues(display, state, x, y, extValue, emValue, flags)) {
    return;
  }

  char buf[BUF_SIZE];

  if (flags & (SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED | SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED)) {
    double current = emValue->m[0].current[0] / 1000.0;
    snprintf_P(buf, sizeof(buf), PSTR("%.1f"), current);
    displayUiGeneral(display, state, x, y, buf, "A");
  }
  else {
    if (oledType == OLED_SSD1306_0_66) {
      double sum = (emValue->m[0].current[0] + emValue->m[0].current[1] + emValue->m[0].current[2]) / 1000.0;

      snprintf_P(buf, sizeof(buf), PSTR("%.1f"), sum);
      displayUiGeneral(display, state, x, y, buf, "A");
    }
    else {
      double c1 = emValue->m[0].current[0] / 1000.0;
      double c2 = emValue->m[0].current[1] / 1000.0;
      double c3 = emValue->m[0].current[2] / 1000.0;

      displayUiThreeValues(display, state, x, y, c1, c2, c3, "");
    }
  }
}

void SuplaOled::displayEnergyPowerActive(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  TSuplaChannelExtendedValue* extValue;
  TElectricityMeter_ExtendedValue_V3* emValue;
  _supla_int_t flags;

  if (!readElectricityMeterValues(display, state, x, y, extValue, emValue, flags)) {
    return;
  }

  char buf[BUF_SIZE];

  if (flags & (SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED | SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED)) {
    double power = emValue->m[0].power_active[0] / 100000.0;
    snprintf_P(buf, sizeof(buf), PSTR("%.1f"), power);
    displayUiGeneral(display, state, x, y, buf, "W");
  }
  else {
    if (oledType == OLED_SSD1306_0_66) {
      double sum = (emValue->m[0].power_active[0] + emValue->m[0].power_active[1] + emValue->m[0].power_active[2]) / 100000.0;

      snprintf_P(buf, sizeof(buf), PSTR("%.1f"), sum);
      displayUiGeneral(display, state, x, y, buf, "W");
    }
    else {
      double p1 = emValue->m[0].power_active[0] / 100000.0;
      double p2 = emValue->m[0].power_active[1] / 100000.0;
      double p3 = emValue->m[0].power_active[2] / 100000.0;

      displayUiThreeValues(display, state, x, y, p1, p2, p3, "");
    }
  }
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

  char current[BUF_SIZE];
  char setpoint[BUF_SIZE];

  const int mode = channel->getHvacMode();

  // --- Temperatura zadana ---
  const int16_t setpointValue = mode == SUPLA_HVAC_MODE_COOL ? channel->getHvacSetpointTemperatureCool() : channel->getHvacSetpointTemperatureHeat();

  // --- Temperatura aktualna ---
  double currentValue = TEMPERATURE_NOT_AVAILABLE;
  double auxiliaryValue = TEMPERATURE_NOT_AVAILABLE;
  const int16_t thermometerChannel = hvac->getMainThermometerChannelNo();
  const int16_t auxiliaryChannel = hvac->getAuxThermometerChannelNo();
  const bool showAuxiliary = display->getWidth() >= 128 && display->getHeight() >= 64 && auxiliaryChannel >= 0;

  for (auto element = Supla::Element::begin(); element; element = element->next()) {
    Supla::Channel* sensors[] = {element->getChannel(), element->getSecondaryChannel()};
    for (auto sensor : sensors) {
      if (!sensor)
        continue;
      if (sensor->getChannelNumber() == thermometerChannel)
        currentValue = sensor->getLastTemperature();
      if (showAuxiliary && sensor->getChannelNumber() == auxiliaryChannel)
        auxiliaryValue = sensor->getLastTemperature();
    }
  }

  getTempString(currentValue, current, sizeof(current));

  if (setpointValue == INT16_MIN) {
    strncpy(setpoint, "--.-", sizeof(setpoint));
    setpoint[sizeof(setpoint) - 1] = '\0';
  }
  else {
    snprintf_P(setpoint, sizeof(setpoint), PSTR("%.1f"), setpointValue * 0.01f);
  }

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
  display->drawString(x + width / 2, modeY, channel->getHvacModeCstr());

  // ============================================================
  // SYGNALIZACJA PRACY
  // ============================================================

  if (mode != SUPLA_HVAC_MODE_OFF && channel->getHvacIsOnBool()) {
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
    display->drawString(x + width - 35, modeY, channel->isHvacFlagWeeklySchedule() ? "P" : "M");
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
    char auxiliary[BUF_SIZE];
    char line[32];
    getTempString(auxiliaryValue, auxiliary, sizeof(auxiliary));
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

void SuplaOled::bindThermostatButtons() {
#ifdef SUPLA_BUTTON
  auto bindPanelButton = [&](ButtonFunction function, Supla::Control::Button *button) {
    if (!button)
      return;
    if (function == BUTTON_FUNCTION_PANEL_MINUS || function == BUTTON_FUNCTION_PANEL_PLUS) {
      const int action = function == BUTTON_FUNCTION_PANEL_MINUS ? OLED_PANEL_MINUS : OLED_PANEL_PLUS;
      button->addAction(action, this, Supla::ON_PRESS);
      button->addAction(action, this, Supla::ON_HOLD);
      return;
    }
    if (function == BUTTON_FUNCTION_PANEL_OK) {
      button->addAction(OLED_PANEL_OK_LONG, this, Supla::ON_HOLD);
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
    auto button = gridButton(oledPanelChannel(function));
    if (!button) button = cm.panelButtons[index];
    if (button) {
      button->setButtonType(Supla::Control::Button::ButtonType::MONOSTABLE);
      if (button->getMaxMulticlickValue() < 10)
        button->setMulticlickTime(0);
      button->setHoldTime(function == BUTTON_FUNCTION_PANEL_OK ? 1000 : 500);
      button->repeatOnHoldEvery(function == BUTTON_FUNCTION_PANEL_OK ? 0 : 200);
      bindPanelButton(function, button);
    }
  }
#endif
}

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
  return (frameCount > OLED_MAX_FRAMES) ? OLED_MAX_FRAMES : frameCount;
}

int SuplaOled::getScreenChannel(uint8_t screen) {
  if (screen >= OLED_MAX_FRAMES) return -1;
  if (screenChannels[screen] == 255) return -1;
  if (screenChannels[screen] == 254) return -2;
  if (screenChannels[screen] == 253) return -3;
  return screenChannels[screen];
}

void SuplaOled::displayNetworkInfo(OLEDDisplay* display, OLEDDisplayUiState* state, int16_t x, int16_t y) {
  state->isIndicatorDrawn = false;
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
  const int cellHeight = (display->getHeight() - 12) / rows;
  display->setFont(ArialMT_Win1250_Plain_10);
  display->setTextAlignment(TEXT_ALIGN_LEFT);
  display->setColor(WHITE);
  char text[24];
  snprintf(text, sizeof(text), "%s / %u", inputs ? "IN" : "OUT",
           frame.gridOffset / capacity + 1);
  const char* title = frame.screenIndex < OLED_MAX_FRAMES ? oledConfig.text[frame.screenIndex] : "";
  display->drawString(x, y, title[0] ? title : text);
  uint16_t index = 0;
  for (auto element = Supla::Element::begin(); element; element = element->next()) {
    auto channel = element->getChannel();
    if (!channel || !gridChannel(channel, inputs)) continue;
    const uint16_t number = ++index;
    if (number <= frame.gridOffset || number > frame.gridOffset + capacity) continue;
    const uint8_t cell = number - frame.gridOffset - 1;
    bool active = channel->getValueBool();
    if (inputs && channel->getChannelType() == SUPLA_CHANNELTYPE_ACTIONTRIGGER) {
      const auto buttonState = gridButton(channel->getChannelNumber())->getLastState();
      active = buttonState == Supla::Control::PRESSED || buttonState == Supla::Control::TO_PRESSED;
    }
    const int left = x + (cell % columns) * cellWidth;
    const int top = y + 12 + (cell / columns) * cellHeight;
    display->setColor(WHITE);
    if (active) display->fillRect(left, top, cellWidth - 1, cellHeight - 1);
    else display->drawRect(left, top, cellWidth - 1, cellHeight - 1);
    display->setColor(active ? BLACK : WHITE);
    uint16_t label = number;
#ifdef SUPLA_IO_EXPANDER
    if (!inputs) {
      for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
        const auto pin = Supla::IoExpander::getPinConfig(i);
        if (!pin) break;
        if (pin->function == Supla::IoExpander::PIN_RELAY &&
            pin->suplaChannel == channel->getChannelNumber() && pin->group) {
          label = pin->group;
          break;
        }
      }
    }
#endif
    snprintf(text, sizeof(text), "%u", label);
    display->drawString(left + 1, top - 1, text);
  }
  display->setColor(WHITE);
}

void SuplaOled::collectFrames() {
  frameCount = 0;
  for (uint8_t i = 0; i < MAX_FRAMES; ++i)
    oled[i] = {};
#ifdef SUPLA_HVAC
  uint8_t nrRelay = 0;
#endif
  if ((oledConfig.channelView & OLED_OVERVIEW) != 0) {
    frames[frameCount] = displayNetworkInfo;
    oled[frameCount].gridType = 3;
    oled[frameCount].channelSensor = 253;
    ++frameCount;
    const uint8_t capacity = oledType == OLED_SSD1306_0_66 ? 12 : 32;
    for (uint8_t type = 1; type <= 2; ++type) {
      uint16_t count = 0;
      for (auto element = Supla::Element::begin(); element; element = element->next()) {
        auto channel = element->getChannel();
        if (channel && gridChannel(channel, type == 2)) ++count;
      }
      for (uint16_t offset = 0; offset < count && frameCount < OLED_MAX_FRAMES; offset += capacity) {
        frames[frameCount] = displayChannelGrid;
        oled[frameCount].gridType = type;
        oled[frameCount].gridOffset = offset;
        oled[frameCount].channelSensor = type == 1 ? 255 : 254;
        ++frameCount;
      }
    }
  }

  for (uint8_t pass = 0; pass < 2; ++pass) {
    for (auto element = Supla::Element::begin(); element != nullptr; element = element->next()) {
      if (auto channel = element->getChannel()) {
        // --- tryb z termostatami ---
        if (pass == 0) {
#ifdef SUPLA_HVAC
          if (channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY)
            nrRelay++;

          if (channel->getChannelType() == SUPLA_CHANNELTYPE_HVAC) {
            uint8_t idx = frameCount;
            if (idx >= MAX_FRAMES)
              break;
            frames[idx] = SuplaOled::displayThermostat;
            oled[idx].channelSensor = channel->getChannelNumber();
            oled[idx].channel = channel;
            oled[idx].hvac = cm.getHvacByChannelNumber(channel->getChannelNumber());
            if (!oled[idx].hvac)
              continue;
            oled[idx].nrRelay = nrRelay;
            nrRelay++;
            frameCount++;
          }
#endif
        }
        // --- tryb tylko sensory ---
        else {
          uint8_t idx = frameCount;
          if (idx >= MAX_FRAMES)
            break;
          switch (channel->getChannelType()) {
            case SUPLA_CHANNELTYPE_THERMOMETER:
              frames[idx] = SuplaOled::displayTemperature;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
              break;

            case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR:
              frames[idx] = SuplaOled::displayTemperature;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;

              idx = frameCount;

              if (idx >= MAX_FRAMES)
                break;
              frames[idx] = SuplaOled::displayDoubleHumidity;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
              break;

            case SUPLA_CHANNELTYPE_HUMIDITYSENSOR:
              frames[idx] = SuplaOled::displayDoubleHumidity;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].forSecondaryValue = true;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
              break;

            case SUPLA_CHANNELTYPE_DISTANCESENSOR:
              frames[idx] = SuplaOled::displayDistance;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].forSecondaryValue = false;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
              break;

            case SUPLA_CHANNELTYPE_ELECTRICITY_METER:
              frames[idx] = SuplaOled::displayEnergyVoltage;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;

              idx = frameCount;

              if (idx >= MAX_FRAMES)
                break;
              frames[idx] = SuplaOled::displayEnergyCurrent;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;

              idx = frameCount;

              if (idx >= MAX_FRAMES)
                break;
              frames[idx] = SuplaOled::displayEnergyPowerActive;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
              break;

            case SUPLA_CHANNELTYPE_PRESSURESENSOR:
              frames[idx] = SuplaOled::displayPressure;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
              break;

            case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT:
              frames[idx] = SuplaOled::displayGeneral;
              oled[idx].channelSensor = channel->getChannelNumber();
              oled[idx].channel = channel;
              oled[idx].forSecondaryValue = false;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
              break;

            default:
              break;
          }

          // Secondary channel
          if (auto secondary = element->getSecondaryChannel()) {
            if (secondary->getChannelType() == SUPLA_CHANNELTYPE_PRESSURESENSOR) {
              idx = frameCount;
              if (idx >= MAX_FRAMES)
                break;
              frames[idx] = SuplaOled::displayPressure;
              oled[idx].channelSensor = secondary->getChannelNumber();
              oled[idx].channel = secondary;
              oled[idx].hasName = idx < OLED_MAX_FRAMES;
              frameCount++;
            }
          }
        }
      }
    }
  }

  for (uint8_t i = 0; i < frameCount; ++i) {
    oled[i].screenIndex = i;
    if (i < OLED_MAX_FRAMES)
      screenChannels[i] = oled[i].channelSensor;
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
  HW_I2C i2cBus = I2C_ONE;
  long i2cFrequency = 700000;
#ifdef SUPLA_SECOND_I2C
  if (oledConfig.channelView & OLED_BUS_2) {
    i2cBus = I2C_TWO;
    i2cFrequency = 100000;
  }
#endif

  switch (oledConfig.type) {
    case OLED_SSD1306_0_96:
      display = new SSD1306Wire(0x3c, sda, scl, GEOMETRY_128_64, i2cBus, i2cFrequency);
      oledType = OLED_SSD1306_0_96;
      break;
    case OLED_SH1106_1_3:
      display = new SH1106Wire(0x3c, sda, scl, GEOMETRY_128_64, i2cBus, i2cFrequency);
      oledType = OLED_SH1106_1_3;
      break;
    case OLED_SSD1306_0_66:
      display = new SSD1306Wire(0x3c, sda, scl, GEOMETRY_64_48, i2cBus, i2cFrequency);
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

  screenCount = (frameCount > OLED_MAX_FRAMES) ? OLED_MAX_FRAMES : frameCount;
  uint8_t visibleCount = 0;
  for (uint8_t i = 0; i < frameCount; ++i) {
    if (isOledScreenHidden(oled[i].screenIndex))
      continue;
    frames[visibleCount] = frames[i];
    oled[visibleCount] = oled[i];
    ++visibleCount;
  }
  frameCount = visibleCount;


  bindThermostatButtons();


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

  const uint32_t now = millis();
  if (panelActive && now - panelLastInput >= 15000) {
    ui->getUiState()->frameState = FIXED;
    panelState = PanelState::Browse;
    panelConfirm = false;
    panelError = false;
  }
  if (event == Supla::ON_HOLD && action != OLED_PANEL_OK_LONG && panelState != PanelState::Browse)
    return;
  panelActive = true;
  panelLastInput = now;
  const bool wasDisplayEnabled = isDisplayEnabled();
  enableDisplay(true);
  if (!wasDisplayEnabled) {
    timeLastChangeFrame = now;
    return;
  }

  if (action == OLED_PANEL_OK_LONG) {
    ui->switchToFrame(ui->getUiState()->currentFrame);
    ui->getUiState()->frameState = FIXED;
  }
#ifdef SUPLA_HVAC
  if (panelState == PanelState::Browse) {
    if (!panelHvac) {
      for (uint8_t i = 0; i < frameCount; i++) {
        if (oled[i].hvac) {
          panelHvac = oled[i].hvac;
          break;
        }
      }
    }
  }
#endif
  panelError = false;
  if (action == OLED_PANEL_OK_LONG) {
    panelState = panelState == PanelState::Browse ? PanelState::Menu : PanelState::Browse;
    panelSelection = 1;
    panelConfirm = false;
    panelLastDraw = now - 100;
    if (panelState == PanelState::Browse)
      ui->switchToFrame(0);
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
        const int current = ui->getUiState()->currentFrame;
        ui->switchToFrame((current + frameCount + direction) % frameCount);
      }
      return;
    }
#ifdef SUPLA_HVAC
    for (uint8_t i = 0; i < frameCount; i++) {
      if (oled[i].hvac == panelHvac) {
        ui->switchToFrame(i);
        break;
      }
    }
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
      const int current = ui->getUiState()->currentFrame;
      ui->switchToFrame((current + frameCount + direction) % frameCount);
    }
#ifdef SUPLA_HVAC
    if (ok) {
      if (auto active = getActiveThermostat())
        panelHvac = active;
    }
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
      ui->switchToFrame(0);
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
  const char* title = "Menu";
  const char* value = "";
  const char* hint = "OK: select";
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

namespace Supla {
namespace Html {
OledParameter::OledParameter() : Supla::CustomHtmlElement("/oled", HTML_SECTION_BUTTON_AFTER) {
  initOledConfig();
  loadOLEDConfig();
}

void OledParameter::send(Supla::WebSender* sender) {
  sender->tag("button").attr("type", "button").attr("onclick", "location.href='/oled'").body("OLED");
}

void OledParameter::sendCustom(Supla::WebSender* sender) {
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/oled").close();

  auto general = sender->tag("div");
  general.attr("class", "box").close();
  sender->tag("h3").body("OLED General");

  sender->labeledField("oled_type", "Display type", [&]() {
    sender->selectInput("oled_type", "oled_type", [&]() {
      sender->selectOption(OLED_SSD1306_0_96, "SSD1306 0.96", oledConfig.type == OLED_SSD1306_0_96);
      sender->selectOption(OLED_SH1106_1_3, "SH1106 1.3", oledConfig.type == OLED_SH1106_1_3);
      sender->selectOption(OLED_SSD1306_0_66, "SSD1306 0.66", oledConfig.type == OLED_SSD1306_0_66);
    });
  });

#ifdef SUPLA_SECOND_I2C
  sender->labeledField("oled_i2c_bus", "I2C bus", [&]() {
    sender->selectInput("oled_i2c_bus", "oled_i2c_bus", [&]() {
      sender->selectOption(0, "I2C 1", !(oledConfig.channelView & OLED_BUS_2));
      sender->selectOption(1, "I2C 2", oledConfig.channelView & OLED_BUS_2);
    });
  });
#endif

  const char* buttonKeys[] = {"oled_panel_minus", "oled_panel_plus", "oled_panel_ok"};
  const char* buttonLabels[] = {"OLED Minus", "OLED Plus", "OLED Menu / OK"};
  for (uint8_t role = 0; role < 3; ++role) {
    const uint8_t selected = oledPanelChannel(BUTTON_FUNCTION_PANEL_MINUS + role);
    sender->labeledField(buttonKeys[role], buttonLabels[role], [&]() {
      sender->selectInput(buttonKeys[role], buttonKeys[role], [&]() {
        sender->selectOption(255, "None", selected == 255);
        for (uint16_t number = 0; number < SUPLA_CHANNELMAXCOUNT; ++number) {
          if (!gridButton(number)) continue;
          char label[64];
          snprintf(label, sizeof(label), "Button - Channel #%u", number);
#ifdef SUPLA_BUTTON
          for (uint8_t i = 0; i < config.channelCount; ++i) {
            const auto &channel = config.channels[i];
            if (channel.type == CHANNEL_BUTTON_RESISTOR_LADDER) {
              const uint8_t count = getLadderButtonCount(channel.gpio);
              if (number >= channel.suplaChannelNumber && number < channel.suplaChannelNumber + count)
                snprintf(label, sizeof(label), "GPIO %d / button %u - Channel #%u", channel.gpio,
                         number - channel.suplaChannelNumber + 1, number);
            } else if (channel.suplaChannelNumber == number) {
              snprintf(label, sizeof(label), "GPIO %d - Channel #%u", channel.gpio, number);
            }
          }
#endif
#ifdef SUPLA_IO_EXPANDER
          for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
            const auto pin = Supla::IoExpander::getPinConfig(i);
            if (!pin) break;
            if (pin->function == Supla::IoExpander::PIN_BUTTON && pin->suplaChannel == number)
              snprintf(label, sizeof(label), "Expander %u / P%u - Channel #%u",
                       pin->deviceSlot + 1, pin->pin, number);
          }
#endif
          sender->selectOption(number, label, selected == number);
        }
      });
    });

  }

  sender->labeledField("oled_backlight", "Backlight time (s)", [&]() {
    sender->numberInput("oled_backlight", {0, 65535, oledConfig.backlightTime, 1});
  });
  sender->labeledField("oled_screen_time", "Screen time (s)", [&]() {
    sender->numberInput("oled_screen_time", {0, 65535, oledConfig.screenTime, 1});
  });
  sender->labeledField("oled_brightness", "Brightness", [&]() { sender->numberInput("oled_brightness", {0, 255, oledConfig.brightness, 1}); });
  general.end();

  auto screens = sender->tag("div");
  screens.attr("class", "box").close();
  sender->tag("h3").body("OLED Screens");
  sender->labeledField("oled_channel_view", "Channel view", [&]() {
    sender->selectInput("oled_channel_view", "oled_channel_view", [&]() {
      sender->selectOption(0, "Detailed", (oledConfig.channelView & OLED_OVERVIEW) == 0);
      sender->selectOption(1, "Overview", (oledConfig.channelView & OLED_OVERVIEW) != 0);
    });
  });
  const uint8_t screenCount = SuplaOled::getAvailableScreenCount();
  if (screenCount != 0) {
    for (uint8_t i = 0; i < screenCount; i++) {
      const uint8_t slot = i;
      char name[32];
      snprintf_P(name, sizeof(name), PSTR("oled_text_%u"), slot);
      char label[32];
      snprintf_P(label, sizeof(label), PSTR("Screen %u - Channel #%d"), i + 1, SuplaOled::getScreenChannel(i));
      if (SuplaOled::getScreenChannel(i) < 0)
        snprintf(label, sizeof(label), "Screen %u - %s", i + 1,
                 SuplaOled::getScreenChannel(i) == -3 ? "Network" :
                 (SuplaOled::getScreenChannel(i) == -1 ? "Outputs" : "Inputs"));
      sender->labeledField(name, label, [&]() {
        char text[TEXT_BUF_SIZE] = {};
        strlcpy(text, oledConfig.text[slot], sizeof(text));
        sender->textInput(name, name, text);
        char visibleName[24];
        snprintf(visibleName, sizeof(visibleName), "oled_show_%u", slot);
        sender->selectInput(visibleName, visibleName, [&]() {
          sender->selectOption(1, "Show", !isOledScreenHidden(slot));
          sender->selectOption(0, "Hide", isOledScreenHidden(slot));
        });
      });
    }
  }
  screens.end();
  sender->tag("button").attr("type", "submit").body("Save");
  form.end();
}

bool OledParameter::handleResponse(const char* key, const char* value) {
  const char* panelKeys[] = {"oled_panel_minus", "oled_panel_plus", "oled_panel_ok"};
  for (uint8_t role = 0; role < 3; ++role) {
    if (strcmp(key, panelKeys[role]) != 0) continue;
    char* end = nullptr;
    const long number = strtol(value, &end, 10);
    if (end == value || *end || number < 0 || number > 255 ||
        (number != 255 && (number >= SUPLA_CHANNELMAXCOUNT || !gridButton(number)))) return false;
    return setButtonFunctionByChannel(number, BUTTON_FUNCTION_PANEL_MINUS + role);
  }

#ifdef SUPLA_SECOND_I2C
  if (strcmp(key, "oled_i2c_bus") == 0) {
    if (strcmp(value, "0") != 0 && strcmp(value, "1") != 0) return false;
    const uint8_t group = value[0] == '1' ? 2 : 1;
    if (getChannelGpio(CHANNEL_I2C_SDA, group) == 255 ||
        getChannelGpio(CHANNEL_I2C_SCL, group) == 255) {
      return false;
    }
    oledConfig.channelView = (oledConfig.channelView & ~OLED_BUS_2) |
                            (group == 2 ? OLED_BUS_2 : 0);
    saveOLEDConfig();
    return true;
  }
#endif

  if (strcmp(key, "oled_channel_view") == 0) {
    if (strcmp(value, "0") != 0 && strcmp(value, "1") != 0) return false;
    oledConfig.channelView = (oledConfig.channelView & ~OLED_OVERVIEW) |
                            (value[0] == '1' ? OLED_OVERVIEW : 0);
    saveOLEDConfig();
    return true;
  }

  if (strncmp(key, "oled_show_", 10) == 0) {
    char* end = nullptr;
    const long screen = strtol(key + 10, &end, 10);
    if (end == key + 10 || *end != '\0' || screen < 0 || screen >= OLED_MAX_FRAMES ||
        (strcmp(value, "0") != 0 && strcmp(value, "1") != 0))
      return false;
    const uint8_t mask = 1U << screen;
    const bool hidden = strcmp(value, "0") == 0;
    if (hidden != isOledScreenHidden(screen)) {
      if (hidden)
        oledConfig.hiddenScreens |= mask;
      else
        oledConfig.hiddenScreens &= ~mask;
    }
    saveOLEDConfig();
    return true;
  }
  if (strcmp(key, "oled_type") == 0) {
    const auto type = static_cast<uint8_t>(atoi(value));
    if (oledConfig.type != type) {
      oledConfig.type = type;
      saveOLEDConfig();
    }
    return true;
  }

  if (strcmp(key, "oled_backlight") == 0) {
    const auto backlightTime = static_cast<uint16_t>(atoi(value));
    if (oledConfig.backlightTime != backlightTime) {
      oledConfig.backlightTime = backlightTime;
      saveOLEDConfig();
    }
    return true;
  }

  if (strcmp(key, "oled_screen_time") == 0) {
    const auto screenTime = static_cast<uint16_t>(atoi(value));
    if (oledConfig.screenTime != screenTime) {
      oledConfig.screenTime = screenTime;
      saveOLEDConfig();
    }
    return true;
  }

  if (strcmp(key, "oled_brightness") == 0) {
    const auto brightness = static_cast<uint8_t>(atoi(value));
    if (oledConfig.brightness != brightness) {
      oledConfig.brightness = brightness;
      saveOLEDConfig();
    }
    return true;
  }

  //const auto oled = SuplaOled::getInstance();
  //const uint8_t screenCount = oled ? oled->getScreenCount() : 0;
  for (uint8_t i = 0; i < OLED_MAX_FRAMES; i++) {
    char name[32];
    snprintf_P(name, sizeof(name), PSTR("oled_text_%u"), i);

    if (strcmp(key, name) == 0) {
      char text[TEXT_BUF_SIZE] = {};
      strlcpy(text, value, sizeof(text));
      if (strcmp(oledConfig.text[i], text) != 0) {
        strlcpy(oledConfig.text[i], text, sizeof(oledConfig.text[i]));
        saveOLEDConfig();
      }
      return true;
    }
  }

  return false;
}

void OledParameter::saveOLEDConfig() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  OledConfigBlob blob{};
  blob.type = oledConfig.type;
  blob.brightness = oledConfig.brightness;
  blob.backlightTime = oledConfig.backlightTime;
  blob.screenTime = oledConfig.screenTime;
  blob.hiddenScreens = oledConfig.hiddenScreens;
  blob.channelView = oledConfig.channelView;

  for (uint8_t i = 0; i < OLED_MAX_FRAMES; i++) {
    strlcpy(blob.text[i], oledConfig.text[i], sizeof(blob.text[i]));
  }

  cfg->setBlob(kOledConfigKey, reinterpret_cast<const char*>(&blob), sizeof(blob));

  cfg->saveWithDelay(500);
}

void OledParameter::loadOLEDConfig() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  OledConfigBlob blob{};

  const int storedSize = cfg->getBlobSize(kOledConfigKey);
  if (storedSize != sizeof(blob) ||
      !cfg->getBlob(kOledConfigKey, reinterpret_cast<char*>(&blob), sizeof(blob))) {
    return;
  }

  oledConfig.type = blob.type;
  oledConfig.brightness = blob.brightness;
  oledConfig.backlightTime = blob.backlightTime;
  oledConfig.screenTime = blob.screenTime;
  oledConfig.hiddenScreens = blob.hiddenScreens;
  oledConfig.channelView = blob.channelView & (OLED_OVERVIEW | OLED_BUS_2);

  for (uint8_t i = 0; i < OLED_MAX_FRAMES; i++) {
    strlcpy(oledConfig.text[i], blob.text[i], sizeof(oledConfig.text[i]));

    oledConfig.text[i][TEXT_BUF_SIZE - 1] = '\0';
  }
}

void OledParameter::initOledConfig() {
  oledConfig.hiddenScreens = 0;
  oledConfig.channelView = 0;
  oledConfig.type = OLED_SH1106_1_3;
  oledConfig.brightness = OLED_DEFAULT_BRIGHTNESS;
  oledConfig.backlightTime = OLED_DEFAULT_BACKLIGHT;
  oledConfig.screenTime = OLED_DEFAULT_SCREEN_TIME;

  // wyzerowanie tekstów
  for (int i = 0; i < OLED_MAX_FRAMES; i++) {
    oledConfig.text[i][0] = '\0';
  }
}

}  // namespace Html
}  // namespace Supla
// In ESP8266 Arduino core v2.3.0 missing bsearch: https://github.com/esp8266/Arduino/issues/2314
// Part of GNU C Library
void* gnu_c_bsearch(const void* key, const void* base, size_t nmemb, size_t size, int (*compar)(const void*, const void*)) {
  size_t l, u, idx;
  const void* p;
  int comparison;

  l = 0;
  u = nmemb;
  while (l < u) {
    idx = (l + u) / 2;

    p = (void*)(((const char*)base) + (idx * size));
    comparison = (*compar)(key, p);
    if (comparison < 0)
      u = idx;
    else if (comparison > 0)
      l = idx + 1;
    else
      return (void*)p;
  }

  return NULL;
}

// compare function for bsearch
int charset_table_cmp(const void* p_key, const void* p_item) {
  const uint16_t key = *(uint16_t*)p_key;
  const uint16_t item = (static_cast<uint16_t>(pgm_read_byte(p_item)) << 8) | pgm_read_byte(static_cast<const char*>(p_item) + 1);

  if (key < item)
    return -1;
  else if (key == item)
    return 0;
  else
    return 1;
}

// convert utf-8 character to windows-1250
// if utf-8 char continue with next byte, returns 0, otherwise windows-1250 char
// for unconvertable char returns 0
char utf8win1250(const uint8_t ch) {
  static uint16_t uChar;
  static uint8_t len;
  char* found;

  if ((ch & 0x80) == 0x00) {
    uChar = len = 0;
    return ch;
  }
  else if ((ch & 0xE0) == 0xC0) {
    uChar = ch & 0x1F;
    len = 1;
    return 0;
  }
  else if ((ch & 0xF0) == 0xE0) {
    uChar = ch & 0x0F;
    len = 2;
    return 0;
  }
  else if ((ch & 0xF8) == 0xF0) {
    uChar = ch & 0x07;
    len = 3;
    return 0;
  }
  else if ((ch & 0xC0) == 0x80 && len > 0) {
    uChar = (uChar << 6) | (ch & 0x7F);
    len--;
    if (len > 0)
      return 0;
  }
  else {
    uChar = len = 0;
    return 0;
  }

  found = (char*)gnu_c_bsearch(&uChar, utf8_win1250_table + 1, pgm_read_byte(utf8_win1250_table), 3 * sizeof(char), charset_table_cmp);

  if (found != NULL) {
    uChar = len = 0;
    return static_cast<char>(pgm_read_byte(found + 2));  // return win1250 char at 3rd position;
  }

  return 0;
}

#endif
