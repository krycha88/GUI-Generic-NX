// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "channel_manager.h"
#ifdef SUPLA_SDM
#include "../sensor/sdm.h"
#endif
#include "../display/tm1621.h"
#include "../sensor/wts01.h"
#ifdef SUPLA_VL53L0X
#include "../sensor/Vl53l0xSensor.h"
#endif
#ifdef SUPLA_ULTRASONIC
#include "../sensor/UltrasonicSensor.h"
#endif
#include "../io_expander/io_expander.h"
#ifdef SUPLA_OLED
#include "../display/oled.h"
#endif
#ifdef SUPLA_TFT_ILI9341
#include "../display/tft_ili9341.h"
#endif
#include "../sensor/i2c_sensor_parameter.h"
#ifdef SUPLA_CALCULATED_SENSORS
#include "../sensor/calculated_sensors.h"
#endif
#include "channel_manager_config.h"
#if defined(SUPLA_LOCAL_ACTION_TARGETS) || defined(SUPLA_BUTTON_LOCKS)
#include "../language/language.h"
#include <supla/channels/channel.h>
#endif
#ifdef SUPLA_BUTTON_LOCKS
#include "../html/web_message.h"
#include <supla/control/virtual_relay.h>
#endif
#ifdef SUPLA_IMPULSE_COUNTER
#include <supla/sensor/impulse_counter.h>
#endif
#ifdef SUPLA_DS1307
#include "ds1307_clock.h"
#endif
#ifdef SUPLA_WS2812_STATUS_LED
#include "ws2812_status_led.h"
#endif
#include "device_utils.h"
#include "storage.h"
#include "output_startup.h"
#include "lighting_settings.h"
#ifdef SUPLA_VIRTUAL_RELAY
#include "virtual_relays.h"
#endif
#ifdef SUPLA_WAKE_ON_LAN
#include "wake_on_lan.h"
#endif
#include "resistor_ladder_input.h"
#ifdef SUPLA_BUTTON
#include <supla/storage/config.h>

namespace {
void configureButtonTiming(Supla::Control::Button *button, ButtonFunction function) {
  if (function == BUTTON_FUNCTION_LEGACY) {
    button->setMulticlickTime(200);
    button->setHoldTime(400);
    button->repeatOnHoldEvery(35);
  }
#ifdef SUPLA_ROLLERSHUTTER
  else if ((function == BUTTON_FUNCTION_ROLLER_UP || function == BUTTON_FUNCTION_ROLLER_DOWN) && button->isMonostable()) {
    button->setMulticlickTime(300);
    button->setHoldTime(700);
  }
#endif
  else if (function == BUTTON_FUNCTION_HVAC_MINUS || function == BUTTON_FUNCTION_HVAC_PLUS || function == BUTTON_FUNCTION_PANEL_MINUS ||
           function == BUTTON_FUNCTION_PANEL_PLUS) {
    button->setHoldTime(500);
    button->repeatOnHoldEvery(200);
  }
  else if (function == BUTTON_FUNCTION_HVAC_MODE) {
    button->setHoldTime(1000);
  }
}

void configureConfigGesture(Supla::Control::Button *button) {
  button->setOnLoadConfigType(Supla::Control::Button::OnLoadConfigType::LOAD_BUTTON_SETUP_ONLY);
  auto cfg = Supla::Storage::ConfigInstance();
  uint8_t hold = 0;
  if (button->isCentral())
    return;
  if (cfg && cfg->getUInt8("cfg_hold", &hold) && hold == 1) {
    button->dontUseOnLoadConfig();
    button->setHoldTime(5000);
    button->addAction(Supla::ENTER_CONFIG_MODE, &SuplaDevice, Supla::ON_HOLD, true);
    button->repeatOnHoldEvery(0);
  } else {
    button->addAction(Supla::ENTER_CONFIG_MODE, &SuplaDevice, Supla::ON_CLICK_10, true);
  }
  button->addAction(Supla::LEAVE_CONFIG_MODE_AND_RESET, &SuplaDevice, Supla::ON_CLICK_1, true);
  button->addAction(Supla::LEAVE_CONFIG_MODE_AND_RESET, &SuplaDevice, Supla::ON_LONG_CLICK_1, true);
}
}
#endif
#ifdef SUPLA_OUTPUT_PROTECTION
#include "output_protection.h"
#endif

#include <HardwareSerial.h>
#ifdef SUPLA_ADC_INPUT
#include "../sensor/AdcPin.h"
#endif
#ifdef SUPLA_NTC10K
#include "../sensor/Ntc10kThermometer.h"
#endif
#ifdef SUPLA_ACS758
#include "../sensor/ACS758.h"
#endif

#ifdef SUPLA_HVAC
#include "../html/settings_views.h"
#endif

#ifdef SUPLA_RELAY
#include "light_relay.h"
#include <supla/auto_lock.h>

namespace {
class RelayStatusLed : public Supla::Device::StatusLed {
 public:
  RelayStatusLed(uint8_t gpio, bool inverted, Supla::Io::IoPin relayPin)
      : Supla::Device::StatusLed(gpio, inverted), relayPin(relayPin) {}

  void iterateAlways() override {
    Supla::Device::StatusLed::iterateAlways();
    Supla::AutoLock autoLock(mutex);
    const int status = SuplaDevice.getCurrentStatus();
    const bool ready = status == STATUS_REGISTERED_AND_READY ||
                       status == STATUS_OFFLINE_MODE ||
                       status == STATUS_SUPLA_PROTOCOL_DISABLED;
    if (ready && (currentSequence == Supla::REGISTERED_AND_READY ||
                  (ledMode == Supla::LED_ALWAYS_OFF &&
                   currentSequence != Supla::CUSTOM_SEQUENCE))) {
      const bool on = relayPin.isSet() && relayPin.readActive();
      onDuration = on ? 1000 : 0;
      offDuration = on ? 0 : 1000;
      updatePin();
    }
  }

 private:
  Supla::Io::IoPin relayPin;
};
}
#endif

// ======================================================================
//   1. PROCESS CHANNELS
// ======================================================================

