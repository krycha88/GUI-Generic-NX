// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_TFT_ILI9341
#ifndef ARDUINO_ARCH_ESP32
#error SUPLA_TFT_ILI9341 requires ESP32
#endif
#include "display_common.h"
#include "tft_touch.h"
#ifdef SUPLA_LUA
#include "../lua/lua_vm.h"
#include <memory>
#endif
#if defined(SUPLA_RELAY) || defined(SUPLA_DIGITAL_IO_EXPANDER)
#define SUPLA_TFT_RELAY_TOUCH
#endif
#ifdef SUPLA_HVAC
#include <supla/control/button.h>
#endif
class Adafruit_SPITFT;

constexpr uint8_t TFT_ILI9341_2_8 = 4;
constexpr uint8_t TFT_ST7796_4_0 = 5;
constexpr uint8_t TFT_ST7789_2_8 = 6;

class TftIli9341 : public Supla::Element, public Supla::ActionHandler {
 public:
  static bool isSupported(uint8_t type) { return type == TFT_ILI9341_2_8 || type == TFT_ST7796_4_0 || type == TFT_ST7789_2_8; }
  void onInit() override;
  void iterateAlways() override;
  void handleAction(int event, int action) override;
  static void sendOption(Supla::WebSender* sender);
  static void sendConfig(Supla::WebSender* sender);
  static void sendScreenOrder(Supla::WebSender* sender);
  static bool handleConfig(const char* key, const char* value);
  static void loadConfig();
  static bool validGpio(ChannelType type, int pin);
  static bool gpioRoleAvailable(ChannelType type, int pin);
  struct TouchEvent {
    uint32_t sequence = 0;
    uint8_t events = 0;
    uint8_t page = 255;
    uint8_t tile = 255;
    uint8_t screen = 255;
    int16_t x = 0;
    int16_t y = 0;
  };
  const TouchEvent& lastTouchEvent() const { return touchEvent; }

