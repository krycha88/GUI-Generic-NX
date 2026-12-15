// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_types.h"

#ifdef SUPLA_DISPLAY
#include <supla/channel.h>
#include <supla/element.h>
#include <supla/network/web_sender.h>
#include <supla/action_handler.h>
#include "../network/custom_html_element.h"
#ifdef SUPLA_HVAC
#include <supla/control/hvac_base.h>
#endif

enum class DisplayKind : uint8_t { Temperature, Humidity, Pressure, Distance, General, Voltage, Current, Power, Thermostat
#ifdef SUPLA_TFT_ILI9341
  , Relay, Binary, Clock, ImportedEnergy, Custom, TemperatureHumidity, ElectricitySummary
#endif
};

#define OLED_MAX_FRAMES 8
#define TEXT_BUF_SIZE   32

#define OLED_DEFAULT_BRIGHTNESS  100
#define OLED_DEFAULT_BACKLIGHT   60  // w sekundach
#define OLED_DEFAULT_SCREEN_TIME 10  // w sekundach

#define MAX_FRAMES 10
#ifdef SUPLA_TFT_ILI9341
#define TFT_MAX_FRAMES 32
#endif

enum customActions
{
  DISPLAY_TURN_ON = 99,
  DISPLAY_NEXT_FRAME,
  DISPLAY_PANEL_MINUS = 1000,
  DISPLAY_PANEL_PLUS,
  DISPLAY_PANEL_OK_LONG,
  DISPLAY_PANEL_OK_SHORT,
  OLED_TURN_ON = DISPLAY_TURN_ON,
  OLED_NEXT_FRAME = DISPLAY_NEXT_FRAME,
  OLED_PANEL_MINUS = DISPLAY_PANEL_MINUS,
  OLED_PANEL_PLUS = DISPLAY_PANEL_PLUS,
  OLED_PANEL_OK_LONG = DISPLAY_PANEL_OK_LONG,
  OLED_PANEL_OK_SHORT = DISPLAY_PANEL_OK_SHORT
};

enum _OLED
{
  OLED_SSD1306_0_96 = 1,
  OLED_SH1106_1_3,
  OLED_SSD1306_0_66
};

constexpr uint8_t OLED_OVERVIEW = 0x01;
constexpr uint8_t OLED_BUS_2 = 0x02;
#ifdef SUPLA_TFT_ILI9341
constexpr uint8_t ST7796_INVERT_COLORS = 0x04;
#endif
constexpr size_t OLED_TEXT_SIZE = 32;

namespace {
constexpr char kOledConfigKey[] = "oledConfig";
}

struct __attribute__((packed)) OledConfigBlob {
  uint8_t type;
  uint8_t brightness;
  uint16_t backlightTime;
  uint16_t screenTime;
  char text[OLED_MAX_FRAMES][OLED_TEXT_SIZE];
  uint8_t hiddenScreens;
  uint8_t channelView;
};
static_assert(sizeof(OledConfigBlob) == 264, "Unexpected OledConfigBlob size");

struct oledStruct {
  DisplayKind kind = DisplayKind::General;
#ifdef SUPLA_TFT_ILI9341
  uint8_t binaryIcon = 0;
#endif
  Supla::Channel* channel;
#ifdef SUPLA_HVAC
  Supla::Control::HvacBase* hvac = nullptr;
#endif
  uint8_t channelSensor;
  bool forSecondaryValue = false;
  uint8_t nrRelay = 0;
  bool hasName = false;
  uint8_t screenIndex = 0;
#ifdef SUPLA_OLED
  uint8_t gridType = 0;
  uint8_t gridOffset = 0;
#endif
};

extern OledConfigBlob oledConfig;

struct DisplayReading {
  double numbers[3] = {};
  char unit[SUPLA_GENERAL_PURPOSE_UNIT_SIZE] = {};
  double aggregate = 0;
  uint8_t count = 1;
  bool available = false;
  const char* error = nullptr;
};
#ifdef SUPLA_HVAC
struct DisplayThermostat {
  double current;
  double auxiliary;
  int16_t setpoint;
  int mode;
  const char* modeText;
  bool active;
  bool weekly;
  bool hasAuxiliary;
};
#endif
namespace Supla { namespace Control { class Button; } }
namespace DisplayCommon {
Supla::Control::Button* buttonForChannel(uint8_t channel);
uint8_t panelButtonChannel(uint8_t function);
uint8_t collectScreens(oledStruct* screens, uint8_t first = 0, bool includeStates = true, uint8_t capacity = MAX_FRAMES,
                       Supla::Channel* onlyChannel = nullptr);
bool isScreenHidden(int screen);
void readScreen(const oledStruct& screen, DisplayReading& reading);
#ifdef SUPLA_HVAC
void readThermostat(Supla::Control::HvacBase* hvac, DisplayThermostat& reading);
#endif
}
extern const uint8_t ArialMT_Win1250_Plain_10[] PROGMEM;
extern const uint8_t ArialMT_Win1250_Plain_16[] PROGMEM;
extern const uint8_t ArialMT_Win1250_Plain_24[] PROGMEM;
char utf8win1250(uint8_t ch);

namespace Supla {
namespace Html {
class OledParameter : public Supla::CustomHtmlElement, public Supla::Element {
 public:
  OledParameter();

  void send(Supla::WebSender* sender) override;
  void sendCustom(Supla::WebSender* sender) override;
  bool handleResponse(const char* key, const char* value) override;
  void loadOLEDConfig();
  void saveOLEDConfig();
  void initOledConfig();

 private:
  bool storeOLEDConfig();
};
}  // namespace Html
}  // namespace Supla

#endif
