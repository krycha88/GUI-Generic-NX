#include "channel_manager.h"
#include "../display/oled.h"
#include "../sensor/i2c_sensor_parameter.h"
#include "channel_manager_config.h"

#include <HardwareSerial.h>

// ======================================================================
//   1. PROCESS CHANNELS
// ======================================================================

void ChannelManager::processAllChannels(const ChannelConfig channels[], uint8_t count) {
  (void)channels;
  for (uint8_t i = 0; i < count; i++) {
    const auto &c = config.channels[i];
    if (c.gpio < 0)
      continue;

    switch (c.type) {
#ifdef SUPLA_BUTTON
      case CHANNEL_BUTTON:
      case CHANNEL_BUTTON_INVERTED:
        processButton(c);
        break;
#endif

#ifdef SUPLA_RELAY
      case CHANNEL_RELAY:
      case CHANNEL_RELAY_INVERTED:
        processRelay(c);
        break;
#endif

#ifdef SUPLA_RELAY
      case CHANNEL_LED:
      case CHANNEL_LED_INVERTED:
        processLedStatus(c);
        break;
#endif

#ifdef SUPLA_RGBW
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
#endif

#ifdef SUPLA_ROLLERSHUTTER
      case CHANNEL_ROLLER_SHUTTER_MOTOR_UP:
      case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN:
      case CHANNEL_ROLLER_SHUTTER_BUTTON_UP:
      case CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN:
        processRoller(c);
        break;
#endif

#ifdef SUPLA_PZEM
      case CHANNEL_PZEM_RX:
      case CHANNEL_PZEM_TX:
        processPzem(c);
        break;
#endif

#ifdef SUPLA_HLW8012
      case CHANNEL_POWER_CF:
      case CHANNEL_POWER_CF1:
      case CHANNEL_POWER_SEL:
        processHlw8012(c);
        break;
#endif

#ifdef SUPLA_DS18B20
      case CHANNEL_DS18X20:
        processDs18(c);
        break;
#endif

#ifdef SUPLA_DHT22
      case CHANNEL_DHT22:
        processDht(c);
        break;
#endif

#ifdef SUPLA_I2C
      case CHANNEL_I2C_SCL:
        sclPin = c.gpio;
        break;

      case CHANNEL_I2C_SDA:
        sdaPin = c.gpio;
        break;
#endif

      case CHANNEL_UNSUPPORTED:
        break;
    }
  }
}

// ======================================================================
//   RELAY
// ======================================================================

#ifdef SUPLA_RELAY
void ChannelManager::processRelay(const ChannelConfig &c) {
  RelayEntry e;
  e.index = c.group;
  e.relayGpio = c.gpio;
  relays[c.suplaChannelNumber] = e;
}
#endif

// ======================================================================
//   BUTTON
// ======================================================================

#ifdef SUPLA_BUTTON
void ChannelManager::processButton(const ChannelConfig &c) {
  bool invert = (c.type == CHANNEL_BUTTON_INVERTED);

  auto *btn = new Supla::Control::Button(c.gpio, true, !invert);
  btn->configureAsConfigButton(&SuplaDevice);
  btn->dontUseOnLoadConfig();
  btn->repeatOnHoldEvery(35);

  auto *at = new Supla::Control::ActionTrigger();
  at->getChannel()->setChannelNumber(c.suplaChannelNumber);

  buttons[c.suplaChannelNumber] = {c.group, btn, at};
}
#endif

// ======================================================================
//   LED / RGB / DIMMER
// ======================================================================

#ifdef SUPLA_RGBW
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
#endif

void ChannelManager::processLedStatus(const ChannelConfig &c) {
  bool invert = (c.type == CHANNEL_LED_INVERTED);

  if (c.group == 1) {
    new Supla::Device::StatusLed(c.gpio, invert);
    return;
  }
#ifdef SUPLA_RELAY
  if (relays.count(c.group)) {
    relays[c.group].ledGpio = c.gpio;
    relays[c.group].ledInverted = invert;
  }
#endif
}

// ======================================================================
//   ROLLER SHUTTER
// ======================================================================

#ifdef SUPLA_ROLLERSHUTTER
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
#endif

// ======================================================================
//   DS18B20
// ======================================================================

#ifdef SUPLA_DS18B20
void ChannelManager::processDs18(const ChannelConfig &c) {
  auto handler = new Supla::Sensor::MultiDsHandler(&SuplaDevice, c.gpio);
  handler->setChannelNumberOffset(c.suplaChannelNumber);
  handler->setMaxDeviceCount(10);
}
#endif