 private:
  void bindButtons();
#ifdef SUPLA_HVAC
  Supla::Control::HvacBase* selectedHvac();
#endif
  void handlePanelAction(int event, int action, bool touch = false);
  void getPanelText(const char*& title, const char*& value, const char*& hint) const;
  static void getTempString(double value, char* buf, size_t len);
  void power(bool on);
  void drawRow();
  void collectScreens();
  void preparePage();
  struct TileBounds { int16_t x, y, width, height; };
  TileBounds tileBounds(uint8_t tile, uint8_t tiles) const;
  TileBounds confirmationButtonBounds(uint8_t button) const;
#ifdef SUPLA_HVAC
  struct ThermostatGeometry { int16_t toolbarY, radius, cx, cy; };
  ThermostatGeometry thermostatGeometry(uint8_t tile, bool compact) const;
  static TileBounds thermostatButtonBounds(const ThermostatGeometry& geometry, uint8_t button,
                                           int16_t screenWidth, int16_t screenHeight);
#endif
  uint8_t tileFooterHeight(uint8_t tile) const { return (namedTiles & (1U << tile)) ? 28 : 12; }
  int16_t viewHeight() const;
  uint8_t headerHeight() const;
#ifdef SUPLA_LUA_TFT
  void syncLuaPages();
  uint8_t luaPage() const;
  struct CanvasState {
    NxLua::Canvas data;
    uint32_t revision[12], pressedAt;
    uint16_t colors[128], titleColor;
    NxLua::Gesture gesture;
    bool pressed;
  };
  std::unique_ptr<CanvasState> canvas;
  static TileBounds blockBounds(const NxLua::Block& b, int grid, int width, int height, int top);
  void drawCanvas(bool reset);
  bool canvasTouch(const TftTouch::Update& update, uint32_t now);
  void drawLuaRow(bool rotationChanged);
  void drawLuaBar(const char* time, uint8_t status, uint8_t page, uint8_t total);
  void cardText(const char* text, int16_t left, int16_t centerY, int16_t available, uint8_t band,
                uint16_t color, uint16_t background);
  void drawLuaCard(const NxLua::TftTile& tile);
  void drawLuaWeather(const NxLua::Weather& weather);
#endif
  void drawClockBar();
  uint8_t pageSize(uint8_t frame) const;
  void changePage(int direction);
  void drawPanel();
  void drawScreen(const oledStruct& screen);
  void drawListRow(const oledStruct* screen);
  bool drawValue(const char* value, const char* unit, uint16_t valueColor = 0xFFFF);
  void drawTile(uint8_t mode);
  void drawIcon(const oledStruct& screen, bool active = true, bool stacked = false);
  void drawText(int16_t y, const char* text, const uint8_t* font, int16_t left = 4, int16_t available = -1,
                int16_t stride = 0);
  int16_t textWidth(const char* text, const uint8_t* font);
  void queueRow();
  bool flush();
  void pollTouch();
  static void sendTouchDiagnostics(Supla::WebSender* sender);
  void identifyTouch(TouchEvent& event, const TftTouch::Point& point);
  bool handleTouchTap(const TouchEvent& event);
#ifdef SUPLA_HVAC
  class TouchTemperatureButton : public Supla::Io::Base, public Supla::Control::Button {
   public:
    explicit TouchTemperatureButton(TftIli9341* owner);
    void customPinMode(int, uint8_t, uint8_t) override {}
    int customDigitalRead(int, uint8_t) override { return pressed ? 1 : 0; }
    void handleAction(int event, int action) override;
    bool pressed = false;
   private:
    TftIli9341* owner;
  };
  void repeatTouchTemperature();
  TouchTemperatureButton touchTemperatureButton{this};
  TileBounds touchHoldBounds = {};
  int touchHoldAction = 0;
  bool touchHoldRepeated = false;
#endif
  TftTouch::Reader touchReader;
#ifdef CONFIG_IDF_TARGET_ESP32
  SPIClass touchSpi{HSPI};
#endif
  TftTouch::Calibration touchCalibration;
  TftTouch::Tracker touchTracker;
  TouchEvent touchEvent;
  TftTouch::Point touchStart = {};
#ifdef SUPLA_TFT_RELAY_TOUCH
  TftTouch::Point touchRelayStart = {};
  bool touchRelayMoved = true;
#endif
  TftTouch::RawPoint touchRaw = {};
  TftTouch::Point touchPosition = {};
  uint16_t touchWidth = 0;
  uint16_t touchHeight = 0;
  uint8_t touchRotation = 0;
  uint32_t touchSampleAt = 0;
  uint32_t touchSamples = 0;
  const char* touchLastAction = "NONE";
  bool touchDown = false;
  uint8_t touchTargetClockBar = 0;
#ifdef SUPLA_HVAC
  ThermostatGeometry touchTargetGeometry = {};
  bool touchTargetSingle = false;
  bool touchTargetToolbar = false;
#endif
  uint32_t lastTouchPoll = 0;
  int8_t touchIrq = -1;
  uint8_t touchPage = 255;
  uint8_t touchTile = 255;
  uint8_t touchScreen = 255;
#ifdef SUPLA_LUA_TFT
  uint32_t tapTokens[8] = {};
  uint32_t pressedToken = 0;
#endif
  bool touchReady = false;
  bool touchSharesSpi = false;
  Adafruit_SPITFT* tft = nullptr;
  int8_t pins[6] = {-1, -1, -1, -1, -1, -1};
#ifdef SUPLA_LUA_TFT
  oledStruct screens[TFT_MAX_FRAMES + 2 + NxLua::MaxTftPages] = {};
#else
  oledStruct screens[TFT_MAX_FRAMES + 2] = {};
#endif
  oledStruct customScreens[8] = {};
  enum class PanelState : uint8_t
  {
    Browse,
    ConfirmOff,
    Menu,
    Screens,
    Network,
#ifdef SUPLA_HVAC
    Thermostat,
    Mode,
    Schedule
#endif
  };
  PanelState panelState = PanelState::Browse;
  PanelState touchPanelState = PanelState::Browse;
  bool panelActive = false;
  bool panelNavigationOnly = true;
  bool panelConfirm = false;
  bool panelError = false;
  uint8_t panelSelection = 0;
  uint8_t panelMode = 0;
  uint32_t panelLastInput = 0;
  uint32_t panelLastDraw = 0;
#ifdef SUPLA_HVAC
  Supla::Control::HvacBase* panelHvac = nullptr;
#endif
  uint8_t count = 0;
  uint8_t hiddenScreens = 0;
  uint8_t clockMode = 0;
  uint8_t clockBarHeight = 0;
  uint16_t clockMinute = 0xFFFE;
  uint16_t screenCounter = 0;
  uint8_t connectionState = 255;
  uint8_t orderRevision = 0;
  uint8_t currentFrame = 0;
  uint8_t firstFrame = 0;
  uint8_t preparedPage = 255;
#ifdef SUPLA_LUA_TFT
  uint32_t luaSession = 0;
  uint8_t luaPageCount = 0;
  uint8_t renderedLuaPage = 0;
  char pageTitle[32] = {};
#endif
  uint8_t row = 0;
  uint8_t pendingRow = 0;
  uint16_t width = 120;
  uint16_t height = 80;
  uint8_t scratch[4800] = {};
  uint32_t hashes[8] = {};
  uint32_t valueHashes[8] = {};
#ifdef SUPLA_HVAC
  uint32_t thermostatFooterHash[2] = {};
  uint32_t thermostatLimits[8] = {};
#endif
  uint8_t nativeValues = 0;
  uint8_t namedTiles = 0;
  uint32_t iconKeys[8] = {};
  uint8_t rowModes[8] = {255, 255, 255, 255, 255, 255, 255, 255};
  bool iconValid[8] = {};
  bool valid[8] = {};
  uint16_t listValueLeft = 0;
  uint16_t listValueColor = 0xFFFF;
  uint16_t scanLine = 0;
  bool pending = false;
  bool touchPageRedraw = false;
  bool gridLayout = false;
  bool customStyle = false;
  uint8_t tilesPerPage = 4;
  uint8_t pixelScale = 2;
  bool enabled = true;
  bool idle = false;
  uint8_t backlightLevel = 0;
  uint32_t lastDraw = 0;
  uint32_t lastInput = 0;
  uint32_t lastFrame = 0;
};
#endif
