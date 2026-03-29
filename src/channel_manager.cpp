#include "channel_manager.h"

#include <supla/sensor/multi_ds_handler.h>
#include <supla/sensor/DHT.h>
#include <supla/sensor/BME280.h>
#include <supla/sensor/BMP280.h>
#include <supla/sensor/BMP180.h>
#include <supla/device/status_led.h>
#ifdef SUPLA_PZEM
#include <supla/sensor/PzemV3.h>
#endif
#include "oled.h"
#include <HardwareSerial.h>

void ChannelManager::processAllChannels(const ChannelConfig channels[], int count) {
  for (int i = 0; i < count; i++) {
    const auto &c = channels[i];
    if (c.gpio < 0)
      continue;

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

#ifdef SUPLA_PZEM
      case CHANNEL_PZEM_RX:
      case CHANNEL_PZEM_TX:
        processPzem(c);
#endif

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
  btn->repeatOnHoldEvery(250);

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
    case CHANNEL_RGBW_R:
      E.r = c.gpio;
      break;
    case CHANNEL_RGB_G:
    case CHANNEL_RGBW_G:
      E.g = c.gpio;
      break;
    case CHANNEL_RGB_B:
    case CHANNEL_RGBW_B:
      E.b = c.gpio;
      break;
    case CHANNEL_RGBW_W:
      E.w = c.gpio;
      break;
    case CHANNEL_DIMMER_W:
      E.dim = c.gpio;
      break;
    default:
      break;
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
    default:
      break;
  }
}

// ------------------------- DS18B20 ----------------------------

void ChannelManager::processDs18(const ChannelConfig &c) {
  auto handler = new Supla::Sensor::MultiDsHandler(&SuplaDevice, c.gpio);
  handler->setChannelNumberOffset(c.suplaChannelNumber);
  handler->setMaxDeviceCount(10);
  //handler->disableSensorsChannelState();
}

// ------------------------- DHT -------------------------------

void ChannelManager::processDht(const ChannelConfig &c) {
  auto *dht = new Supla::Sensor::DHT(c.gpio, DHT22);
  dht->getChannel()->setChannelNumber(c.suplaChannelNumber);
}

// ------------------------- PZEM -------------------------------
#ifdef SUPLA_PZEM
void ChannelManager::processPzem(const ChannelConfig &c) {
  auto &pzemConfig = pzem;

  pzemConfig.suplaChannel = c.suplaChannelNumber;

  switch (c.type) {
    case CHANNEL_PZEM_RX:
      pzemConfig.rx = c.gpio;
      break;
    case CHANNEL_PZEM_TX:
      pzemConfig.tx = c.gpio;
      break;
    default:
      break;
  }
}
#endif

// ======================================================================
//   2. INITIALIZATION
// ======================================================================

void ChannelManager::initializeAll() {
  initRelays();
  initLeds();
  initButtons();
  initRollers();
#ifdef SUPLA_PZEM
  initPzem();
#endif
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
  for (auto &ledEntry : leds) {
    auto &ledConfig = ledEntry.second;

    bool isRgbConfigured = (ledConfig.r >= 0 && ledConfig.g >= 0 && ledConfig.b >= 0);
    bool isRgbwConfigured = (ledConfig.w >= 0);
    bool isDimmerConfigured = (ledConfig.dim >= 0);

    //
    // RGBW LED
    //
    if (isRgbConfigured && isRgbwConfigured) {
      ledConfig.ptr = new Supla::Control::RGBWLeds(ledConfig.r, ledConfig.g, ledConfig.b, ledConfig.w);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGBW;
    }

    //
    // RGB LED
    //
    else if (isRgbConfigured) {
      ledConfig.ptr = new Supla::Control::RGBLeds(ledConfig.r, ledConfig.g, ledConfig.b);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGB;
    }

    //
    // Dimmer LED
    //
    else if (isDimmerConfigured) {
      ledConfig.ptr = new Supla::Control::DimmerLeds(ledConfig.dim);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_W;
    }

    //
    // Set channel number
    //
    if (ledConfig.ptr != nullptr) {
      ledConfig.ptr->getChannel()->setChannelNumber(ledConfig.suplaChannel);
    }
  }
}

// ------------------------- BUTTONS ---------------------------

