
#pragma once
#include "device_config.h"
#include "i2c_sensor_parameter.h"

#include "channel_config_structs.h"

class ChannelManager {
public:
    std::map<uint8_t, RelayEntry> relays;
    std::map<uint8_t, LedEntry> leds;
    std::map<uint8_t, ButtonEntry> buttons;
    std::map<uint8_t, RollerShutterEntry> rollers;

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

    void initRelays();
    void initLeds();
    void initButtons();
    void initRollers();
    void initI2C();
};
