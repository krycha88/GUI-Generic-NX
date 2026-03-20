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
#include <supla/control/rgbw_leds.h>
#include <supla/control/rgb_leds.h>
#include <supla/control/dimmer_leds.h>

#include <map>

#include "storage.h"
#include "i2c_sensor_parameter.h"
#include "device_config.h"
#include "device_parameter.h"
#include "button_parameter.h"

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla;
Supla::EspWebServer suplaServer;

// ==================================================================
//  STRUKTURY DO ZARZĄDZANIA URZĄDZENIAMI
// ==================================================================

struct RelayEntry {
  uint8_t index;
  Supla::Control::Relay *ptr;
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

// --- MAPY ---

std::map<uint8_t, RelayEntry> relays;
std::map<uint8_t, LedEntry> leds;
std::map<uint8_t, ButtonEntry> buttons;

// Używane przez Ciebie wcześniej – działa idealnie:
// struct RGBWButtonGroupManager {
//   std::map<uint8_t, Supla::Control::GroupButtonControlRgbw *> buttonGroups;
//   std::map<uint8_t, Supla::Control::Button *> buttonRGBW;
// };

// RGBWButtonGroupManager rgbwManager;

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
      // =====================================================
      //  BUTTON + ActionTrigger
      // =====================================================
      case CHANNEL_BUTTON:
      case CHANNEL_BUTTON_INVERTED: {
        bool invert = (c.type == CHANNEL_BUTTON_INVERTED);
        Supla::Control::Button::ButtonType bt = (c.buttonType == 1)   ? Supla::Control::Button::ButtonType::BISTABLE
                                                : (c.buttonType == 2) ? Supla::Control::Button::ButtonType::MOTION_SENSOR
                                                                      : Supla::Control::Button::ButtonType::MONOSTABLE;

        auto *btn = new Supla::Control::Button(c.gpio, true, !invert);
        btn->setButtonType(bt);
        btn->dontUseOnLoadConfig();

        auto *at = new Supla::Control::ActionTrigger();
        at->getChannel()->setChannelNumber(c.suplaChannelNumber);

        buttons[c.suplaChannelNumber] = {c.group, btn, at};
      } break;

      // =====================================================
      //  RELAY
      // =====================================================
      case CHANNEL_RELAY:
      case CHANNEL_RELAY_INVERTED: {
        auto *relay = new Supla::Control::Relay(c.gpio, c.type == CHANNEL_RELAY);

        relay->keepTurnOnDuration();
        relay->setDefaultStateRestore();
        relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
        relay->getChannel()->setChannelNumber(c.suplaChannelNumber);

        relays[c.suplaChannelNumber] = {c.group, relay};
      } break;

      // =====================================================
      //  RGB / RGBW / DIMMER
      // =====================================================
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
        }
      } break;

      default:
        break;
    }
  }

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

  for (auto &btnKV : buttons) {
    auto &B = btnKV.second;
    uint8_t myIndex = B.index;

    auto *button = B.btn;
    auto *at = B.at;

    // ------------------------------------------
    // BUTTON → AT
    // ------------------------------------------
    at->attach(button);

    // ------------------------------------------
    //  BUTTON → RELAYS + AT → RELAYS
    // ------------------------------------------
    for (auto &rKV : relays) {
      auto &R = rKV.second;

      // WAŻNE: tylko własny index!
      if (R.index != myIndex)
        continue;

      R.ptr->attach(button);
      at->setRelatedChannel(R.ptr);
    }

    // ------------------------------------------
    //  BUTTON → RGB/RGBW + AT → LED
    // ------------------------------------------
    auto *group = new Supla::Control::GroupButtonControlRgbw;
    group->attach(button);

    for (auto &lKV : leds) {
      auto &E = lKV.second;

      if (E.index != myIndex)
        continue;
      if (!E.ptr)
        continue;

      group->setButtonControlType(btnKV.first, E.ctrlType);
      group->addToGroup(E.ptr);

      at->setRelatedChannel(E.ptr);
    }
  }

  // ------------------------------------------
  //  I2C
  // ------------------------------------------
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
  // ---------- PRZEBIEG 2: PRZYCISKI + ATTACH PO GRUPIE ----------
  // for (int i = 0; i < channelCount; ++i) {
  //   const auto &c = channels[i];
  //   if (c.gpio < 0)
  //     continue;

  //   if (c.type == CHANNEL_BUTTON || c.type == CHANNEL_BUTTON_INVERTED) {
  //     const GpioFunction *gf = findGpioFuncById(c.index);
  //     if (!gf) {
  //       continue;
  //     }

  //     const bool pullUp = true;
  //     const bool invertLogic = (c.type == CHANNEL_BUTTON_INVERTED);

  //     auto *button = new Supla::Control::Button(c.gpio, pullUp, invertLogic);

  //     // Typ przycisku
  //     Supla::Control::Button::ButtonType bt = Supla::Control::Button::ButtonType::MONOSTABLE;
  //     switch (c.buttonType) {
  //       case 1:
  //         bt = Supla::Control::Button::ButtonType::BISTABLE;
  //         break;
  //       case 2:
  //         bt = Supla::Control::Button::ButtonType::MOTION_SENSOR;
  //         break;
  //       case 3:
  //         bt = Supla::Control::Button::ButtonType::CENTRAL_CONTROL;
  //         break;
  //     }
  //     button->setButtonType(bt);

  //     // ACTION TRIGGER — musi być PRZED attach do relaya
  //     auto *at = new Supla::Control::ActionTrigger();
  //     at->attach(button);
  //     at->getChannel()->setChannelNumber(c.suplaChannelNumber);

  //     const uint8_t group = gf->group;

  //     // PODPINAMY DO WSZYSTKICH PRZEKAŹNIKÓW Z TEJ SAMEJ GROUP
  //     for (int r = 0; r < rt.relayCount; ++r) {
  //       // Grupa musi pasować
  //       if (rt.relayGroup[r] != group)
  //         continue;

  //       // BUTTON → RELAY
  //       rt.relays[r]->attach(button);

  //       // ACTION TRIGGER → RELAY
  //       at->setRelatedChannel(rt.relays[r]);
  //     }
  //   }
  // }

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