// ======================================================================
//   DHT
// ======================================================================

#ifdef SUPLA_DHT22
void ChannelManager::processDht(const ChannelConfig &c) {
  auto *dht = new Supla::Sensor::DHT(c.gpio, DHT22);
  dht->getChannel()->setChannelNumber(c.suplaChannelNumber);
}
#endif

// ======================================================================
//   PZEM
// ======================================================================

#ifdef SUPLA_PZEM
void ChannelManager::processPzem(const ChannelConfig &c) {
  pzem.suplaChannel = c.suplaChannelNumber;

  if (c.type == CHANNEL_PZEM_RX)
    pzem.rx = c.gpio;

  if (c.type == CHANNEL_PZEM_TX)
    pzem.tx = c.gpio;
}
#endif

#ifdef SUPLA_HLW8012
void ChannelManager::processHlw8012(const ChannelConfig &c) {
  hlw.suplaChannel = c.suplaChannelNumber;

  if (c.type == CHANNEL_POWER_CF)
    hlw.cf = c.gpio;

  if (c.type == CHANNEL_POWER_CF1)
    hlw.cf1 = c.gpio;

  if (c.type == CHANNEL_POWER_SEL)
    hlw.sel = c.gpio;
}
#endif

// ======================================================================
//   INITIALIZATION
// ======================================================================

void ChannelManager::initializeAll() {
#ifdef SUPLA_RELAY
  initRelays();
#endif

#ifdef SUPLA_RGBW
  initLeds();
#endif

#ifdef SUPLA_BUTTON
  initButtons();
#endif

#ifdef SUPLA_ROLLERSHUTTER
  initRollers();
#endif

#ifdef SUPLA_PZEM
  initPzem();
#endif

#ifdef SUPLA_HLW8012
  initHlw8012();
#endif

#ifdef SUPLA_I2C
  initI2C();
#endif
}

// ======================================================================
//   INIT RELAYS
// ======================================================================

#ifdef SUPLA_RELAY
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
#endif

// ======================================================================
//   INIT LEDS / RGB
// ======================================================================

#ifdef SUPLA_RGBW
void ChannelManager::initLeds() {
  for (auto &ledEntry : leds) {
    auto &ledConfig = ledEntry.second;

    bool isRgbConfigured = (ledConfig.r >= 0 && ledConfig.g >= 0 && ledConfig.b >= 0);
    bool isRgbwConfigured = (ledConfig.w >= 0);
    bool isDimmerConfigured = (ledConfig.dim >= 0);

    if (isRgbConfigured && isRgbwConfigured) {
      ledConfig.ptr = new Supla::Control::RGBWLeds(ledConfig.r, ledConfig.g, ledConfig.b, ledConfig.w);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGBW;
    }
    else if (isRgbConfigured) {
      ledConfig.ptr = new Supla::Control::RGBLeds(ledConfig.r, ledConfig.g, ledConfig.b);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGB;
    }
    else if (isDimmerConfigured) {
      ledConfig.ptr = new Supla::Control::DimmerLeds(ledConfig.dim);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_W;
    }

    if (ledConfig.ptr != nullptr)
      ledConfig.ptr->getChannel()->setChannelNumber(ledConfig.suplaChannel);
  }
}
#endif

// ======================================================================
//   INIT BUTTONS
// ======================================================================

#ifdef SUPLA_BUTTON
void ChannelManager::initButtons() {
  for (auto &buttonEntry : buttons) {
    auto &buttonConfig = buttonEntry.second;

    auto *button = buttonConfig.btn;
    auto *actionTrigger = buttonConfig.at;

    actionTrigger->attach(button);

    // --------------------------
    // POWIĄZANIE Z PRZEKAŹNIKAMI
    // --------------------------
#ifdef SUPLA_RELAY
    for (auto &relayEntry : relays) {
      auto &relayConfig = relayEntry.second;

      if (relayConfig.index == buttonConfig.index) {
        relayConfig.ptr->attach(button);
        actionTrigger->setRelatedChannel(relayConfig.ptr);
      }
    }
#endif  // SUPLA_RELAY

    // --------------------------
    // RGB / DIMMER / RGBW GROUP
    // --------------------------
#ifdef SUPLA_RGBW
    auto *rgbGroup = new Supla::Control::GroupButtonControlRgbw;
    rgbGroup->attach(button);

    for (auto &ledEntry : leds) {
      auto &ledConfig = ledEntry.second;

      bool sameGroup = (ledConfig.index == buttonConfig.index);
      bool initialized = (ledConfig.ptr != nullptr);

      if (sameGroup && initialized) {
        rgbGroup->setButtonControlType(ledEntry.first, ledConfig.ctrlType);
        rgbGroup->addToGroup(ledConfig.ptr);
        actionTrigger->setRelatedChannel(ledConfig.ptr);
      }
    }
#endif  // SUPLA_RGBW
  }
}
#endif  // SUPLA_BUTTON

