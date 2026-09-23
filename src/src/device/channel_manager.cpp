#include "channel_manager.h"
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
#include "../io_expander/io_expander.h"
#endif
#include "../display/oled.h"
#include "../sensor/i2c_sensor_parameter.h"
#include "channel_manager_config.h"
#include "device_utils.h"
#include "storage.h"
#include "resistor_ladder_input.h"

#include <HardwareSerial.h>

#ifdef SUPLA_HVAC
#include <supla/network/html/hvac_parameters.h>
#endif

#if defined(SUPLA_RGBW) && defined(CONFIG_IDF_TARGET_ESP32C3)
namespace {
class Esp32C3DimmerLeds : public Supla::Control::DimmerLeds {
 public:
  explicit Esp32C3DimmerLeds(int brightnessPin) : DimmerLeds(brightnessPin) {}

  void onInit() override {
    setPwmResolutionBits(10);
    setPwmFrequency(5000);
    brightnessPin.setPwmResolutionBits(getPwmResolutionBits());
    brightnessPin.setPwmFrequency(getPwmFrequency());
    brightnessPin.configureAnalogOutput();
    brightnessPin.pinMode();
    Supla::Control::DimmerBase::onInit();
  }
};
}  // namespace
#endif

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
      case CHANNEL_BUTTON_NOPULLUP:
      case CHANNEL_BUTTON_INVERTED_NOPULLUP:
      case CHANNEL_BUTTON_RESISTOR_LADDER:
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

#ifdef SUPLA_LIMIT_SWITCH
      case CHANNEL_BINARY_SENSOR:
      case CHANNEL_BINARY_SENSOR_INVERTED:
      case CHANNEL_BINARY_SENSOR_NOPULLUP:
      case CHANNEL_BINARY_SENSOR_INVERTED_NOPULLUP:
        processBinarySensor(c);
        break;
#endif

#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
#ifdef SUPLA_RGBW
      case CHANNEL_RGB_R:
      case CHANNEL_RGB_G:
      case CHANNEL_RGB_B:
      case CHANNEL_RGBW_R:
      case CHANNEL_RGBW_G:
      case CHANNEL_RGBW_B:
      case CHANNEL_RGBW_W:
      case CHANNEL_DIMMER_W:
#endif
#ifdef SUPLA_CCT
      case CHANNEL_CCT_WARM:
      case CHANNEL_CCT_COLD:
#endif
        processLed(c);
        break;
#endif

#ifdef SUPLA_ROLLERSHUTTER
      case CHANNEL_ROLLER_SHUTTER_MOTOR_UP:
      case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN:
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

#ifdef SUPLA_CSE7766
      case CHANNEL_CSE7766_RX:
        processCse7766(c);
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

#ifdef SUPLA_HVAC
      case CHANNEL_HVAC:
        processHvac(c);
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

      default:
        break;
    }
  }
}

// ======================================================================
//   RELAY
// ======================================================================

#ifdef SUPLA_RELAY
void ChannelManager::processRelay(const ChannelConfig &c) {
  RelayEntry relayEntry;
  relayEntry.index = c.group;
  relayEntry.relayGpio = c.gpio;
  relayEntry.activeLow = (c.type == CHANNEL_RELAY);

  relays[c.suplaChannelNumber] = relayEntry;
}
#endif

// ======================================================================
//   BUTTON
// ======================================================================

