// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "device_config.h"
#include "channel_manager_config.h"
#include "../sensor/i2c_sensor_parameter.h"

#include <Embedded_Template_Library.h>
#include <etl/flat_map.h>

#include <HardwareSerial.h>

class ChannelManager {
 public:
#ifdef SUPLA_RELAY
  etl::flat_map<uint8_t, RelayEntry, MAX_RELAY_CHANNELS> relays;
#endif

#ifdef SUPLA_RGBW
  etl::flat_map<uint8_t, LedEntry, 16> leds;
#endif

#ifdef SUPLA_BUTTON
  etl::flat_map<uint8_t, ButtonEntry, MAX_BUTTON_CHANNELS> buttons;
#ifdef SUPLA_DISPLAY
  Supla::Control::Button *panelButtons[3] = {};
#endif
#endif

#ifdef SUPLA_ROLLERSHUTTER
  etl::flat_map<uint8_t, RollerShutterEntry, 8> rollers;
#endif

#ifdef SUPLA_HVAC
  etl::flat_map<uint8_t, HvacEntry, MAX_HVAC_CHANNELS> hvacs;
#endif

#ifdef SUPLA_PZEM
  PzemEntry pzem;
#endif

#ifdef SUPLA_HLW8012
  Hlw8012Entry hlw;
#endif

#ifdef SUPLA_I2C
  int8_t sdaPin = -1;
  int8_t sclPin = -1;
#endif

 public:
  void processAllChannels(const ChannelConfig channels[], uint8_t count);
  void initializeAll();

#ifdef SUPLA_LOCAL_ACTION_TARGETS
  Supla::ActionHandler *getLocalActionTarget(uint8_t channel) const;
  bool formatLocalActionTarget(uint8_t channel, char *label, size_t size) const;
#endif

#ifdef SUPLA_BUTTON
  Supla::Control::Button *getButtonByChannelNumber(uint8_t channelNumber) const;
#endif
#ifdef SUPLA_BUTTON_TARGETS
  void attachButtonToTargets(uint8_t group,
                             uint8_t function,
                             Supla::Control::Button *button,
                             Supla::Control::ActionTrigger *actionTrigger);
#endif

#ifdef SUPLA_HVAC
  Supla::Control::HvacBase *getHvacByChannelNumber(uint8_t channelNumber) const;
#endif

 private:
  // ==========================
  //      PROCESS FUNCTIONS
  // ==========================

#ifdef SUPLA_RELAY
  void processRelay(const ChannelConfig &c);
#endif

#ifdef SUPLA_BUTTON
  void processButton(const ChannelConfig &c);
#endif

#ifdef SUPLA_LIMIT_SWITCH
  void processBinarySensor(const ChannelConfig &c);
#endif

#ifdef SUPLA_RGBW
  void processLed(const ChannelConfig &c);
#endif

  void processLedStatus(const ChannelConfig &c);
  void processStatusLed(const ChannelConfig &c);

#ifdef SUPLA_ROLLERSHUTTER
  void processRoller(const ChannelConfig &c);
#endif

#ifdef SUPLA_DS18B20
  void processDs18(const ChannelConfig &c);
#endif

#ifdef SUPLA_HVAC
  void processHvac(Supla::Io::IoPin output, uint8_t channel);
  int16_t findFirstThermometerChannel() const;
#endif

#ifdef SUPLA_DHT22
  void processDht(const ChannelConfig &c);
#endif

#ifdef SUPLA_PZEM
  void processPzem(const ChannelConfig &c);
#endif

#ifdef SUPLA_HLW8012
  void processHlw8012(const ChannelConfig &c);
#endif

#ifdef SUPLA_CSE7766
  void processCse7766(const ChannelConfig &c);
#endif

#ifdef SUPLA_CSE7761
  void initCse7761();
#endif
#ifdef SUPLA_BL0939
  void initBl0939();
#endif
#ifdef SUPLA_BL0942
  void initBl0942();
#endif
#ifdef SUPLA_ADE7953
  void initAde7953();
#endif

  // ==========================
  //      INIT FUNCTIONS
  // ==========================

#ifdef SUPLA_RELAY
  void initRelays();
#endif

#ifdef SUPLA_RGBW
  void initLeds();
#endif

#ifdef SUPLA_BUTTON
  void initButtons();
#endif

#ifdef SUPLA_ROLLERSHUTTER
  void initRollers();
#endif

#ifdef SUPLA_HVAC
  void initHvacs();
#endif

#ifdef SUPLA_PZEM
  void initPzem();
#endif

#ifdef SUPLA_HLW8012
  void initHlw8012();
#endif

#ifdef SUPLA_I2C
  void initI2C();
#endif
};
