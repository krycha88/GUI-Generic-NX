#include <SuplaDevice.h>
#include <supla/control/rgbw_leds.h>
#include <supla/control/group_button_control_rgbw.h>
#include <supla/control/button.h>
#include <supla/network/esp_wifi.h>
#include <supla/storage/littlefs_config.h>
#include <supla/device/status_led.h>
#include <supla/network/esp_web_server.h>
#include <supla/network/html/device_info.h>
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#include <supla/network/html/wifi_parameters.h>
#include <supla/network/html/i2cscanner.h>
#include <supla/network/html/button_multiclick_parameters.h>
#include <supla/network/esp_wifi.h>
#include <supla/control/relay.h>
#include <supla/control/button.h>
#include <supla/control/action_trigger.h>
#include <supla/device/status_led.h>
#include <supla/storage/littlefs_config.h>
#include <supla/network/esp_web_server.h>
#include <supla/network/html/device_info.h>
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#include <supla/network/html/wifi_parameters.h>
#include <supla/device/supla_ca_cert.h>
#include <supla/events.h>
#include <supla/network/html/custom_text_parameter.h>
#include <supla/network/html/custom_parameter.h>
#include <supla/control/dimmer_leds.h>
#include <supla/network/html/div.h>
#include <supla/network/html/h3_tag.h>

#include <supla/network/html/button_action_trigger_config.h>
#include <supla/network/html/button_update.h>
#include <supla/network/html/button_type_parameters.h>
#include <supla/network/html/button_hold_time_parameters.h>
#include <supla/storage/eeprom.h>
#include <supla/network/html/relay_parameters.h>

#include <Adafruit_Sensor.h>
#include <supla/sensor/DHT.h>
#include <supla/sensor/BMP180.h>
#include <supla/sensor/BMP280.h>
#include <supla/sensor/BME280.h>
#include <Wire.h>
#include <supla/control/rgbw_leds.h>
#include <supla/control/rgb_leds.h>
#include <supla/control/dimmer_leds.h>
#include <supla/sensor/multi_ds_handler.h>
#include <supla/control/roller_shutter.h>
#include <supla/control/pin_status_led.h>
#include <map>

#include "gpio_board_profiles.h"
#include "device_parameter.h"
#include "storage.h"
#include "device_config.h"
#include "i2c_sensor_parameter.h"
#include "device_parameter.h"
#include "button_parameter.h"
#include "template_board.h"

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla;
Supla::EspWebServer suplaServer;

// ==================================================================
//  STRUKTURY DO ZARZĄDZANIA URZĄDZENIAMI
// ==================================================================

struct RelayEntry {
  uint8_t index;
  Supla::Control::Relay *ptr;

  int relayGpio = -1;
  int ledGpio = -1;
  bool ledInverted = false;
};

struct LedEntry {
  uint8_t index;
  int r = -1, g = -1, b = -1, w = -1, dim = -1;
  int suplaChannel = -1;
  Supla::Control::RGBWBase *ptr = nullptr;
  Supla::Control::RGBWBase::ButtonControlType ctrlType;
};

struct ButtonEntry {
  uint8_t index;
  Supla::Control::Button *btn;
  Supla::Control::ActionTrigger *at;
};

struct RollerShutterEntry {
  uint8_t index;

  uint8_t relayUpPin = 0xFF;
  uint8_t relayDownPin = 0xFF;

  int buttonUpPin = -1;
  int buttonDownPin = -1;
  int suplaChannel = -1;
  int suplaChannelUpAT = -1;
  int suplaChannelDownAT = -1;
};

std::map<uint8_t, RelayEntry> relays;
std::map<uint8_t, LedEntry> leds;
std::map<uint8_t, ButtonEntry> buttons;
std::map<uint8_t, RollerShutterEntry> rollerShutters;
int sdaPin = -1;
int sclPin = -1;