#ifdef SUPLA_BUTTON
void ChannelManager::processButton(const ChannelConfig &c) {
  bool pullup = true;
  bool activeLow = true;  // ESP default: przycisk active LOW

  if (c.type == CHANNEL_BUTTON_RESISTOR_LADDER) {
    const uint8_t count = getLadderButtonCount(c.gpio);
    for (uint8_t i = 0; i < count; ++i) {
      if (buttons.size() >= MAX_BUTTON_CHANNELS)
        break;

      uint8_t channel = c.suplaChannelNumber + i;
      bool channelFound = false;
      for (uint16_t attempt = 0; attempt < 256; ++attempt) {
        if (buttons.find(channel) == buttons.end()) {
          channelFound = true;
          break;
        }
        ++channel;
      }
      if (!channelFound)
        break;

      const auto buttonConfig = getLadderButtonConfig(c.gpio, i + 1);
      auto *io = new ResistorLadderInput(c.gpio, buttonConfig.targetValue, buttonConfig.tolerance);
      auto *btn = new Supla::Control::Button(io, i, false, true);
      const auto function = static_cast<ButtonFunction>(buttonConfig.function);
      const bool useConfigMode = (buttonConfig.type & BUTTON_CONFIG_DISABLED) == 0;
      const bool panelButton = function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK;
      //btn->dontUseOnLoadConfig();
      btn->setButtonType(static_cast<Supla::Control::Button::ButtonType>(buttonConfig.type & BUTTON_TYPE_MASK));
      // btn->setMulticlickTime(200);
      // btn->setHoldTime(400);
      const bool dedicated = function != BUTTON_FUNCTION_LEGACY &&
                             function != BUTTON_FUNCTION_ROLLER_UP &&
                             function != BUTTON_FUNCTION_ROLLER_DOWN;
      if (!useConfigMode || panelButton)
        btn->setOnLoadConfigType(Supla::Control::Button::OnLoadConfigType::LOAD_BUTTON_SETUP_ONLY);
      if (function == BUTTON_FUNCTION_LEGACY) {
        btn->setMulticlickTime(200);
        btn->setHoldTime(400);
        btn->repeatOnHoldEvery(35);
      }
      else if (function == BUTTON_FUNCTION_HVAC_MINUS || function == BUTTON_FUNCTION_HVAC_PLUS || function == BUTTON_FUNCTION_PANEL_MINUS ||
               function == BUTTON_FUNCTION_PANEL_PLUS) {
        btn->setHoldTime(500);
        btn->repeatOnHoldEvery(200);
      }
      else if (function == BUTTON_FUNCTION_HVAC_MODE) {
        btn->setHoldTime(1000);
      }
#ifdef SUPLA_OLED
      if (function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK) {
        btn->setButtonType(Supla::Control::Button::ButtonType::MONOSTABLE);
        btn->setMulticlickTime(0);
        if (function == BUTTON_FUNCTION_PANEL_OK) {
          btn->setHoldTime(1000);
          btn->repeatOnHoldEvery(0);
        }
        panelButtons[function - BUTTON_FUNCTION_PANEL_MINUS] = btn;
      }
#endif
      auto *at = new Supla::Control::ActionTrigger();
      at->getChannel()->setChannelNumber(channel);
      const uint8_t group = buttonConfig.group >= 1 && buttonConfig.group <= MAX_CONTROL_GROUPS ? buttonConfig.group : c.group;
      buttons[channel] = {group, btn, at, buttonConfig.function, dedicated};
    }
    return;
  }

  switch (c.type) {
    case CHANNEL_BUTTON:
      pullup = true;
      activeLow = true;
      break;

    case CHANNEL_BUTTON_INVERTED:
      pullup = true;
      activeLow = false;
      break;

    case CHANNEL_BUTTON_NOPULLUP:
      pullup = false;
      activeLow = true;
      break;

    case CHANNEL_BUTTON_INVERTED_NOPULLUP:
      pullup = false;
      activeLow = false;
      break;

    default:
      return;
  }

  if (buttons.size() >= MAX_BUTTON_CHANNELS)
    return;

  auto *btn = new Supla::Control::Button(c.gpio, pullup, activeLow);

  const auto function = getButtonFunction(c.gpio);
  const bool useConfigMode = (c.buttonType & BUTTON_CONFIG_DISABLED) == 0;
  const bool panelButton = function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK;
  //btn->dontUseOnLoadConfig();
  if (!useConfigMode || panelButton)
    btn->setOnLoadConfigType(Supla::Control::Button::OnLoadConfigType::LOAD_BUTTON_SETUP_ONLY);
  if (function == BUTTON_FUNCTION_LEGACY) {
    btn->setMulticlickTime(200);
    btn->setHoldTime(400);
    btn->repeatOnHoldEvery(35);
  }
  else if (function == BUTTON_FUNCTION_HVAC_MINUS || function == BUTTON_FUNCTION_HVAC_PLUS || function == BUTTON_FUNCTION_PANEL_MINUS ||
           function == BUTTON_FUNCTION_PANEL_PLUS) {
    btn->setHoldTime(500);
    btn->repeatOnHoldEvery(200);
  }
  else if (function == BUTTON_FUNCTION_HVAC_MODE) {
    btn->setHoldTime(1000);
  }

#ifdef SUPLA_OLED
  if (function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK) {
    btn->setButtonType(Supla::Control::Button::ButtonType::MONOSTABLE);
    btn->setMulticlickTime(0);
    if (function == BUTTON_FUNCTION_PANEL_OK) {
      btn->setHoldTime(1000);
      btn->repeatOnHoldEvery(0);
    }
    panelButtons[function - BUTTON_FUNCTION_PANEL_MINUS] = btn;
    // return;
  }
#endif

  auto *at = new Supla::Control::ActionTrigger();
  at->getChannel()->setChannelNumber(c.suplaChannelNumber);

  const bool dedicated = function != BUTTON_FUNCTION_LEGACY &&
                         function != BUTTON_FUNCTION_ROLLER_UP &&
                         function != BUTTON_FUNCTION_ROLLER_DOWN;
  buttons[c.suplaChannelNumber] = {c.group, btn, at, static_cast<uint8_t>(function), dedicated};
}
#endif

