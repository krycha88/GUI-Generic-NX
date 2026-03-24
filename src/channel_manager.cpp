#include "channel_manager.h"

void ChannelManager::processAllChannels(const ChannelConfig channels[], int count) {
    for (int i = 0; i < count; i++) {
        const auto &c = channels[i];
        if (c.gpio < 0) continue;

        switch (c.type) {
            case CHANNEL_BUTTON:
            case CHANNEL_BUTTON_INVERTED:
                processButton(c);
                break;

            case CHANNEL_RELAY:
            case CHANNEL_RELAY_INVERTED:
                processRelay(c);
                break;

            case CHANNEL_LED:
            case CHANNEL_LED_INVERTED:
                processLedStatus(c);
                break;

            case CHANNEL_RGB_R:
            case CHANNEL_RGB_G:
            case CHANNEL_RGB_B:
            case CHANNEL_RGBW_R:
            case CHANNEL_RGBW_G:
            case CHANNEL_RGBW_B:
            case CHANNEL_RGBW_W:
            case CHANNEL_DIMMER_W:
                processLed(c);
                break;

            case CHANNEL_ROLLER_SHUTTER_MOTOR_UP:
            case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN:
            case CHANNEL_ROLLER_SHUTTER_BUTTON_UP:
            case CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN:
                processRoller(c);
                break;

            case CHANNEL_DS18X20:
                processDs18(c);
                break;

            case CHANNEL_DHT22:
                processDht(c);
                break;

            case CHANNEL_I2C_SCL:
                sclPin = c.gpio;
                break;

            case CHANNEL_I2C_SDA:
                sdaPin = c.gpio;
                break;
        }
    }
}

// ------------------------- RELAY -----------------------------

void ChannelManager::processRelay(const ChannelConfig &c) {
    RelayEntry e;
    e.index = c.group;
    e.relayGpio = c.gpio;
    relays[c.suplaChannelNumber] = e;
}

// ------------------------- BUTTON ----------------------------

void ChannelManager::processButton(const ChannelConfig &c) {
    bool invert = (c.type == CHANNEL_BUTTON_INVERTED);

    auto *btn = new Supla::Control::Button(c.gpio, true, !invert);
    btn->configureAsConfigButton(&SuplaDevice);
    btn->dontUseOnLoadConfig();

    auto *at = new Supla::Control::ActionTrigger();
    at->getChannel()->setChannelNumber(c.suplaChannelNumber);

    buttons[c.suplaChannelNumber] = {c.group, btn, at};
}

// ------------------------- RGB / LED / DIMMER ----------------

void ChannelManager::processLed(const ChannelConfig &c) {
    auto &E = leds[c.suplaChannelNumber];
    E.index = c.group;
    E.suplaChannel = c.suplaChannelNumber;

    switch (c.type) {
        case CHANNEL_RGB_R:
        case CHANNEL_RGBW_R: E.r = c.gpio; break;
        case CHANNEL_RGB_G:
        case CHANNEL_RGBW_G: E.g = c.gpio; break;
        case CHANNEL_RGB_B:
        case CHANNEL_RGBW_B: E.b = c.gpio; break;
        case CHANNEL_RGBW_W: E.w = c.gpio; break;
        case CHANNEL_DIMMER_W: E.dim = c.gpio; break;
    }
}

void ChannelManager::processLedStatus(const ChannelConfig &c) {
    bool invert = (c.type == CHANNEL_LED_INVERTED);

    if (c.group == 1) {
        new Supla::Device::StatusLed(c.gpio, invert);
        return;
    }

    if (relays.count(c.group)) {
        relays[c.group].ledGpio = c.gpio;
        relays[c.group].ledInverted = invert;
    }
}

// -------------------------- ROLLER ---------------------------

void ChannelManager::processRoller(const ChannelConfig &c) {
    auto &rs = rollers[c.group];
    rs.index = c.group;

    switch (c.type) {
        case CHANNEL_ROLLER_SHUTTER_MOTOR_UP:
            rs.relayUpPin = c.gpio;
            rs.suplaChannel = c.suplaChannelNumber;
            break;

        case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN:
            rs.relayDownPin = c.gpio;
            rs.suplaChannel = c.suplaChannelNumber;
            break;

        case CHANNEL_ROLLER_SHUTTER_BUTTON_UP:
            rs.buttonUpPin = c.gpio;
            rs.suplaChannelUpAT = c.suplaChannelNumber;
            break;

        case CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN:
            rs.buttonDownPin = c.gpio;
            rs.suplaChannelDownAT = c.suplaChannelNumber;
            break;
    }
}

// ------------------------- DS18B20 ----------------------------

void ChannelManager::processDs18(const ChannelConfig &c) {
    auto handler = new Supla::Sensor::MultiDsHandler(&SuplaDevice, c.gpio);
    handler->setChannelNumberOffset(c.suplaChannelNumber);
    handler->setMaxDeviceCount(5);
    handler->disableSensorsChannelState();
}

// ------------------------- DHT -------------------------------

void ChannelManager::processDht(const ChannelConfig &c) {
    auto *dht = new Supla::Sensor::DHT(c.gpio, DHT22);
    dht->getChannel()->setChannelNumber(c.suplaChannelNumber);
}


