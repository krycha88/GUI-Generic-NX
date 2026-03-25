#pragma once
#include <map>
#include <Wire.h>
#include <SuplaDevice.h>
#include <supla/control/relay.h>
#include <supla/control/button.h>
#include <supla/control/action_trigger.h>
#include <supla/control/pin_status_led.h>
#include <supla/control/roller_shutter.h>
#include <supla/control/group_button_control_rgbw.h>
#include <supla/control/rgbw_base.h>
#include <supla/control/rgb_leds.h>
#include <supla/control/rgbw_leds.h>
#include <supla/control/dimmer_leds.h>
#include <supla/sensor/multi_ds_handler.h>
#include <supla/sensor/dht.h>
#include <supla/sensor/bme280.h>
#include <supla/sensor/bmp280.h>
#include <supla/sensor/bmp180.h>
#include <supla/device/status_led.h>
#ifdef SUPLA_PZEM
#include <supla/sensor/PzemV3.h>
#endif

struct RelayEntry {
  uint8_t index;
  Supla::Control::Relay *ptr;

  int relayGpio = -1;
  int ledGpio = -1;
  bool ledInverted = false;
};

struct LedEntry {
  uint8_t index;
  int r = -1, g = -1, b = -1, w = -1, dim = -1;
  int suplaChannel = -1;
  Supla::Control::RGBWBase *ptr = nullptr;
  Supla::Control::RGBWBase::ButtonControlType ctrlType;
};

struct ButtonEntry {
  uint8_t index;
  Supla::Control::Button *btn;
  Supla::Control::ActionTrigger *at;
};

struct RollerShutterEntry {
  uint8_t index;

  uint8_t relayUpPin = 0xFF;
  uint8_t relayDownPin = 0xFF;

  int buttonUpPin = -1;
  int buttonDownPin = -1;
  int suplaChannel = -1;
  int suplaChannelUpAT = -1;
  int suplaChannelDownAT = -1;
};

#ifdef SUPLA_PZEM
struct PzemEntry {
  int rx = -1;
  int tx = -1;
  uint8_t addr = 0xF8;
  int suplaChannel = -1;
};
#endif