#ifdef SUPLA_LIMIT_SWITCH
void ChannelManager::processBinarySensor(const ChannelConfig &c) {
  bool pullup = true;
  bool activeLow = true;

  switch (c.type) {
    case CHANNEL_BINARY_SENSOR:
      pullup = true;
      activeLow = true;
      break;

    case CHANNEL_BINARY_SENSOR_INVERTED:
      pullup = true;
      activeLow = false;
      break;

    case CHANNEL_BINARY_SENSOR_NOPULLUP:
      pullup = false;
      activeLow = true;
      break;

    case CHANNEL_BINARY_SENSOR_INVERTED_NOPULLUP:
      pullup = false;
      activeLow = false;
      break;

    default:
      break;
  }

  auto *sensor = new Supla::Sensor::Binary(c.gpio, pullup, activeLow);

  sensor->setFilteringTimeMs(200, false);
  sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
}
#endif

// ======================================================================
//   LED / RGB / DIMMER
// ======================================================================

#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
void ChannelManager::processLed(const ChannelConfig &c) {
  auto &E = leds[c.suplaChannelNumber];
  E.index = c.group;
  E.suplaChannel = c.suplaChannelNumber;

  switch (c.type) {
#ifdef SUPLA_RGBW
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
#endif
#ifdef SUPLA_CCT
    case CHANNEL_CCT_WARM:
      E.warm = c.gpio;
      break;
    case CHANNEL_CCT_COLD:
      E.cold = c.gpio;
      break;
#endif
    default:
      break;
  }
}
#endif