void ChannelManager::initButtons() {
  for (auto &buttonEntry : buttons) {
    auto &buttonConfig = buttonEntry.second;

    auto *button = buttonConfig.btn;
    auto *actionTrigger = buttonConfig.at;

    //
    // BUTTON → ACTION TRIGGER
    //
    actionTrigger->attach(button);

    //
    // BUTTON → RELAYS
    //
    for (auto &relayEntry : relays) {
      auto &relayConfig = relayEntry.second;

      if (relayConfig.index == buttonConfig.index) {
        relayConfig.ptr->attach(button);

        actionTrigger->setRelatedChannel(relayConfig.ptr);
      }
    }

    //
    // BUTTON → RGB / DIMMER
    //
    auto *rgbGroup = new Supla::Control::GroupButtonControlRgbw;

    rgbGroup->attach(button);

    for (auto &ledEntry : leds) {
      auto &ledConfig = ledEntry.second;

      bool isSameButton = (ledConfig.index == buttonConfig.index);

      bool isLedInitialized = (ledConfig.ptr != nullptr);

      if (isSameButton && isLedInitialized) {
        rgbGroup->setButtonControlType(ledEntry.first, ledConfig.ctrlType);

        rgbGroup->addToGroup(ledConfig.ptr);

        actionTrigger->setRelatedChannel(ledConfig.ptr);
      }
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

// --------------------------- PZEM -----------------------------
#ifdef SUPLA_PZEM
void ChannelManager::initPzem() {
  if (pzem.rx < 0 || pzem.tx < 0)
    return;

  Supla::Sensor::PZEMv3 *sensor = nullptr;

#if defined(ESP32)

  auto &serial = getHardwareSerial(pzem.rx, pzem.tx, PZEM_BAUD_RATE, SERIAL_8N1);

  if (pzem.addr == 0xF8) {
    sensor = new Supla::Sensor::PZEMv3(&serial, pzem.rx, pzem.tx);
  }
  else {
    sensor = new Supla::Sensor::PZEMv3(&serial, pzem.rx, pzem.tx, pzem.addr);
  }

#else

  if (pzem.addr == 0xF8) {
    sensor = new Supla::Sensor::PZEMv3(pzem.rx, pzem.tx);
  }
  else {
    sensor = new Supla::Sensor::PZEMv3(pzem.rx, pzem.tx, pzem.addr);
  }

#endif

  if (sensor) {
    sensor->getChannel()->setChannelNumber(pzem.suplaChannel);
  }
}
#endif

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
      if (d.type == cfg.type) {
        desc = &d;
        break;
      }
    }

    if (!desc)
      continue;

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

      case I2C_OLED: {
        new SuplaOled(sdaPin, sclPin);
      } break;
    }
  }
}

HardwareSerial &ChannelManager::getHardwareSerial(int8_t rxPin, int8_t txPin, unsigned long baud, uint32_t cfg) {
#if defined(ARDUINO_ARCH_ESP32)

  // --- ESP32 / S2 / S3 / C3 ---
  // używamy Serial1, bo jest dostępny zawsze i nie koliduje z USB/JTAG

  Serial1.end();
  Serial1.begin(baud, cfg, rxPin, txPin);  // txPin = -1 → RX‑only

  return Serial1;

#elif defined(ARDUINO_ARCH_ESP8266)

  // --- ESP8266 ---
  // UART0 (Serial) to jedyny z RX pełnym
  // UART0:
  //   normal: RX=3, TX=1
  //   swap:   RX=13, TX=15

  Serial.end();

  bool doSwap = false;

  // decydujemy o swapie
  if (rxPin == 13 || txPin == 15) {
    doSwap = true;
  }

  if (doSwap) {
    Serial.swap();  // RX=13 TX=15
  }

  // jeśli TX < 0 → RX-only
#if defined(SERIAL_FULL) && defined(SERIAL_RX_ONLY)
  Serial.begin(baud, static_cast<SerialConfig>(cfg), (txPin < 0) ? SERIAL_RX_ONLY : SERIAL_FULL);
#else
  Serial.begin(baud, static_cast<SerialConfig>(cfg));
#endif

  return Serial;

#else

  // --- fallback ---
  Serial.end();
  Serial.begin(baud);
  return Serial;

#endif
};