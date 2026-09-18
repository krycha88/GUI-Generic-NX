#pragma once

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

#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
#include <supla/control/group_button_control_rgbw.h>
#include <supla/control/lighting_pwm_base.h>
#endif

#ifdef SUPLA_RGBW
#include <supla/control/rgb_leds.h>
#include <supla/control/rgbw_leds.h>
#include <supla/control/dimmer_leds.h>
#endif

#ifdef SUPLA_CCT
#include <supla/control/lighting_pwm_leds.h>
#endif

#ifdef SUPLA_DS18B20
#include <supla/sensor/multi_ds_handler.h>
#endif

#ifdef SUPLA_HVAC
#include <supla/control/hvac_base.h>
#include <supla/control/internal_pin_output.h>
#endif

#ifdef SUPLA_DHT22
#include <supla/sensor/DHT.h>
#endif

#ifdef SUPLA_BME280
#include <supla/sensor/BME280.h>
#endif

#ifdef SUPLA_BH1750
#include <supla/sensor/bh1750.h>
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

#ifdef SUPLA_HLW8012
#include "src/sensor/HLW_8012.h"
#endif

#ifdef SUPLA_CSE7766
#include "src/sensor/CSE_7766.h"
#endif

#ifdef SUPLA_LIMIT_SWITCH
#include "supla/sensor/binary.h"
#endif

#include "../network/esp_web_server_auth.h"

// ======================================================================
//   RELAY ENTRY
// ======================================================================

#ifdef SUPLA_RELAY
struct RelayEntry {
  Supla::Control::Relay *ptr;
  int8_t relayGpio = -1;
  int8_t ledGpio = -1;
  bool activeLow = false;
  bool ledInverted = false;
  uint8_t index;
};
#endif

// ======================================================================
//   LED / RGBW ENTRY
// ======================================================================

#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
struct LedEntry {
  uint8_t index;

  int8_t r = -1;
  int8_t g = -1;
  int8_t b = -1;
  int8_t w = -1;
  int8_t dim = -1;
#ifdef SUPLA_CCT
  int8_t warm = -1;
  int8_t cold = -1;
#endif

  int8_t suplaChannel = -1;

  Supla::Control::LightingPwmBase *ptr = nullptr;
  Supla::Control::LightingPwmBase::ButtonControlType ctrlType;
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
  bool dedicated;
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

  int8_t buttonUpPin = -1;
  int8_t buttonDownPin = -1;

  int8_t suplaChannel = -1;
  int8_t suplaChannelUpAT = -1;
  int8_t suplaChannelDownAT = -1;
};
#endif

// ======================================================================
//   PZEM ENTRY
// ======================================================================

#ifdef SUPLA_PZEM
struct PzemEntry {
  int8_t rx = -1;
  int8_t tx = -1;
  uint8_t addr = 0xF8;
  int8_t suplaChannel = -1;
};
#endif

#ifdef SUPLA_HLW8012
struct Hlw8012Entry {
  int8_t cf = -1;
  int8_t cf1 = -1;
  int8_t sel = -1;
  int8_t suplaChannel = -1;
};
#endif

#ifdef SUPLA_HVAC
struct HvacEntry {
  Supla::Control::HvacBase *ptr = nullptr;
  int8_t outputGpio = -1;
  int8_t thermometerChannel = -1;
};
#endif

extern Supla::EspWebServerAuth authServer;