void ChannelManager::processAllChannels(const ChannelConfig channels[], uint8_t count) {
#ifdef SUPLA_VIRTUAL_RELAY
  VirtualRelays::load();
#endif
#ifdef SUPLA_CALCULATED_SENSORS
  CalculatedSensors::load();
#endif
#ifdef SUPLA_WAKE_ON_LAN
  WakeOnLan::load();
#endif
  (void)channels;
#ifdef SUPLA_RGBW
  bool lightingChanged = false;
#endif
  for (uint8_t i = 0; i < count; i++) {
    auto &c = config.channels[i];
    if (c.gpio < 0)
      continue;

    switch (c.type) {
#ifdef SUPLA_BUTTON
      case CHANNEL_BUTTON:
      case CHANNEL_BUTTON_RESISTOR_LADDER:
        processButton(c);
        break;
#endif

#ifdef SUPLA_RELAY
      case CHANNEL_RELAY:
        processRelay(c);
        break;
#endif

#ifdef SUPLA_RELAY
      case CHANNEL_LED:
        processLedStatus(c);
        break;
#endif

      case CHANNEL_STATUS_LED:
#ifdef SUPLA_WS2812_STATUS_LED
      case CHANNEL_STATUS_LED_WS2812:
#endif
        processStatusLed(c);
        break;

#ifdef SUPLA_LIMIT_SWITCH
      case CHANNEL_BINARY_SENSOR:
        processBinarySensor(c);
        break;
#endif

#ifdef SUPLA_IMPULSE_COUNTER
      case CHANNEL_IMPULSE_COUNTER: {
        if (!isImpulseCounterGpio(c.gpio) ||
            !isSuplaChannelRangeAvailable(c.suplaChannelNumber, 1, &c))
          break;
#ifdef ARDUINO_ARCH_ESP8266
        const bool pullup = c.usesPullup() && c.gpio != 16;
#else
        const bool pullup = c.usesPullup() && digitalPinCanOutput(c.gpio);
#endif
        auto *counter = new Supla::Sensor::ImpulseCounter(c.gpio, c.isInverted(), pullup);
        counter->getChannel()->setChannelNumber(c.suplaChannelNumber);
        break;
      }
#endif

#ifdef SUPLA_RGBW
      case CHANNEL_RGB_R:
      case CHANNEL_RGB_G:
      case CHANNEL_RGB_B:
      case CHANNEL_CCT_WARM:
      case CHANNEL_CCT_COLD:
        lightingChanged |= processLed(c);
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
      case CHANNEL_PZEM_RX_3PHASE:
      case CHANNEL_PZEM_TX_3PHASE:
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

#ifdef SUPLA_ACS758
      case CHANNEL_ACS758_DC:
      case CHANNEL_ACS758_AC:
        if (Supla::Sensor::ACS758::isAdcPin(c.gpio)) {
          auto *sensor = new Supla::Sensor::ACS758(c.gpio, c.type == CHANNEL_ACS758_AC);
          sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
        }
        break;
#endif

#ifdef SUPLA_ADC
      case CHANNEL_ADC:
        Adc::begin(c);
        break;
#endif
#ifdef SUPLA_NTC10K
      case CHANNEL_NTC10K: {
        if (!Adc::validPin(c.gpio) ||
            !isSuplaChannelRangeAvailable(c.suplaChannelNumber, 1, &c)) break;
        auto *sensor = new Supla::Sensor::Ntc10kThermometer(c.gpio);
        sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
        break;
      }
#endif

#ifdef SUPLA_DS18B20
      case CHANNEL_DS18X20:
        processDs18(c);
        break;
#endif

#ifdef SUPLA_THERMOCOUPLE
      case CHANNEL_MAX6675_CS:
      case CHANNEL_MAX31855_CS:
      case CHANNEL_MAX31856_CS: {
        const int8_t clock = getChannelGpio(CHANNEL_SPI_SCK, 1);
        const int8_t miso = getChannelGpio(CHANNEL_SPI_MISO, 1);
        const int8_t mosi = getChannelGpio(CHANNEL_SPI_MOSI, 1);
        if (clock < 0 || miso < 0 ||
            (c.type == CHANNEL_MAX31856_CS && mosi < 0) ||
            !Supla::Sensor::Thermocouple::validGpio(c.type, c.gpio) ||
            !Supla::Sensor::Thermocouple::validGpio(CHANNEL_SPI_SCK, clock) ||
            !Supla::Sensor::Thermocouple::validGpio(CHANNEL_SPI_MISO, miso) ||
            (c.type == CHANNEL_MAX31856_CS &&
             !Supla::Sensor::Thermocouple::validGpio(CHANNEL_SPI_MOSI, mosi)) ||
            !isSuplaChannelRangeAvailable(c.suplaChannelNumber, 1, &c)) {
          SUPLA_LOG_WARNING("Thermocouple GPIO %d: incomplete SPI pins or channel conflict", c.gpio);
          break;
        }
        auto *sensor = new Supla::Sensor::Thermocouple(
            c.type, c.gpio, clock, miso, mosi);
        sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
        break;
      }
#endif
#ifdef SUPLA_DHT22
      case CHANNEL_DHT22:
        processDht(c);
        break;
#endif
#ifdef SUPLA_SI7021_SONOFF
      case CHANNEL_SI7021_SONOFF: {
        if (!isSuplaChannelRangeAvailable(c.suplaChannelNumber, 1, &c)) break;
        auto *sensor = new Supla::Sensor::Si7021Sonoff(c.gpio);
        sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
        break;
      }
#endif

#ifdef SUPLA_HVAC
      case CHANNEL_HVAC:
        processHvac(DeviceIo::resolveIoPin(c.gpio, c.isInverted()),
                    c.suplaChannelNumber);
        break;
#endif

#ifdef SUPLA_I2C
      case CHANNEL_I2C_SCL:
        if (c.group == 1) sclPin = c.gpio;
        break;

      case CHANNEL_I2C_SDA:
        if (c.group == 1) sdaPin = c.gpio;
        break;
#endif

      default:
        break;
    }
  }
#ifdef SUPLA_RGBW
  if (lightingChanged) saveChannels();
#endif
}

// ======================================================================
//   RELAY
// ======================================================================

#ifdef SUPLA_RELAY
void ChannelManager::processRelay(const ChannelConfig &c) {
  if (relays.full() && relays.find(c.suplaChannelNumber) == relays.end()) {
    SUPLA_LOG_WARNING("Relay map full, skipping channel %u", c.suplaChannelNumber);
    return;
  }
  auto &relayEntry = relays[c.suplaChannelNumber];
  relayEntry.index = c.group;
  relayEntry.relayGpio = c.gpio;
  relayEntry.activeLow = !c.isInverted();
}
#endif

// ======================================================================
//   BUTTON
// ======================================================================