// ======================================================================
//   INIT ROLLER SHUTTER
// ======================================================================

#ifdef SUPLA_ROLLERSHUTTER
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
#endif

// ======================================================================
//   INIT PZEM
// ======================================================================

#ifdef SUPLA_PZEM
void ChannelManager::initPzem() {
  if (pzem.rx < 0 || pzem.tx < 0)
    return;

  Supla::Sensor::PZEMv3 *sensor = nullptr;

#if defined(ESP32)
  auto &serial = getHardwareSerial(pzem.rx, pzem.tx, PZEM_BAUD_RATE, SERIAL_8N1);
  sensor = new Supla::Sensor::PZEMv3(&serial, pzem.rx, pzem.tx);
#else
  sensor = new Supla::Sensor::PZEMv3(pzem.rx, pzem.tx);
#endif

  if (sensor)
    sensor->getChannel()->setChannelNumber(pzem.suplaChannel);
}
#endif

#ifdef SUPLA_HLW8012
void ChannelManager::initHlw8012() {
  if (hlw.cf < 0 || hlw.cf1 < 0)
    return;

  Supla::Sensor::HLW_8012 *sensor = nullptr;

  sensor = new Supla::Sensor::HLW_8012(hlw.cf, hlw.cf1, hlw.sel);

  if (sensor) {
    sensor->getChannel()->setChannelNumber(hlw.suplaChannel);
    authServer.addPage("/calibrate", sensor);
  }
}
#endif

// ======================================================================
//   INIT I2C — (BMP180 / BMP280 / BME280 / OLED)
// ======================================================================

#ifdef SUPLA_I2C
void ChannelManager::initI2C() {
  if (sdaPin < 0 || sclPin < 0)
    return;

  Wire.begin(sdaPin, sclPin);

  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    auto &cfg = config.i2cSensors[i];

    if (!cfg.enabled || cfg.type == I2C_SENSOR_NONE)
      continue;

    const I2CSensorDesc *desc = nullptr;

    for (uint8_t j = 0; j < i2cSensorListCount; j++) {
      const auto &d = i2cSensorList[j];
      if (d.type == cfg.type) {
        desc = &d;
        break;
      }
    }

    if (!desc)
      continue;

    switch (desc->type) {
#ifdef SUPLA_BME280
      case I2C_SENSOR_BME280: {
        auto *s = new Supla::Sensor::BME280(desc->address);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
        s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
      } break;
#endif

#ifdef SUPLA_BMP280
      case I2C_SENSOR_BMP280: {
        auto *s = new Supla::Sensor::BMP280(desc->address);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
        s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
      } break;
#endif

#ifdef SUPLA_BMP180
      case I2C_SENSOR_BMP180: {
        auto *s = new Supla::Sensor::BMP180(desc->address);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
        s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
      } break;
#endif

#ifdef SUPLA_OLED
      case I2C_OLED:
        new SuplaOled(sdaPin, sclPin);
        break;
#endif
      case I2C_SENSOR_NONE:
        break;
    }
  }
}
#endif

// ======================================================================
//   HARDWARE SERIAL (ESP32 / ESP8266)
// ======================================================================

HardwareSerial &ChannelManager::getHardwareSerial(int8_t rxPin, int8_t txPin, unsigned long baud, uint32_t cfg) {
#if defined(ARDUINO_ARCH_ESP32)

  // --- ESP32 / S2 / S3 / C3 ---
  Serial1.end();
  Serial1.begin(baud, cfg, rxPin, txPin);
  return Serial1;

#elif defined(ARDUINO_ARCH_ESP8266)

  // --- ESP8266 ---
  Serial.end();

  bool doSwap = false;

  if (rxPin == 13 || txPin == 15) {
    doSwap = true;
  }

  if (doSwap) {
    Serial.swap();  // RX=13 TX=15
  }

#if defined(SERIAL_FULL) && defined(SERIAL_RX_ONLY)
  Serial.begin(baud, static_cast<SerialConfig>(cfg), (txPin < 0) ? SERIAL_RX_ONLY : SERIAL_FULL);
#else
  Serial.begin(baud, static_cast<SerialConfig>(cfg));
#endif

  return Serial;

#else

  Serial.end();
  Serial.begin(baud);
  return Serial;

#endif
}