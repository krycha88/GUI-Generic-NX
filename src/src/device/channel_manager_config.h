// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_THERMOCOUPLE
#include "../sensor/Thermocouple.h"
#endif

#include <Wire.h>
#include <SuplaDevice.h>
#include <supla/io/io_pin.h>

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
#include <supla/control/button.h>
#include <supla/actions.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

inline bool rollerButtonsHeld(int channel) {
  char key[16];
  Supla::Config::generateKey(key, channel, "rs_btn");
  uint8_t mode = 0;
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg) cfg->getUInt8(key, &mode);
  return mode == 1;
}

inline void attachRollerButton(Supla::Control::RollerShutter *roller,
                              Supla::Control::Button *button, bool up) {
  if (rollerButtonsHeld(roller->getChannelNumber()) && button->isMonostable()) {
    button->addAction(up ? Supla::INTERNAL_BUTTON_MOVE_UP : Supla::INTERNAL_BUTTON_MOVE_DOWN,
                      roller, Supla::ON_PRESS);
    button->addAction(Supla::STOP, roller, Supla::ON_RELEASE, true);
  } else {
    roller->attach(button, up, true);
  }
}
#endif

#ifdef SUPLA_RGBW
#include <supla/control/group_button_control_rgbw.h>
#include <supla/control/lighting_pwm_base.h>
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
#include "../sensor/BME280.h"
#endif

#ifdef SUPLA_LM75
#include "../sensor/LM75.h"
#endif

#ifdef SUPLA_SHT4X
#include "../sensor/SHT4x.h"
#endif

#ifdef SUPLA_SHT3X
#include "../sensor/SHT3x.h"
#endif

#ifdef SUPLA_AHT10
#include "../sensor/AHT.h"
#endif

#ifdef SUPLA_BH1750
#include "../sensor/bh1750.h"
#endif

#ifdef SUPLA_INA219
#include "../sensor/INA219.h"
#endif

#ifdef SUPLA_BMP280
#include "../sensor/BMP280.h"
#endif

#ifdef SUPLA_BMP180
#include "../sensor/BMP180.h"
#endif

#include <supla/device/status_led.h>
#ifdef SUPLA_PZEM
#include <supla/sensor/PzemV3.h>
#include <supla/sensor/three_phase_PzemV3_ADDR.h>
#endif

#ifdef SUPLA_HLW8012
#include "../sensor/HLW_8012.h"
#endif

#ifdef SUPLA_CSE7766
#include "../sensor/CSE_7766.h"
#endif

#ifdef SUPLA_CSE7761
#include "../sensor/CSE_7761.h"
#endif
#ifdef SUPLA_BL0939
#include "../sensor/BL0939.h"
#endif
#ifdef SUPLA_BL0942
#include "../sensor/BL0942.h"
#endif
#ifdef SUPLA_ADE7953
#include "../sensor/ADE7953.h"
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

#ifdef SUPLA_RGBW
struct LedEntry {
  uint8_t index;

  int8_t r = -1;
  int8_t g = -1;
  int8_t b = -1;
  int8_t warm = -1;
  int8_t cold = -1;

  int8_t suplaChannel = -1;

  Supla::Control::LightingPwmBase *ptr = nullptr;
  Supla::Control::LightingPwmBase *pwm[1] = {};
  uint8_t pwmCount = 0;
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
  uint8_t function;
  bool dedicated;
};
#endif

// ======================================================================
//   ROLLER SHUTTER ENTRY
// ======================================================================

#ifdef SUPLA_ROLLERSHUTTER
struct RollerShutterEntry {
  uint8_t index;
  Supla::Control::RollerShutter *ptr = nullptr;

  uint8_t relayUpPin = 0xFF;
  uint8_t relayDownPin = 0xFF;
  bool relayUpActiveHigh = false;
  bool relayDownActiveHigh = false;

  int8_t suplaChannel = -1;
};
#endif

// ======================================================================
//   PZEM ENTRY
// ======================================================================

#ifdef SUPLA_PZEM
struct PzemEntry {
  int8_t rx = -1;
  int8_t tx = -1;
  bool rxThreePhase = false;
  bool txThreePhase = false;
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
  Supla::Control::OutputInterface *output = nullptr;
  int8_t thermometerChannel = -1;
};
#endif

extern Supla::EspWebServerAuth authServer;