#ifdef SUPLA_BUTTON
void ChannelManager::processButton(const ChannelConfig &c) {
  bool pullup = c.usesPullup();
  bool activeLow = !c.isInverted();  // ESP default: przycisk active LOW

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
      const bool dedicated = function != BUTTON_FUNCTION_LEGACY &&
                             function != BUTTON_FUNCTION_ROLLER_UP &&
                             function != BUTTON_FUNCTION_ROLLER_DOWN;
      if (!useConfigMode || panelButton)
        btn->setOnLoadConfigType(Supla::Control::Button::OnLoadConfigType::LOAD_BUTTON_SETUP_ONLY);
      configureButtonTiming(btn, function);
#ifdef SUPLA_DISPLAY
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
      if (useConfigMode && !panelButton)
        configureConfigGesture(btn);
      auto *at = new Supla::Control::ActionTrigger();
      at->getChannel()->setChannelNumber(channel);
      const uint8_t group = buttonConfig.group >= 1 && buttonConfig.group <= MAX_CONTROL_GROUPS ? buttonConfig.group : c.group;
      buttons[channel] = {group, btn, at, buttonConfig.function, dedicated};
    }
    return;
  }

  if (c.type != CHANNEL_BUTTON)
    return;

  if (buttons.size() >= MAX_BUTTON_CHANNELS)
    return;

  auto *btn = new Supla::Control::Button(c.gpio, pullup, activeLow);
  const uint8_t buttonType = c.buttonType & BUTTON_TYPE_MASK;
  btn->setButtonType(static_cast<Supla::Control::Button::ButtonType>(buttonType));

  const auto function = getButtonFunction(c.gpio);
  const bool useConfigMode = (c.buttonType & BUTTON_CONFIG_DISABLED) == 0;
  const bool panelButton = function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK;
  //btn->dontUseOnLoadConfig();
  if (!useConfigMode || panelButton)
    btn->setOnLoadConfigType(Supla::Control::Button::OnLoadConfigType::LOAD_BUTTON_SETUP_ONLY);
  configureButtonTiming(btn, function);

#ifdef SUPLA_DISPLAY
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

#ifdef SUPLA_STAIRCASE_BUTTON
  if (function == BUTTON_FUNCTION_STAIRCASE) {
    btn->dontUseOnLoadConfig();
    btn->setButtonType(Supla::Control::Button::ButtonType::MONOSTABLE);
    btn->setMulticlickTime(200);
    btn->setHoldTime(2000);
  } else
#endif
  if (useConfigMode && !panelButton)
    configureConfigGesture(btn);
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
  const bool pullup = c.usesPullup();
  const bool activeLow = !c.isInverted();

  auto *sensor = new Supla::Sensor::Binary(c.gpio, pullup, activeLow);

  sensor->setFilteringTimeMs(200, false);
  sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
}
#endif

// ======================================================================
//   LED / RGB / DIMMER
// ======================================================================

#ifdef SUPLA_RGBW
bool ChannelManager::processLed(ChannelConfig &c) {
  uint8_t channel = c.suplaChannelNumber;
  const auto led = leds.find(channel);
  if (led != leds.end() && (led->second.index != c.group ||
      (c.type == CHANNEL_CCT_WARM && led->second.warm >= 0))) {
    channel = assignGroupedSuplaChannel(c.group, BASE_RGBW, CHANNEL_NONE, nullptr, nullptr, &c);
    if (channel == 0xFF) return false;
  }
  if (leds.full() && leds.find(channel) == leds.end()) {
    SUPLA_LOG_WARNING("LED map full, skipping group %u", c.group);
    return false;
  }
  auto &E = leds[channel];
  E.index = c.group;
  E.suplaChannel = channel;

  switch (c.type) {
    case CHANNEL_RGB_R:
      E.r = c.gpio;
      break;
    case CHANNEL_RGB_G:
      E.g = c.gpio;
      break;
    case CHANNEL_RGB_B:
      E.b = c.gpio;
      break;
    case CHANNEL_CCT_WARM:
      E.warm = c.gpio;
      break;
    case CHANNEL_CCT_COLD:
      E.cold = c.gpio;
      break;
    default:
      break;
  }
  if (channel == c.suplaChannelNumber) return false;
  c.suplaChannelNumber = channel;
  return true;
}
#endif

void ChannelManager::processLedStatus(const ChannelConfig &c) {
  bool invert = c.isInverted();

  if (c.group == 1) {
    bool hasDedicatedStatusLed = false;
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      if (config.channels[i].type == CHANNEL_STATUS_LED
#ifdef SUPLA_WS2812_STATUS_LED
          || config.channels[i].type == CHANNEL_STATUS_LED_WS2812
#endif
      ) {
        hasDedicatedStatusLed = true;
        break;
      }
    }
    if (!hasDedicatedStatusLed) {
#ifdef SUPLA_RELAY
      for (uint8_t i = 0; i < config.channelCount; ++i) {
        const auto &channel = config.channels[i];
        if (channel.type == CHANNEL_RELAY &&
            channel.group == c.group && channel.gpio >= 0) {
          new RelayStatusLed(c.gpio, invert,
                             DeviceIo::resolveIoPin(
                                 channel.gpio, channel.isInverted()));
          return;
        }
      }
#endif
      new Supla::Device::StatusLed(c.gpio, invert);
    }
  }

#ifdef SUPLA_RELAY
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channel.type == CHANNEL_RELAY && channel.group == c.group) {
      if (relays.full() && relays.find(channel.suplaChannelNumber) == relays.end()) {
        SUPLA_LOG_WARNING("Relay map full, skipping LED for channel %u", channel.suplaChannelNumber);
        break;
      }
      auto &relay = relays[channel.suplaChannelNumber];
      relay.ledGpio = c.gpio;
      relay.ledInverted = invert;
      break;
    }
  }
#endif
}

void ChannelManager::processStatusLed(const ChannelConfig &c) {
#ifdef SUPLA_WS2812_STATUS_LED
  if (c.type == CHANNEL_STATUS_LED_WS2812) {
    static Ws2812StatusLedIo io;
    new Supla::Device::StatusLed(&io, c.gpio);
    return;
  }
#endif
  new Supla::Device::StatusLed(c.gpio, c.isInverted());
}

// ======================================================================
//   ROLLER SHUTTER
// ======================================================================

