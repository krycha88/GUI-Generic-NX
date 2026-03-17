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
#include <DHT.h>
#include <DHT_U.h>
#include <supla/sensor/BMP180.h>
#include <supla/sensor/BMP280.h>
#include <supla/sensor/BME280.h>
#include <Wire.h>

#include "storage.h"
#include "i2c_sensor_parameter.h"
#include "device_config.h"
#include "device_parameter.h"
#include "button_parameter.h"

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla;
Supla::EspWebServer suplaServer;

void setup() {
  Serial.begin(115200);
  Supla::Storage::Init();

  // cleanupChannels();
  // HTML www component
  new Supla::Html::DeviceInfo(&SuplaDevice);
  new Supla::Html::WifiParameters;
  new Supla::Html::ProtocolParameters;
  new Supla::Html::ButtonMulticlickParameters();
  new Supla::Html::ButtonHoldTimeParameters();
  new Supla::Html::DeviceParameter();
  new Supla::Html::ButtonParameter();
  new Supla::Html::I2CSensorParameter();
  new Supla::Html::I2Cscanner();

  loadChannels();

  for (int i = 0; i < channelCount; i++) {
    auto &c = channels[i];
    if (c.gpio < 0)
      continue;

    switch (c.type) {
      case CHANNEL_RELAY:
      case CHANNEL_RELAY_INVERTED: {
        const GpioFunction *gf = findGpioFuncById(c.index);
        if (!gf) {
          // (opcjonalnie) Serial.printf("ERR: brak GpioFunction dla index=%d (relay)\n", c.index);
          break;
        }

        const bool highIsOn = (c.type == CHANNEL_RELAY);
        auto *relay = new Supla::Control::Relay(c.gpio, highIsOn);
        relay->keepTurnOnDuration();
        relay->setDefaultStateRestore();
        relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
        relay->getChannel()->setChannelNumber(c.suplaChannelNumber);

        if (rt.relayCount < MAX_CHANNELS) {
          rt.relays[rt.relayCount] = relay;
          rt.relayGroup[rt.relayCount] = gf->group;  // tylko group z katalogu
          ++rt.relayCount;
        }
        else {
          // (opcjonalnie) Serial.println("WARN: relayCount overflow");
        }

        break;
      }

      case CHANNEL_LED:
      case CHANNEL_LED_INVERTED: {
        const bool invert = (c.type == CHANNEL_LED_INVERTED);
        new Supla::Device::StatusLed(c.gpio, invert);
        break;
      }

      case CHANNEL_I2C_SCL: {
        rt.sclPin = c.gpio;
        break;
      }
      case CHANNEL_I2C_SDA: {
        rt.sdaPin = c.gpio;
        break;
      }

      case CHANNEL_DHT22:
        auto *dht = new Supla::Sensor::DHT(c.gpio, DHT22);
        dht->getChannel()->setChannelNumber(c.suplaChannelNumber);
        break;

        // case CHANNEL_DS18x20:
        //   // new Supla::Sensor::DS18x20(c.gpio);
        //   break;

        // default:
        //   break;
    }
  }

  if (rt.sclPin >= 0 && rt.sdaPin >= 0) {
    Wire.begin(rt.sdaPin, rt.sclPin);

    for (uint8_t i = 0; i < i2cSensorCount; i++) {
      auto &cfg = i2cSensors[i];

      if (!cfg.enabled || cfg.type == I2C_SENSOR_NONE)
        continue;

      const I2CSensorDesc *desc = nullptr;
      for (const auto &d : i2cSensorList) {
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

  // ---------- PRZEBIEG 2: PRZYCISKI + ATTACH PO GRUPIE ----------
  for (int i = 0; i < channelCount; ++i) {
    const auto &c = channels[i];
    if (c.gpio < 0)
      continue;

    if (c.type == CHANNEL_BUTTON || c.type == CHANNEL_BUTTON_INVERTED) {
      const GpioFunction *gf = findGpioFuncById(c.index);
      if (!gf) {
        // (opcjonalnie) Serial.printf("ERR: brak GpioFunction dla index=%d (button)\n", c.index);
        continue;
      }

      const bool pullUp = true;  // jeśli pull-up masz gdzie indziej, pobierz stamtąd
      const bool invertLogic = (c.type == CHANNEL_BUTTON_INVERTED);

      auto *button = new Supla::Control::Button(c.gpio, pullUp, invertLogic);

      Supla::Control::Button::ButtonType bt = Supla::Control::Button::ButtonType::MONOSTABLE;
      switch (c.buttonType) {
        case 0:
          bt = Supla::Control::Button::ButtonType::MONOSTABLE;
          break;
        case 1:
          bt = Supla::Control::Button::ButtonType::BISTABLE;
          break;
        case 2:
          bt = Supla::Control::Button::ButtonType::MOTION_SENSOR;
          break;
        case 3:
          bt = Supla::Control::Button::ButtonType::CENTRAL_CONTROL;
          break;
      }
      button->setButtonType(bt);

      // if (rt.buttonCount < MAX_CHANNELS) {
      //   rt.buttons[rt.buttonCount++] = button;  // opcjonalne (tylko jeśli kiedyś chcesz sprzątać)
      // }

      // Podpinamy do wszystkich przekaźników z tej samej grupy
      auto *at = new Supla::Control::ActionTrigger();
      const uint8_t group = gf->group;

      for (int r = 0; r < rt.relayCount; ++r) {
        if (rt.relayGroup[r] == group) {
          rt.relays[r]->attach(button);
          at->setRelatedChannel(rt.relays[r]);
          at->getChannel()->setChannelNumber(c.suplaChannelNumber);
        }
      }
      at->attach(button);
    }
  }

  SuplaDevice.setInitialMode(Supla::InitialMode::StartInCfgMode);
  wifi.setSSLEnabled(false);
  SuplaDevice.begin();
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