void setup() {
  Serial.begin(115200);
  Supla::Storage::Init();

  // cleanupChannels();
  // HTML www component
  new Supla::Html::DeviceInfo(&SuplaDevice);
  // new Supla::Html::I2Cscanner;
  new Supla::Html::WifiParameters;
  new Supla::Html::ButtonMulticlickParameters;
  new Supla::Html::ButtonHoldTimeParameters;
  new Supla::Html::StatusLedParameters;
  new Supla::Html::DeviceParameter;
  new Supla::Html::ButtonParameter;
  new Supla::Html::ProtocolParameters;
  new Supla::Html::I2CSensorParameter;
  new Supla::Html::TemplateParameter;

  loadChannels();

#pragma region INIT CHANNEL DEVICE
  for (int i = 0; i < channelCount; i++) {
    auto &c = channels[i];
    if (c.gpio < 0)
      continue;

    switch (c.type) {
      case CHANNEL_BUTTON:
      case CHANNEL_BUTTON_INVERTED: {
        bool invert = (c.type == CHANNEL_BUTTON_INVERTED);
        Supla::Control::Button::ButtonType bt = (c.buttonType == 1)   ? Supla::Control::Button::ButtonType::BISTABLE
                                                : (c.buttonType == 2) ? Supla::Control::Button::ButtonType::MOTION_SENSOR
                                                                      : Supla::Control::Button::ButtonType::MONOSTABLE;

        auto *btn = new Supla::Control::Button(c.gpio, true, !invert);
        btn->setButtonType(bt);
        btn->configureAsConfigButton(&SuplaDevice);
        btn->dontUseOnLoadConfig();

        auto *at = new Supla::Control::ActionTrigger();
        at->getChannel()->setChannelNumber(c.suplaChannelNumber);

        buttons[c.suplaChannelNumber] = {c.group, btn, at};
        break;
      }

      case CHANNEL_RELAY:
      case CHANNEL_RELAY_INVERTED: {
        auto *relay = new Supla::Control::Relay(c.gpio, c.type == CHANNEL_RELAY);

        relay->keepTurnOnDuration();
        relay->setDefaultStateRestore();
        relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
        relay->getChannel()->setChannelNumber(c.suplaChannelNumber);

        RelayEntry entry;
        entry.index = c.index;
        entry.relayGpio = c.gpio;
        entry.ptr = new Supla::Control::Relay(c.gpio);

        relays[c.index] = entry;

        break;
      }

      case CHANNEL_RGB_R:
      case CHANNEL_RGB_G:
      case CHANNEL_RGB_B:
      case CHANNEL_RGBW_R:
      case CHANNEL_RGBW_G:
      case CHANNEL_RGBW_B:
      case CHANNEL_RGBW_W:
      case CHANNEL_DIMMER_W: {
        auto &E = leds[c.suplaChannelNumber];
        E.index = c.group;
        E.suplaChannel = c.suplaChannelNumber;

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

          case CHANNEL_RGBW_R:
            E.r = c.gpio;
            break;
          case CHANNEL_RGBW_G:
            E.g = c.gpio;
            break;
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
        break;
      }

      case CHANNEL_LED:
      case CHANNEL_LED_INVERTED: {
        bool invert = (c.type == CHANNEL_LED_INVERTED);

        if (c.group == 1) {
          new Supla::Device::StatusLed(c.gpio, invert);
          break;
        }

        if (relays.count(c.group)) {
          auto &R = relays[c.group];
          R.ledGpio = c.gpio;
          R.ledInverted = invert;
        }

        break;
      }

      case CHANNEL_I2C_SCL: {
        sclPin = c.gpio;
        break;
      }

      case CHANNEL_I2C_SDA: {
        sdaPin = c.gpio;
        break;
      }

      case CHANNEL_DS18X20: {
        auto handler = new Supla::Sensor::MultiDsHandler(&SuplaDevice, c.gpio);
        // handler->getChannel()->setChannelNumber(c.suplaChannelNumber);
        handler->setChannelNumberOffset(c.suplaChannelNumber);
        handler->setMaxDeviceCount(5);
        handler->disableSensorsChannelState();

        break;
      }

      case CHANNEL_DHT22: {
        auto dht = new Supla::Sensor::DHT(c.gpio, DHT22);
        dht->getChannel()->setChannelNumber(c.suplaChannelNumber);
        break;
      }

      case CHANNEL_ROLLER_SHUTTER_MOTOR_UP:
      case CHANNEL_ROLLER_SHUTTER_MOTOR_DOWN:
      case CHANNEL_ROLLER_SHUTTER_BUTTON_UP:
      case CHANNEL_ROLLER_SHUTTER_BUTTON_DOWN: {
        auto &rs = rollerShutters[c.group];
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
        break;
      }
    }
  }
#pragma endregion

#pragma region ADD ROLLER SHUTTERS
  for (auto &it : rollerShutters) {
    auto &rs = it.second;

    if (rs.relayUpPin == 0xFF || rs.relayDownPin == 0xFF)
      continue;

    auto *ptr = new Supla::Control::RollerShutter(rs.relayUpPin, rs.buttonDownPin, false);
    ptr->addTiltFunctions();
    ptr->getChannel()->setChannelNumber(rs.suplaChannel);

    // Add two LEDs to inform about roller shutter relay status
    // If inverted value is required, please add third parameter with true value
    // new Supla::Control::PinStatusLed(30, 24);  // pin 30 status to be informed on pin 24
    // new Supla::Control::PinStatusLed(31, 25);  // pin 31 status to be informed on pin 25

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
#pragma endregion

#pragma region ADD RGB RGBW DIMMER
  for (auto &kv : leds) {
    auto &E = kv.second;

    bool hasRGB = (E.r >= 0 && E.g >= 0 && E.b >= 0);
    bool hasRGBW = (hasRGB && E.w >= 0);
    bool hasDim = (E.dim >= 0);

    if (hasRGBW) {
      E.ptr = new Supla::Control::RGBWLeds(E.r, E.g, E.b, E.w);
      E.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGBW;
    }
    else if (hasRGB) {
      E.ptr = new Supla::Control::RGBLeds(E.r, E.g, E.b);
      E.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_RGB;
    }
    else if (hasDim) {
      E.ptr = new Supla::Control::DimmerLeds(E.dim);
      E.ctrlType = Supla::Control::RGBWBase::BUTTON_FOR_W;
    }
    else
      continue;

    E.ptr->setStep(1);
    E.ptr->getChannel()->setChannelNumber(E.suplaChannel);
  }
#pragma endregion

#pragma region PinStatusLed FOR RELAYS
  for (auto &kv : relays) {
    auto &R = kv.second;

    if (R.ledGpio != -1) {
      new Supla::Control::PinStatusLed(R.relayGpio, R.ledGpio, R.ledInverted);
    }
  }
#pragma endregion

#pragma region ADD BUTTON AT FOR RELAYS AND RGB / RGBW / DIMMER
  for (auto &buttonEntry : buttons) {
    auto &buttonData = buttonEntry.second;
    uint8_t buttonIndex = buttonData.index;

    auto *button = buttonData.btn;
    auto *actionTrigger = buttonData.at;

    //
    // BUTTON → ACTION TRIGGER
    //
    actionTrigger->attach(button);

    //
    // BUTTON → RELAYS + ACTION TRIGGER
    //
    for (auto &relayEntry : relays) {
      auto &relayData = relayEntry.second;

      if (relayData.index != buttonIndex)
        continue;

      relayData.ptr->attach(button);
      actionTrigger->setRelatedChannel(relayData.ptr);
    }

    //
    // BUTTON → RGB / RGBW + ACTION TRIGGER
    //
    auto *rgbGroup = new Supla::Control::GroupButtonControlRgbw;
    rgbGroup->attach(button);

    for (auto &ledEntry : leds) {
      auto &ledData = ledEntry.second;

      if (ledData.index != buttonIndex)
        continue;

      if (!ledData.ptr)
        continue;

      rgbGroup->setButtonControlType(buttonEntry.first, ledData.ctrlType);
      rgbGroup->addToGroup(ledData.ptr);

      actionTrigger->setRelatedChannel(ledData.ptr);
    }
  }
#pragma endregion

#pragma region I2C

  if (sclPin >= 0 && sdaPin >= 0) {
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

      if (!desc) {
        Serial.printf("Nieznany sensor type %d\n", cfg.type);
        continue;
      }

      switch (desc->type) {
        case I2C_SENSOR_BME280: {
          auto *s = new Supla::Sensor::BME280(desc->address);
          s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
          s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
          Serial.printf("BME280 start 0x%02X, kanał %u\n", desc->address, cfg.suplaChannelNumber);
        } break;

        case I2C_SENSOR_BMP280: {
          auto *s = new Supla::Sensor::BMP280(desc->address);
          s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
          s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
          Serial.printf("BMP280 start 0x%02X, kanał %u\n", desc->address, cfg.suplaChannelNumber);
        } break;

        case I2C_SENSOR_BMP180: {
          auto *s = new Supla::Sensor::BMP180(desc->address);
          s->getChannel()->setChannelNumber(cfg.suplaChannelNumber);
          s->getSecondaryChannel()->setChannelNumber(cfg.suplaChannelNumber + 1);
          Serial.printf("BMP180 start 0x%02X, kanał %u\n", desc->address, cfg.suplaChannelNumber);
        } break;

        default:
          Serial.printf("Nieznany sensor type %d na 0x%02X\n", desc->type, desc->address);
          break;
      }
    }
  }
#pragma endregion

#pragma region SUPLA INIT
  SuplaDevice.setInitialMode(Supla::InitialMode::StartInCfgMode);
  wifi.setSSLEnabled(false);
  SuplaDevice.begin();
#pragma endregion
}

void loop() {
  SuplaDevice.iterate();

  static bool LOCAL_WEB_SERVER = false;
  if (!LOCAL_WEB_SERVER) {
    if (Supla::Network::IsReady()) {
      LOCAL_WEB_SERVER = true;
      SuplaDevice.handleAction(0, Supla::START_LOCAL_WEB_SERVER);
    }
  }
}