#ifdef SUPLA_ROLLERSHUTTER
void ChannelManager::processRoller(const ChannelConfig &c) {
  if (rollers.full() && rollers.find(c.group) == rollers.end()) {
    SUPLA_LOG_WARNING("Roller map full, skipping group %u", c.group);
    return;
  }
  auto &rs = rollers[c.group];
  rs.index = c.group;

  switch (c.type) {
    case CHANNEL_ROLLER_SHUTTER_MOTOR_UP:
      rs.relayUpPin = c.gpio;
      rs.relayUpActiveHigh = c.isInverted();
      rs.suplaChannel = c.suplaChannelNumber;
      break;

    case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN:
      rs.relayDownPin = c.gpio;
      rs.relayDownActiveHigh = c.isInverted();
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
NxMultiDsHandler *NxMultiDsHandler::head = nullptr;

void ChannelManager::processDs18(const ChannelConfig &c) {
  if (!isSuplaChannelRangeAvailable(c.suplaChannelNumber, MULTI_DS_MAX_DEVICES_COUNT, &c)) {
    SUPLA_LOG_WARNING("DS18B20 GPIO %d: channel conflict", c.gpio);
    return;
  }
  new NxMultiDsHandler(&SuplaDevice, c.gpio, c.suplaChannelNumber);
}
#endif

// ======================================================================
//   HVAC
// ======================================================================

#ifdef SUPLA_HVAC
void ChannelManager::processHvac(Supla::Io::IoPin output, uint8_t channel) {
  if (!output.isSet()) {
    SUPLA_LOG_ERROR("HVAC channel %u: output unavailable; disabled", channel);
    return;
  }
  if (hvacs.full() && hvacs.find(channel) == hvacs.end()) {
    SUPLA_LOG_WARNING("HVAC map full, skipping channel %u", channel);
    return;
  }
  auto &entry = hvacs[channel];
  if (entry.output) {
    SUPLA_LOG_ERROR("HVAC channel %u: duplicate output", channel);
    return;
  }
  entry.output = new Supla::Control::InternalPinOutput(output);
  entry.thermometerChannel = findFirstThermometerChannel();
}

int16_t ChannelManager::findFirstThermometerChannel() const {
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const auto &channel = config.channels[i];
    const auto base = getFunctionByType(channel.type).base;
    if (base == BASE_TEMP || base == BASE_TEMP_HUMID)
      return channel.suplaChannelNumber;
  }

#ifdef SUPLA_I2C
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    const auto &sensor = config.i2cSensors[i];
    if (!sensor.enabled)
      continue;

    switch (sensor.type) {
#ifdef SUPLA_TMP102
      case I2C_SENSOR_TMP102:
        return sensor.suplaChannelNumber;
#endif
#ifdef SUPLA_LM75
      case I2C_SENSOR_LM75:
        return sensor.suplaChannelNumber;
#endif
#if defined(SUPLA_BMP180) || defined(SUPLA_BMP280) || defined(SUPLA_BME280)
      case I2C_SENSOR_BMP180:
      case I2C_SENSOR_BMP280:
      case I2C_SENSOR_BME280:
        return sensor.suplaChannelNumber;
#endif
#ifdef SUPLA_SHT4X
      case I2C_SENSOR_SHT4X:
        return sensor.suplaChannelNumber;
#endif
#ifdef SUPLA_SHT3X
      case I2C_SENSOR_SHT3X:
        return sensor.suplaChannelNumber;
#endif
#ifdef SUPLA_AHT10
      case I2C_SENSOR_AHT10:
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

  if (c.type == CHANNEL_PZEM_RX || c.type == CHANNEL_PZEM_RX_3PHASE) {
    pzem.rx = c.gpio;
    pzem.rxThreePhase = c.type == CHANNEL_PZEM_RX_3PHASE;
  }

  if (c.type == CHANNEL_PZEM_TX || c.type == CHANNEL_PZEM_TX_3PHASE) {
    pzem.tx = c.gpio;
    pzem.txThreePhase = c.type == CHANNEL_PZEM_TX_3PHASE;
  }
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
  if (!isSuplaChannelRangeAvailable(c.suplaChannelNumber, 1, &c)) return;
#ifdef ARDUINO_ARCH_ESP32
  constexpr auto format = SERIAL_8E1;
#else
  constexpr auto format = SERIAL_8N1;
#endif
  auto *uart = DeviceUtils::requestHardwareSerial(CHANNEL_CSE7766_RX, c.gpio,
                                                 -1, CSE7766_BAUDRATE, format);
  if (!uart) return;

  auto *sensor = new Supla::Sensor::CSE_7766(*uart);
#ifdef ARDUINO_ARCH_ESP32
  // The CSE7766 constructor reopens the port with Arduino's default 8N1.
  uart->begin(CSE7766_BAUDRATE, format, c.gpio, -1);
#endif

  sensor->getChannel()->setChannelNumber(c.suplaChannelNumber);
}
#endif

// ======================================================================
//   INITIALIZATION
// ======================================================================

#ifdef SUPLA_WTS01
static void initWts01() {
  const ChannelConfig *rx = nullptr;
  const ChannelConfig *power = nullptr;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channel.type != CHANNEL_WTS01_RX && channel.type != CHANNEL_WTS01_POWER) continue;
    auto &role = channel.type == CHANNEL_WTS01_RX ? rx : power;
    if (role || !Supla::Sensor::Wts01::validGpio(channel.type, channel.gpio)) {
      SUPLA_LOG_ERROR("WTS01: invalid or repeated GPIO assignment");
      return;
    }
    role = &channel;
  }
  if (!rx) return;
  if ((power && power->gpio == rx->gpio) ||
      !isSuplaChannelRangeAvailable(rx->suplaChannelNumber, 1, rx)) {
    SUPLA_LOG_ERROR("WTS01: conflicting GPIO or channel");
    return;
  }
  auto *uart = DeviceUtils::requestHardwareSerial(CHANNEL_WTS01_RX, rx->gpio, -1,
                                                 9600, SERIAL_8N1);
  if (!uart) return;
  if (power) {
    pinMode(power->gpio, OUTPUT);
    digitalWrite(power->gpio, HIGH);
  }
  auto *sensor = new Supla::Sensor::Wts01(*uart);
  sensor->getChannel()->setChannelNumber(rx->suplaChannelNumber);
}
#endif

void ChannelManager::initializeAll() {
#ifdef SUPLA_RELAY
  initRelays();
#endif

#ifdef SUPLA_RGBW
  initLeds();
#endif

#ifdef SUPLA_ROLLERSHUTTER
  initRollers();
#endif

#if defined(SUPLA_BUTTON) && !defined(SUPLA_VIRTUAL_RELAY)
  initButtons();
#endif

#ifdef SUPLA_WTS01
  initWts01();
#endif
#ifdef SUPLA_TM1621
  Tm1621::begin();
#endif
#ifdef SUPLA_HVAC
  initHvacs();
#endif

#ifdef SUPLA_PZEM
  initPzem();
#endif
#ifdef SUPLA_SDM
  Sdm::begin();
#endif

#ifdef SUPLA_HLW8012
  initHlw8012();
#endif

#ifdef SUPLA_CSE7761
  initCse7761();
#endif
#ifdef SUPLA_BL0939
  initBl0939();
#endif
#ifdef SUPLA_BL0942
  initBl0942();
#endif

#ifdef SUPLA_I2C
  initI2C();
#endif
#ifdef SUPLA_ADE7953
  initAde7953();
#endif
#ifdef SUPLA_VIRTUAL_RELAY
  VirtualRelays::initialize();
#ifdef SUPLA_BUTTON
  initButtons();
#endif
#endif
#ifdef SUPLA_WAKE_ON_LAN
  WakeOnLan::initialize();
#endif
#ifdef SUPLA_ULTRASONIC
  Ultrasonic::begin();
#endif
#ifdef SUPLA_TFT_ILI9341
  if (TftIli9341::isSupported(oledConfig.type))
    new TftIli9341;
#endif
}