// ======================================================================
//   2. INITIALIZATION
// ======================================================================

void ChannelManager::initializeAll() {
    initRelays();
    initLeds();
    initButtons();
    initRollers();
    initI2C();
}

// ------------------------- RELAYS ----------------------------

void ChannelManager::initRelays() {
    for (auto &kv : relays) {
        auto &R = kv.second;

        auto *relay = new Supla::Control::Relay(R.relayGpio, true);
        relay->keepTurnOnDuration();
        relay->setDefaultStateRestore();
        relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
        relay->getChannel()->setChannelNumber(kv.first);

        R.ptr = relay;

        if (R.ledGpio != -1)
            new Supla::Control::PinStatusLed(R.relayGpio, R.ledGpio, R.ledInverted);
    }
}

// ------------------------- LED / RGB -------------------------

void ChannelManager::initLeds() {
    for (auto &kv : leds) {
        auto &E = kv.second;

        bool rgb = (E.r>=0 && E.g>=0 && E.b>=0);

        if (rgb && E.w>=0) {
            E.ptr = new Supla::Control::RGBWLeds(E.r,E.g,E.b,E.w);
            E.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGBW;
        }
        else if (rgb) {
            E.ptr = new Supla::Control::RGBLeds(E.r,E.g,E.b);
            E.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGB;
        }
        else if (E.dim >= 0) {
            E.ptr = new Supla::Control::DimmerLeds(E.dim);
            E.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_W;
        }

        if (E.ptr)
            E.ptr->getChannel()->setChannelNumber(E.suplaChannel);
    }
}

// ------------------------- BUTTONS ---------------------------

void ChannelManager::initButtons() {
    for (auto &kv : buttons) {
        auto &B = kv.second;

        auto *btn = B.btn;
        auto *at = B.at;

        at->attach(btn);

        // powiązanie z relays
        for (auto &r : relays)
            if (r.second.index == B.index) {
                r.second.ptr->attach(btn);
                at->setRelatedChannel(r.second.ptr);
            }

        // powiązanie z RGB / dimmer
        auto *rgbGroup = new Supla::Control::GroupButtonControlRgbw;
        rgbGroup->attach(btn);

        for (auto &led : leds)
            if (led.second.index == B.index && led.second.ptr) {
                rgbGroup->setButtonControlType(led.first, led.second.ctrlType);
                rgbGroup->addToGroup(led.second.ptr);
                at->setRelatedChannel(led.second.ptr);
            }
    }
}

// --------------------------- ROLLER --------------------------

void ChannelManager::initRollers() {
    for (auto &kv : rollers) {
        auto &rs = kv.second;

        if (rs.relayUpPin == 0xFF || rs.relayDownPin == 0xFF)
            continue;

        auto *ptr = new Supla::Control::RollerShutter(rs.relayUpPin, rs.relayDownPin, false);
        ptr->addTiltFunctions();
        ptr->getChannel()->setChannelNumber(rs.suplaChannel);

        if (rs.buttonUpPin != -1) {
            auto *btnUp = new Supla::Control::Button(rs.buttonUpPin, true, true);
            auto *atUp = new Supla::Control::ActionTrigger();
            atUp->getChannel()->setChannelNumber(rs.suplaChannelUpAT);
            atUp->setRelatedChannel(ptr);
            atUp->attach(btnUp);
            btnUp->addAction(Supla::OPEN_OR_STOP, ptr, Supla::ON_PRESS);
        }

        if (rs.buttonDownPin != -1) {
            auto *btnDown = new Supla::Control::Button(rs.buttonDownPin, true, true);
            auto *atDown = new Supla::Control::ActionTrigger();
            atDown->getChannel()->setChannelNumber(rs.suplaChannelDownAT);
            atDown->setRelatedChannel(ptr);
            atDown->attach(btnDown);
            btnDown->addAction(Supla::CLOSE_OR_STOP, ptr, Supla::ON_PRESS);
        }
    }
}


// --------------------------- I2C -----------------------------

void ChannelManager::initI2C() {
    if (sdaPin < 0 || sclPin < 0)
        return;

    Wire.begin(sdaPin, sclPin);

    for (uint8_t i = 0; i < i2cSensorCount; i++) {
        auto &cfg = i2cSensors[i];

        if (!cfg.enabled || cfg.type == I2C_SENSOR_NONE)
            continue;

        const I2CSensorDesc *desc = nullptr;

        for (int i = 0; i < i2cSensorListCount; i++) {
            const auto &d = i2cSensorList[i];
            if (d.type == cfg.type) { desc = &d; break; }
        }

        if (!desc) continue;

        switch (desc->type) {
            case I2C_SENSOR_BME280: {
                auto *s = new Supla::Sensor::BME280(desc->address);
                s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
                s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
            } break;

            case I2C_SENSOR_BMP280: {
                auto *s = new Supla::Sensor::BMP280(desc->address);
                s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
                s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
            } break;

            case I2C_SENSOR_BMP180: {
                auto *s = new Supla::Sensor::BMP180(desc->address);
                s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
                s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
            } break;
        }
    }
}