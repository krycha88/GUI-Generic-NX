
#pragma once
#include "device_config.h"
#include "i2c_sensor_parameter.h"

#include "channel_manager_config.h"

class ChannelManager {
 public:
  std::map<uint8_t, RelayEntry> relays;
  std::map<uint8_t, LedEntry> leds;
  std::map<uint8_t, ButtonEntry> buttons;
  std::map<uint8_t, RollerShutterEntry> rollers;

#ifdef SUPLA_PZEM
  PzemEntry pzem;
#endif

  int sdaPin = -1;
  int sclPin = -1;

 public:
  void processAllChannels(const ChannelConfig channels[], int count);
  void initializeAll();

 private:
  void processRelay(const ChannelConfig &c);
  void processButton(const ChannelConfig &c);
  void processLed(const ChannelConfig &c);
  void processLedStatus(const ChannelConfig &c);
  void processRoller(const ChannelConfig &c);
  void processDs18(const ChannelConfig &c);
  void processDht(const ChannelConfig &c);
#ifdef SUPLA_PZEM
  void processPzem(const ChannelConfig &c);
#endif
  void initRelays();
  void initLeds();
  void initButtons();
  void initRollers();
#ifdef SUPLA_PZEM
  void initPzem();
#endif
  void initI2C();

  HardwareSerial &getHardwareSerial(int8_t rxPin, int8_t txPin, unsigned long baud, uint32_t cfg);
};