#ifdef SUPLA_CSE7761
void ChannelManager::initCse7761() {
  const ChannelConfig *rx = nullptr;
  const ChannelConfig *tx = nullptr;
  bool conflict = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &c = config.channels[i];
    if (c.gpio < 0) continue;
    const auto type = c.type;
    if (type == CHANNEL_CSE7761_RX || type == CHANNEL_CSE7761_RX_DUAL_R3 ||
        type == CHANNEL_CSE7761_RX_POWCT) {
      if (rx) conflict = true;
      rx = &c;
    } else if (type == CHANNEL_CSE7761_TX) {
      if (tx) conflict = true;
      tx = &c;
    }
  }
  if (!rx && !tx) return;
  if (!rx || !tx || conflict) {
    SUPLA_LOG_ERROR("CSE7761: require exactly one RX/TX pair");
    return;
  }
  const uint8_t first = rx->suplaChannelNumber;
  if (!isSuplaChannelRangeAvailable(first, getReservedChannelSpan(rx->type), rx)) {
    SUPLA_LOG_ERROR("CSE7761: unavailable SUPLA channel range");
    return;
  }
#if defined(ARDUINO_ARCH_ESP8266)
  auto *uart = DeviceUtils::createSoftwareSerial(rx->gpio, tx->gpio, 38400,
                                                SWSERIAL_8E1);
#else
  auto *uart = DeviceUtils::requestHardwareSerial(CHANNEL_CSE7761_RX, rx->gpio,
                                                 tx->gpio, 38400, SERIAL_8E1);
#endif
  if (!uart) return;
  const bool powCt = rx->type == CHANNEL_CSE7761_RX_POWCT;
  auto *inputA = new Supla::Sensor::CSE7761Meter;
  auto *inputB = powCt ? nullptr : new Supla::Sensor::CSE7761Meter;
  inputA->getChannel()->setChannelNumber(first);
  if (inputB) inputB->getChannel()->setChannelNumber(first + 1);
  auto *monitor = new Supla::Sensor::CSE_7761(*uart, inputA, inputB, powCt);
  monitor->setConsumptionOnly(rx->type == CHANNEL_CSE7761_RX_DUAL_R3);
}
#endif

#ifdef SUPLA_BL0939
void ChannelManager::initBl0939() {
  const ChannelConfig *rx = nullptr;
  const ChannelConfig *tx = nullptr;
  bool conflict = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &c = config.channels[i];
    if (c.gpio < 0) continue;
    const auto type = c.type;
    if (type == CHANNEL_BL0939_RX) {
      if (rx) conflict = true;
      rx = &c;
    } else if (type == CHANNEL_BL0939_TX) {
      if (tx) conflict = true;
      tx = &c;
    }
  }
  if (!rx && !tx) return;
  if (!rx || !tx || conflict || rx->gpio == tx->gpio) {
    SUPLA_LOG_ERROR("BL0939: require exactly one RX/TX pair");
    return;
  }
  if (!isSuplaChannelRangeAvailable(rx->suplaChannelNumber, 2, rx)) {
    SUPLA_LOG_ERROR("BL0939: unavailable SUPLA channel");
    return;
  }
#if defined(ARDUINO_ARCH_ESP8266)
  auto *uart = DeviceUtils::createSoftwareSerial(rx->gpio, tx->gpio, 4800,
                                                SWSERIAL_8N2);
#else
  auto *uart = DeviceUtils::requestHardwareSerial(CHANNEL_BL0939_RX, rx->gpio,
                                                 tx->gpio, 4800, SERIAL_8N2);
#endif
  if (!uart) return;
  auto *inputA = new Supla::Sensor::BL0939Meter;
  auto *inputB = new Supla::Sensor::BL0939Meter;
  inputA->getChannel()->setChannelNumber(rx->suplaChannelNumber);
  inputB->getChannel()->setChannelNumber(rx->suplaChannelNumber + 1);
  new Supla::Sensor::BL0939(*uart, inputA, inputB);
}
#endif

#ifdef SUPLA_BL0942
void ChannelManager::initBl0942() {
  const ChannelConfig *rx = nullptr;
  const ChannelConfig *tx = nullptr;
  bool conflict = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &c = config.channels[i];
    if (c.gpio < 0) continue;
    const auto type = c.type;
    if (type == CHANNEL_BL0942_RX) {
      if (rx) conflict = true;
      rx = &c;
    } else if (type == CHANNEL_BL0942_TX) {
      if (tx) conflict = true;
      tx = &c;
    }
  }
  if (!rx && !tx) return;
  if (!rx || !tx || conflict || rx->gpio == tx->gpio) {
    SUPLA_LOG_ERROR("BL0942: require exactly one RX/TX pair");
    return;
  }
  if (!isSuplaChannelRangeAvailable(rx->suplaChannelNumber, 1, rx)) {
    SUPLA_LOG_ERROR("BL0942: unavailable SUPLA channel");
    return;
  }
  Supla::Sensor::BL0942::begin(*rx, *tx);
}
#endif

#ifdef SUPLA_ADE7953
void ChannelManager::initAde7953() {
  const ChannelConfig *irq = nullptr;
  const ChannelConfig *reset = nullptr;
  bool conflict = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &c = config.channels[i];
    if (c.gpio < 0) continue;
    const auto type = c.type;
    if (type == CHANNEL_ADE7953_IRQ) {
      if (irq) conflict = true;
      irq = &c;
    }
    else if (type == CHANNEL_ADE7953_RST) {
      if (reset) conflict = true;
      reset = &c;
    }
  }
  if (!irq && !reset) return;
  if (!irq || conflict || irq->group != 3) {
    SUPLA_LOG_ERROR("ADE7953: require one IRQ model 3 GPIO");
    return;
  }
  if (sdaPin < 0 || sclPin < 0) {
    SUPLA_LOG_ERROR("ADE7953: primary I2C SDA/SCL GPIOs are required");
    return;
  }
  if (!isSuplaChannelRangeAvailable(irq->suplaChannelNumber, 2, irq)) {
    SUPLA_LOG_ERROR("ADE7953: unavailable SUPLA channel range");
    return;
  }
  auto *inputA = new Supla::Sensor::ADE7953Meter;
  auto *inputB = new Supla::Sensor::ADE7953Meter;
  inputA->getChannel()->setChannelNumber(irq->suplaChannelNumber);
  inputB->getChannel()->setChannelNumber(irq->suplaChannelNumber + 1);
  inputA->getChannel()->setInitialCaption("ADE7953 A / Relay 1");
  inputB->getChannel()->setInitialCaption("ADE7953 B / Relay 2");
  new Supla::Sensor::ADE7953(Wire, irq->gpio, reset ? reset->gpio : -1,
                            inputA, inputB);
}
#endif