void ChannelManager::processLedStatus(const ChannelConfig &c) {
  bool invert = (c.type == CHANNEL_LED_INVERTED);

  if (c.group == 1) {
    new Supla::Device::StatusLed(c.gpio, invert);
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
//   HVAC
// ======================================================================

#ifdef SUPLA_HVAC
void ChannelManager::processHvac(const ChannelConfig &c) {
  auto &entry = hvacs[c.suplaChannelNumber];
  entry.outputGpio = c.gpio;
  entry.thermometerChannel = findFirstThermometerChannel();
}

int16_t ChannelManager::findFirstThermometerChannel() const {
  for (uint8_t i = 0; i < config.channelCount; i++) {
#ifdef SUPLA_DS18B20
    if (config.channels[i].type == CHANNEL_DS18X20)
      return config.channels[i].suplaChannelNumber;
#endif
#ifdef SUPLA_DHT22
    if (config.channels[i].type == CHANNEL_DHT22)
      return config.channels[i].suplaChannelNumber;
#endif
  }

#ifdef SUPLA_I2C
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    const auto &sensor = config.i2cSensors[i];
    if (!sensor.enabled)
      continue;

    switch (sensor.type) {
#if defined(SUPLA_BMP180) || defined(SUPLA_BMP280) || defined(SUPLA_BME280)
      case I2C_SENSOR_BMP180:
      case I2C_SENSOR_BMP280:
      case I2C_SENSOR_BME280:
        return sensor.suplaChannelNumber;
#endif
      default:
        break;
    }
  }
#endif

  return -1;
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

#ifdef SUPLA_CSE7766
void ChannelManager::processCse7766(const ChannelConfig &c) {
  HardwareSerial &uart = DeviceUtils::getHardwareSerial(c.gpio, -1, CSE7766_BAUDRATE);

  auto *sensor = new Supla::Sensor::CSE_7766(uart);

  sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
}
#endif

// ======================================================================
//   INITIALIZATION
// ======================================================================

void ChannelManager::initializeAll() {
#ifdef SUPLA_RELAY
  initRelays();
#endif

#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
  initLeds();
#endif

#ifdef SUPLA_ROLLERSHUTTER
  initRollers();
#endif

#ifdef SUPLA_BUTTON
  initButtons();
#endif

#ifdef SUPLA_HVAC
  initHvacs();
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

#ifdef SUPLA_RELAY
void ChannelManager::initRelays() {
  for (auto &entry : relays) {
    auto &relayEntry = entry.second;

    bool highIsOn = !relayEntry.activeLow;

    auto *relay = new Supla::Control::Relay(relayEntry.relayGpio, highIsOn);
    relay->keepTurnOnDuration();
    relay->setDefaultStateRestore();
    relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
    relay->getChannel()->setChannelNumber(entry.first);

    relayEntry.ptr = relay;

    if (relayEntry.ledGpio != -1)
      new Supla::Control::PinStatusLed(relayEntry.relayGpio, relayEntry.ledGpio, relayEntry.ledInverted);
  }
}
#endif

#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
void ChannelManager::initLeds() {
  for (auto &ledEntry : leds) {
    auto &ledConfig = ledEntry.second;

#ifdef SUPLA_RGBW
    bool isRgbConfigured = (ledConfig.r >= 0 && ledConfig.g >= 0 && ledConfig.b >= 0);
    bool isRgbwConfigured = (ledConfig.w >= 0);
    bool isDimmerConfigured = (ledConfig.dim >= 0);

    if (isRgbConfigured && isRgbwConfigured) {
      ledConfig.ptr = new Supla::Control::RGBWLeds(ledConfig.r, ledConfig.g, ledConfig.b, ledConfig.w);
      ledConfig.ptr->setStep(1);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGBW;
    }
    else if (isRgbConfigured) {
      ledConfig.ptr = new Supla::Control::RGBLeds(ledConfig.r, ledConfig.g, ledConfig.b);
      ledConfig.ptr->setStep(1);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGB;
    }
    else if (isDimmerConfigured) {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
      ledConfig.ptr = new Esp32C3DimmerLeds(ledConfig.dim);
#else
      ledConfig.ptr = new Supla::Control::DimmerLeds(ledConfig.dim);
#endif
      ledConfig.ptr->setStep(1);
      ledConfig.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_W;
    }
#endif

#ifdef SUPLA_CCT
    bool isCctConfigured = (ledConfig.warm >= 0 && ledConfig.cold >= 0);

    if (isCctConfigured) {
      ledConfig.ptr = new Supla::Control::LightingPwmLeds(nullptr, ledConfig.warm, ledConfig.cold, -1, -1, -1);
      ledConfig.ptr->setStep(1);
      ledConfig.ctrlType = Supla::Control::LightingPwmBase::BUTTON_FOR_W;
    }
#endif

    if (ledConfig.ptr != nullptr)
      ledConfig.ptr->getChannel()->setChannelNumber(ledConfig.suplaChannel);
  }
}
#endif

#ifdef SUPLA_BUTTON
void ChannelManager::attachButtonToTargets(
    uint8_t group,
    uint8_t function,
    Supla::Control::Button *button,
    Supla::Control::ActionTrigger *actionTrigger) {
#ifdef SUPLA_RELAY
  for (auto &relayEntry : relays) {
    auto &relayConfig = relayEntry.second;
    if (relayConfig.index == group && relayConfig.ptr) {
      relayConfig.ptr->attach(button);
      actionTrigger->setRelatedChannel(relayConfig.ptr);
    }
  }
#endif
#ifdef SUPLA_ROLLERSHUTTER
  for (auto &rollerEntry : rollers) {
    auto &rollerConfig = rollerEntry.second;
    if (rollerConfig.index != group || !rollerConfig.ptr) continue;
    if (function == BUTTON_FUNCTION_ROLLER_UP)
      rollerConfig.ptr->attach(button, true, true);
    else if (function == BUTTON_FUNCTION_ROLLER_DOWN)
      rollerConfig.ptr->attach(button, false, true);
    else
      continue;
    actionTrigger->setRelatedChannel(rollerConfig.ptr);
  }
#endif
#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
  auto *rgbGroup = new Supla::Control::GroupButtonControlRgbw;
  uint8_t rgbGroupIndex = 0;
  for (auto &ledEntry : leds) {
    auto &ledConfig = ledEntry.second;
    if (ledConfig.index == group && ledConfig.ptr) {
      rgbGroup->addToGroup(ledConfig.ptr);
      rgbGroup->setButtonControlType(rgbGroupIndex++, ledConfig.ctrlType);
      actionTrigger->setRelatedChannel(ledConfig.ptr);
    }
  }
  rgbGroup->attach(button);
#endif
}

void ChannelManager::initButtons() {
  for (auto &buttonEntry : buttons) {
    auto &buttonConfig = buttonEntry.second;

    auto *button = buttonConfig.btn;
    auto *actionTrigger = buttonConfig.at;

    if (buttonConfig.dedicated)
      continue;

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

#ifdef SUPLA_ROLLERSHUTTER
    for (auto &rollerEntry : rollers) {
      auto &rollerConfig = rollerEntry.second;
      if (rollerConfig.index != buttonConfig.index || rollerConfig.ptr == nullptr)
        continue;
      if (buttonConfig.function == BUTTON_FUNCTION_ROLLER_UP)
        rollerConfig.ptr->attach(button, true, true);
      else if (buttonConfig.function == BUTTON_FUNCTION_ROLLER_DOWN)
        rollerConfig.ptr->attach(button, false, true);
      else
        continue;
      actionTrigger->setRelatedChannel(rollerConfig.ptr);
    }
#endif

    // --------------------------
    // RGB / DIMMER / RGBW GROUP
    // --------------------------
#if defined(SUPLA_RGBW) || defined(SUPLA_CCT)
    auto *rgbGroup = new Supla::Control::GroupButtonControlRgbw;
    uint8_t rgbGroupIndex = 0;

    for (auto &ledEntry : leds) {
      auto &ledConfig = ledEntry.second;

      bool sameGroup = (ledConfig.index == buttonConfig.index);
      bool initialized = (ledConfig.ptr != nullptr);

      if (sameGroup && initialized) {
        rgbGroup->addToGroup(ledConfig.ptr);
        rgbGroup->setButtonControlType(rgbGroupIndex++, ledConfig.ctrlType);
        actionTrigger->setRelatedChannel(ledConfig.ptr);
      }
    }
        rgbGroup->attach(button);

#endif  // SUPLA_RGBW
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
    Supla::IoExpander::attachButtonToTargets(
        buttonConfig.index, buttonConfig.function, button, actionTrigger);
#endif
  }
}
#endif  // SUPLA_BUTTON

#ifdef SUPLA_ROLLERSHUTTER
void ChannelManager::initRollers() {
  for (auto &kv : rollers) {
    auto &rs = kv.second;

    if (rs.relayUpPin == 0xFF || rs.relayDownPin == 0xFF)
      continue;

    auto *ptr = new Supla::Control::RollerShutter(rs.relayUpPin, rs.relayDownPin, false);
    ptr->addTiltFunctions();
    ptr->getChannel()->setChannelNumber(rs.suplaChannel);
    rs.ptr = ptr;
  }
}
#endif

#ifdef SUPLA_HVAC
void ChannelManager::initHvacs() {
  for (auto &entry : hvacs) {
    auto &hvacConfig = entry.second;
    if (hvacConfig.outputGpio < 0)
      continue;

    auto *output = new Supla::Control::InternalPinOutput(hvacConfig.outputGpio);
    auto *hvac = new Supla::Control::HvacBase(output);
    hvac->getChannel()->setChannelNumber(entry.first);
    hvac->setHeatingAndCoolingSupported(true);
    hvac->setTemperatureRoomMin(500);
    hvac->setTemperatureRoomMax(3500);
    hvac->setTemperatureHisteresis(40);
    hvac->setTemperatureComfort(2100);

    if (hvacConfig.thermometerChannel >= 0)
      hvac->setMainThermometerChannelNo(hvacConfig.thermometerChannel);

    new Supla::Html::HvacParameters(hvac);
    hvacConfig.ptr = hvac;
  }
}
#endif

#ifdef SUPLA_BUTTON
Supla::Control::Button *ChannelManager::getButtonByChannelNumber(uint8_t channelNumber) const {
  for (const auto &entry : buttons) {
    if (entry.first == channelNumber)
      return entry.second.btn;
  }
  return nullptr;
}
#endif

#ifdef SUPLA_HVAC
Supla::Control::HvacBase *ChannelManager::getHvacByChannelNumber(uint8_t channelNumber) const {
  for (const auto &entry : hvacs) {
    if (entry.first == channelNumber)
      return entry.second.ptr;
  }
  return nullptr;
}
#endif

#ifdef SUPLA_PZEM
void ChannelManager::initPzem() {
  if (pzem.rx < 0 || pzem.tx < 0)
    return;

  Supla::Sensor::PZEMv3 *sensor = nullptr;

#if defined(ESP32)
  auto &serial = DeviceUtils::getHardwareSerial(pzem.rx, pzem.tx, PZEM_BAUD_RATE, SERIAL_8N1);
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
  }
}
#endif

#ifdef SUPLA_I2C
void ChannelManager::initI2C() {
  if (sdaPin < 0 || sclPin < 0)
    return;

  Wire.begin(sdaPin, sclPin);

#ifdef SUPLA_I2C_SENSOR_UI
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

#ifdef SUPLA_BH1750
      case I2C_SENSOR_BH1750: {
        auto *s = new Supla::Sensor::Bh1750(desc->address);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif

#ifdef SUPLA_OLED
      case I2C_OLED:
        new SuplaOled(sdaPin, sclPin);
        break;
#endif
      case I2C_SENSOR_NONE:
        break;

      default:
        break;
    }
  }
#endif
}
#endif
