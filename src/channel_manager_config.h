#pragma once
#include <map>
#include <Wire.h>
#include <SuplaDevice.h>

#include <Wire.h>
#include <SuplaDevice.h>

#ifdef SUPLA_RELAY
#include <supla/control/relay.h>
#include <supla/control/pin_status_led.h>
#endif

#ifdef SUPLA_BUTTON
#include <supla/control/button.h>
#include <supla/control/action_trigger.h>
#endif

#ifdef SUPLA_ROLLERSHUTTER
#include <supla/control/roller_shutter.h>
#endif

#ifdef SUPLA_RGBW
#include <supla/control/group_button_control_rgbw.h>
#include <supla/control/rgbw_base.h>
#include <supla/control/rgb_leds.h>
#include <supla/control/rgbw_leds.h>
#include <supla/control/dimmer_leds.h>
#endif

#ifdef SUPLA_DS18B20
#include <supla/sensor/multi_ds_handler.h>
#endif

#ifdef SUPLA_DHT22
#include <supla/sensor/DHT.h>
#endif

#ifdef SUPLA_BME280
#include <supla/sensor/BME280.h>
#endif

#ifdef SUPLA_BMP280
#include <supla/sensor/BMP280.h>
#endif

#ifdef SUPLA_BMP180
#include <supla/sensor/BMP180.h>
#endif

#include <supla/device/status_led.h>
#ifdef SUPLA_PZEM
#include <supla/sensor/PzemV3.h>
#endif

// ======================================================================
//   RELAY ENTRY
// ======================================================================

#ifdef SUPLA_RELAY
struct RelayEntry {
  uint8_t index;
  Supla::Control::Relay *ptr;

  int relayGpio = -1;
  int ledGpio = -1;
  bool ledInverted = false;
};
#endif

// ======================================================================
//   LED / RGBW ENTRY
// ======================================================================

#ifdef SUPLA_RGBW
struct LedEntry {
  uint8_t index;

  int r = -1;
  int g = -1;
  int b = -1;
  int w = -1;
  int dim = -1;

  int suplaChannel = -1;

  Supla::Control::RGBWBase *ptr = nullptr;
  Supla::Control::RGBWBase::ButtonControlType ctrlType;
};
#endif

// ======================================================================
//   BUTTON ENTRY
// ======================================================================

#ifdef SUPLA_BUTTON
struct ButtonEntry {
  uint8_t index;
  Supla::Control::Button *btn;
  Supla::Control::ActionTrigger *at;
};
#endif

// ======================================================================
//   ROLLER SHUTTER ENTRY
// ======================================================================

#ifdef SUPLA_ROLLERSHUTTER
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
#endif



// ======================================================================
//   PZEM ENTRY
// ======================================================================

#ifdef SUPLA_PZEM
struct PzemEntry {
  int rx = -1;
  int tx = -1;
  uint8_t addr = 0xF8;
  int suplaChannel = -1;
};
#endif