#ifdef SUPLA_RELAY
void ChannelManager::initRelays() {
  for (auto &entry : relays) {
    auto &relayEntry = entry.second;

    bool highIsOn = !relayEntry.activeLow;

    const auto pin = DeviceIo::resolveIoPin(relayEntry.relayGpio, highIsOn);
    if (!pin.isSet()) {
      SUPLA_LOG_ERROR("Relay channel %u: output unavailable; disabled", entry.first);
      continue;
    }
    auto *relay = new NxLightRelay(pin);
    relay->keepTurnOnDuration();
    relay->setDefaultStateRestore();
    relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
    relay->getChannel()->setChannelNumber(entry.first);
    OutputStartup::configure(entry.first, relay);
    relay->setPreloadStateOnSoftReset(true);

    relayEntry.ptr = relay;
#ifdef SUPLA_OUTPUT_PROTECTION
    OutputProtection::registerOutput(entry.first, relay);
#endif

    if (relayEntry.ledGpio != -1)
      new Supla::Control::PinStatusLed(relayEntry.relayGpio, relayEntry.ledGpio, relayEntry.ledInverted);
  }
}
#endif

#ifdef SUPLA_RGBW
void ChannelManager::initLeds() {
  for (auto &ledEntry : leds) {
    auto &ledConfig = ledEntry.second;
    const bool anyRgb = ledConfig.r >= 0 || ledConfig.g >= 0 || ledConfig.b >= 0;
    const bool completeRgb = ledConfig.r >= 0 && ledConfig.g >= 0 && ledConfig.b >= 0;
    const bool hasWarm = ledConfig.warm >= 0;
    const bool hasCold = ledConfig.cold >= 0;
    if ((anyRgb && !completeRgb) || (hasCold && !hasWarm) ||
        (!completeRgb && !hasWarm)) continue;

    int outputs[5] = {ledConfig.r, ledConfig.g, ledConfig.b,
                      ledConfig.warm, ledConfig.cold};
    int compact[5] = {-1, -1, -1, -1, -1};
    uint8_t outputCount = 0;
    for (uint8_t i = 0; i < 5; ++i)
      if (outputs[i] >= 0) compact[outputCount++] = outputs[i];
    auto *lighting = new Supla::Control::LightingPwmLeds(
        nullptr, compact[0], compact[1], compact[2], compact[3], compact[4]);
    lighting->getChannel()->setChannelNumber(ledConfig.suplaChannel);
    LightingSettings::configure(ledConfig.suplaChannel, lighting, outputCount, true);
    OutputStartup::configure(ledConfig.suplaChannel, lighting);
    ledConfig.pwm[0] = lighting;
    ledConfig.ptr = lighting;
#ifdef SUPLA_OUTPUT_PROTECTION
    OutputProtection::registerOutput(ledConfig.suplaChannel, lighting);
#endif
    ledConfig.pwmCount = 1;
    ledConfig.ctrlType = completeRgb
        ? Supla::Control::LightingPwmBase::BUTTON_FOR_RGBW
        : Supla::Control::LightingPwmBase::BUTTON_FOR_W;
  }
}
#endif

#ifdef SUPLA_LOCAL_ACTION_TARGETS
Supla::ActionHandler *ChannelManager::getLocalActionTarget(uint8_t channel) const {
  if (channel >= SUPLA_CHANNELMAXCOUNT) return nullptr;
#ifdef SUPLA_RELAY
  auto relay = relays.find(channel);
  if (relay != relays.end() && relay->second.ptr) return relay->second.ptr;
#endif
#ifdef SUPLA_IO_EXPANDER
  if (auto *relay = Supla::IoExpander::getRelayByChannelNumber(channel)) return relay;
#endif
#ifdef SUPLA_RGBW
  for (const auto &entry : leds)
    if (entry.second.suplaChannel == channel && entry.second.ptr)
      return entry.second.ptr;
#endif
  return nullptr;
}

bool ChannelManager::formatLocalActionTarget(uint8_t channel, char *label, size_t size) const {
  if (!getLocalActionTarget(channel)) return false;
  auto *registered = Supla::Channel::GetByChannelNumber(channel);
  if (!registered) return false;
  if (registered->getChannelType() == SUPLA_CHANNELTYPE_RELAY) {
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto &pin = config.channels[i];
      if (pin.suplaChannelNumber == channel && pin.type == CHANNEL_RELAY && pin.gpio >= 0) {
        snprintf(label, size, S_ZB_LOCAL_RELAY, pin.gpio, unsigned(channel));
        return true;
      }
    }
    const char *caption = registered->getInitialCaption();
    snprintf(label, size, "%s [%u]", caption && *caption ? caption : S_FN_RELAY, unsigned(channel));
  } else {
    snprintf(label, size, "RGBCCT [%u]", unsigned(channel));
  }
  return true;
}
#endif

#ifdef SUPLA_BUTTON_TARGETS
void ChannelManager::attachButtonToTargets(
    uint8_t group,
    uint8_t function,
    Supla::Control::Button *button,
    Supla::Control::ActionTrigger *actionTrigger) {
  (void)group;
  (void)function;
  (void)button;
  (void)actionTrigger;
#if defined(SUPLA_VIRTUAL_RELAY) && defined(SUPLA_BUTTON)
  VirtualRelays::attachButton(group, button, actionTrigger);
#endif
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
    if (function != BUTTON_FUNCTION_ROLLER_UP && function != BUTTON_FUNCTION_ROLLER_DOWN)
      continue;
    attachRollerButton(rollerConfig.ptr, button, function == BUTTON_FUNCTION_ROLLER_UP);
    actionTrigger->setRelatedChannel(rollerConfig.ptr);
  }
#endif
#ifdef SUPLA_RGBW
#ifdef SUPLA_BUTTON
  auto *rgbGroup = new Supla::Control::GroupButtonControlRgbw;
#else
  Supla::Control::GroupButtonControlRgbw *rgbGroup = nullptr;
#endif
  uint8_t rgbGroupIndex = 0;
  for (auto &ledEntry : leds) {
    auto &ledConfig = ledEntry.second;
    if (ledConfig.index != group || !ledConfig.ptr || !ledConfig.pwmCount) continue;
    if (!rgbGroup) rgbGroup = new Supla::Control::GroupButtonControlRgbw;
    for (uint8_t i = 0; i < ledConfig.pwmCount; ++i) {
      rgbGroup->addToGroup(ledConfig.pwm[i]);
      rgbGroup->setButtonControlType(rgbGroupIndex++, ledConfig.ctrlType);
    }
    actionTrigger->setRelatedChannel(ledConfig.pwm[0]);
  }
  if (group && rgbGroupIndex && function == BUTTON_FUNCTION_LEGACY)
    LightingSettings::configureButton(button);
  if (rgbGroup) rgbGroup->attach(button);
#endif
}
#endif

#ifdef SUPLA_BUTTON_LOCKS
namespace {
class ButtonLocks : public Supla::Element {
 public:
  ButtonLocks(const ChannelManager &manager, bool selectedOnly) : manager(manager), selectedOnly(selectedOnly) {}

  void onLoadConfig(SuplaDeviceClass *) override {
    ButtonLockSelection selection;
    if (selectedOnly && !selection.load()) return;
    for (uint8_t group = 1; group <= MAX_CONTROL_GROUPS; ++group) {
      Supla::Control::VirtualRelay *lock = nullptr;
      for (const auto &entry : manager.buttons) {
        const auto &button = entry.second;
        if (button.index != group || button.function != BUTTON_FUNCTION_LEGACY) continue;
        if (selectedOnly && !selection.contains(entry.first)) continue;
        if (!attach(lock, group, button.btn)) return;
      }
#ifdef SUPLA_IO_EXPANDER
      for (uint8_t i = 0; auto *button = Supla::IoExpander::nextGroupButton(group, i, selectedOnly ? &selection : nullptr);)
        if (!attach(lock, group, button)) return;
#endif
    }
  }

 private:
  static bool attach(Supla::Control::VirtualRelay *&lock, uint8_t group, Supla::Control::Button *button) {
    if (!button->isMonostable()) return true;
    if (!lock) {
      uint8_t channel = findLowestFreeSuplaChannel(BASE_RELAY);
      if (channel == 0xFF) channel = findLowestFreeSuplaChannel(BASE_SENSOR_COMMON);
      if (channel == 0xFF) {
        WebMessage::error(PSTR(S_ERR_NO_FREE_CHANNEL));
        return false;
      }
      lock = new Supla::Control::VirtualRelay(SUPLA_BIT_FUNC_POWERSWITCH);
      lock->getChannel()->setChannelNumber(channel);
      lock->setDefaultFunction(SUPLA_CHANNELFNC_POWERSWITCH);
      lock->setDefaultStateRestore();
      char caption[48];
      SUPLA_WEB_SNPRINTF(caption, sizeof(caption), S_BUTTON_LOCK_FMT, group);
      lock->setInitialCaption(caption);
    }
    lock->addAction(Supla::DISABLE, button, Supla::ON_TURN_ON);
    lock->addAction(Supla::ENABLE, button, Supla::ON_TURN_OFF);
    return true;
  }

  const ChannelManager &manager;
  const bool selectedOnly;
};
}
#endif

#ifdef SUPLA_BUTTON
void ChannelManager::initButtons() {
#ifdef SUPLA_BUTTON_LOCKS
  auto *cfg = Supla::Storage::ConfigInstance();
  uint8_t mode = 0;
  if (cfg && cfg->getUInt8("btn_lock", &mode) && (mode == BUTTON_LOCK_ALL || mode == BUTTON_LOCK_SELECTED))
    new ButtonLocks(*this, mode == BUTTON_LOCK_SELECTED);
#endif
  for (auto &buttonEntry : buttons) {
    auto &buttonConfig = buttonEntry.second;

    auto *button = buttonConfig.btn;
    auto *actionTrigger = buttonConfig.at;

    if (buttonConfig.dedicated) {
#ifdef SUPLA_STAIRCASE_BUTTON
      if (buttonConfig.function == BUTTON_FUNCTION_STAIRCASE && buttonConfig.index) {
        for (auto &entry : relays) {
          auto *relay = entry.second.ptr;
          if (!relay || entry.second.index != buttonConfig.index) continue;
          button->addAction(Supla::TOGGLE, relay, Supla::ON_CLICK_1);
          button->addAction(Supla::TURN_ON_WITHOUT_TIMER, relay, Supla::ON_HOLD);
          actionTrigger->setRelatedChannel(relay);
        }
        actionTrigger->attach(button);
      }
#endif
#ifdef SUPLA_DISPLAY
      if (buttonConfig.function >= BUTTON_FUNCTION_PANEL_MINUS && buttonConfig.function <= BUTTON_FUNCTION_PANEL_OK)
        actionTrigger->attach(button);
#endif
      continue;
    }

    actionTrigger->attach(button);

    attachButtonToTargets(buttonConfig.index, buttonConfig.function, button, actionTrigger);
#ifdef SUPLA_IO_EXPANDER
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

    const auto up = DeviceIo::resolveIoPin(rs.relayUpPin, rs.relayUpActiveHigh);
    const auto down = DeviceIo::resolveIoPin(rs.relayDownPin, rs.relayDownActiveHigh);
    if (!up.isSet() || !down.isSet()) {
      SUPLA_LOG_ERROR("Roller shutter channel %u: output unavailable; disabled", rs.suplaChannel);
      continue;
    }
    const ChannelConfig *owner = nullptr;
    for (uint8_t i = 0; i < config.channelCount; ++i)
      if (config.channels[i].type == CHANNEL_ROLLER_SHUTTER_MOTOR_UP &&
          config.channels[i].group == rs.index) owner = &config.channels[i];
    if (!owner || !isSuplaChannelRangeAvailable(rs.suplaChannel, 1, owner)) {
      SUPLA_LOG_ERROR("Roller shutter channel %u: channel unavailable; disabled", rs.suplaChannel);
      continue;
    }
    auto *ptr = new Supla::Control::RollerShutter(up, down);
    ptr->addTiltFunctions();
    ptr->getChannel()->setChannelNumber(rs.suplaChannel);
    rs.ptr = ptr;
  }
}
#endif

#ifdef SUPLA_HVAC
void ChannelManager::initHvacs() {
#ifdef SUPLA_IO_EXPANDER
  for (uint8_t i = 0; i < Supla::IoExpander::MAX_PINS; ++i) {
    const auto *pin = Supla::IoExpander::getPinConfig(i);
    if (!pin) break;
    if (pin->function == Supla::IoExpander::PIN_HVAC)
      processHvac(DeviceIo::resolveIoPin(pin->pin, !(pin->flags & Supla::IoExpander::FLAG_INVERTED), pin->deviceSlot),
                  pin->suplaChannel);
  }
#endif
  for (auto &entry : hvacs) {
    auto &hvacConfig = entry.second;
    if (!hvacConfig.output) continue;
    auto *hvac = new Supla::Control::HvacBase(hvacConfig.output);
    hvac->getChannel()->setChannelNumber(entry.first);
    hvac->setHeatingAndCoolingSupported(true);
    hvac->setTemperatureRoomMin(500);
    hvac->setTemperatureRoomMax(3500);
    hvac->setTemperatureHisteresis(40);
    hvac->setTemperatureComfort(2100);

    if (hvacConfig.thermometerChannel >= 0)
      hvac->setMainThermometerChannelNo(hvacConfig.thermometerChannel);

    new Supla::Html::SettingsHvacParameters(hvac);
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
  if (pzem.rx < 0 || pzem.tx < 0 || pzem.rxThreePhase != pzem.txThreePhase)
    return;

#if defined(ESP32)
  auto *serial = DeviceUtils::requestHardwareSerial(CHANNEL_PZEM_RX, pzem.rx,
                                                   pzem.tx, PZEM_BAUD_RATE, SERIAL_8N1);
  if (!serial) return;
  Supla::Sensor::ElectricityMeter *sensor = nullptr;
  if (pzem.rxThreePhase)
    sensor = new Supla::Sensor::ThreePhasePZEMv3_ADDR(serial, pzem.rx, pzem.tx);
  else
    sensor = new Supla::Sensor::PZEMv3(serial, pzem.rx, pzem.tx);
#else
  Supla::Sensor::ElectricityMeter *sensor = nullptr;
  if (pzem.rxThreePhase)
    sensor = new Supla::Sensor::ThreePhasePZEMv3_ADDR(pzem.rx, pzem.tx);
  else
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
#ifndef SUPLA_IO_EXPANDER
  if (sdaPin >= 0 && sclPin >= 0) Wire.begin(sdaPin, sclPin);
#endif
#ifdef SUPLA_DS1307
  if (sdaPin >= 0 && sclPin >= 0 && !SuplaDevice.getClock())
    new Ds1307Clock;
#endif

#ifdef SUPLA_I2C_SENSOR_UI
#ifdef SUPLA_SECOND_I2C
  const uint8_t secondSda = getChannelGpio(CHANNEL_I2C_SDA, 2);
  const uint8_t secondScl = getChannelGpio(CHANNEL_I2C_SCL, 2);
  const bool secondBusReady = secondSda != 255 && secondScl != 255 &&
                              Wire1.begin(secondSda, secondScl);
#endif
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    auto &cfg = config.i2cSensors[i];

    if (!cfg.enabled || cfg.type == I2C_SENSOR_NONE)
      continue;
    const auto *desc = getI2CSensorDesc(cfg.type);
    if (!desc)
      continue;

    if (desc->base != BASE_NONE &&
        (cfg.suplaChannelNumber >= SUPLA_CHANNELMAXCOUNT ||
         Supla::Channel::GetByChannelNumber(cfg.suplaChannelNumber))) continue;
    if (desc->secondaryBase != BASE_NONE &&
        (cfg.pressureChannelNumber >= SUPLA_CHANNELMAXCOUNT ||
         cfg.pressureChannelNumber == cfg.suplaChannelNumber ||
         Supla::Channel::GetByChannelNumber(cfg.pressureChannelNumber))) continue;

#if defined(SUPLA_OLED) && defined(SUPLA_TFT_ILI9341)
    if (desc->type == I2C_OLED && TftIli9341::isSupported(oledConfig.type)) continue;
#endif
    auto location = cfg.slot ? desc->location(cfg.slot) : detectI2CSensor(*desc);
    if (!location.bus) {
      if (cfg.slot || desc->type == I2C_OLED) continue;
      location = {1, desc->address};
      if (isI2CLocationInUse(location, cfg.type)) continue;
    }
#ifdef SUPLA_SECOND_I2C
    if (location.bus == 2 && !secondBusReady) continue;
#endif
    TwoWire *wire = getI2CSensorBus(location.bus);
    if (!wire) continue;
    switch (desc->type) {
#ifdef SUPLA_TMP102
      case I2C_SENSOR_TMP102: {
        auto *s = new Supla::Sensor::TMP102(location.address, wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif
#ifdef SUPLA_LM75
      case I2C_SENSOR_LM75: {
        auto *s = new Supla::Sensor::LM75(location.address, wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif
#ifdef SUPLA_VL53L0X
      case I2C_SENSOR_VL53L0X: {
        auto *s = new Supla::Sensor::Vl53l0x(wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif
#ifdef SUPLA_SHT4X
      case I2C_SENSOR_SHT4X: {
        auto *s = new Supla::Sensor::SHT4x(location.address, wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif
#ifdef SUPLA_SHT3X
      case I2C_SENSOR_SHT3X: {
        auto *s = new Supla::Sensor::SHT3x(location.address, wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif
#ifdef SUPLA_AHT10
      case I2C_SENSOR_AHT10: {
        auto *s = new Supla::Sensor::AHT(wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif

#ifdef SUPLA_BME280
      case I2C_SENSOR_BME280: {
        auto *s = new Supla::Sensor::BME280(location.address, wire);
        int32_t altitude = 0;
        auto storage = Supla::Storage::ConfigInstance();
        if (storage && storage->getInt32("bme_alt", &altitude) &&
            altitude >= -500 && altitude <= 9000)
          s->setAltitude(static_cast<float>(altitude));
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
        s->getSecondaryChannel()->setChannelNumber(cfg.pressureChannelNumber);
      } break;
#endif

#ifdef SUPLA_BMP280
      case I2C_SENSOR_BMP280: {
        auto *s = new Supla::Sensor::BMP280(location.address, wire);
        int32_t altitude = 0;
        auto storage = Supla::Storage::ConfigInstance();
        if (storage && storage->getInt32("bmp_alt", &altitude) &&
            altitude >= -500 && altitude <= 9000)
          s->setAltitude(static_cast<float>(altitude));
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
        s->getSecondaryChannel()->setChannelNumber(cfg.pressureChannelNumber);
      } break;
#endif

#ifdef SUPLA_BMP180
      case I2C_SENSOR_BMP180: {
        auto *s = new Supla::Sensor::BMP180(wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
        s->getSecondaryChannel()->setChannelNumber(cfg.pressureChannelNumber);
      } break;
#endif

#ifdef SUPLA_BH1750
      case I2C_SENSOR_BH1750: {
        auto *s = new Supla::Sensor::Bh1750(location.address, wire);
        s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
      } break;
#endif

#ifdef SUPLA_INA219
      case I2C_SENSOR_INA219:
        new Supla::Sensor::INA219(location.address, cfg.suplaChannelNumber, wire);
        break;
#endif

#ifdef SUPLA_OLED
      case I2C_OLED: {
        const uint8_t oledSda = getChannelGpio(CHANNEL_I2C_SDA, location.bus);
        const uint8_t oledScl = getChannelGpio(CHANNEL_I2C_SCL, location.bus);
        if (oledSda != 255 && oledScl != 255)
          new SuplaOled(oledSda, oledScl);
        break;
      }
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
