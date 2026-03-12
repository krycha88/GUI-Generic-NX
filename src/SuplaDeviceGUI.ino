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

#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <DHT_U.h>

#include "device_config.h"
#include "device_parameter.h"
#include "button_parameter.h"

#define SDA_PIN 21
#define SCL_PIN 22

#define RED_PIN         4
#define GREEN_PIN       5
#define BLUE_PIN        12
#define BRIGHTNESS_PIN  13
#define BUTTON_PIN      0
#define STATUS_LED_GPIO 2

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla;

Supla::Device::StatusLed statusLed(STATUS_LED_GPIO, true);  // inverted state
Supla::EspWebServer suplaServer;

void setup() {
  Serial.begin(115200);
  Supla::Storage::Init();
  // HTML www component
  new Supla::Html::DeviceInfo(&SuplaDevice);
  new Supla::Html::WifiParameters;
  new Supla::Html::ProtocolParameters;
  new Supla::Html::ButtonMulticlickParameters();
  new Supla::Html::ButtonHoldTimeParameters();
  new Supla::Html::DeviceParameter();
  new Supla::Html::ButtonParameter();

  loadChannels();

  // Czyścimy runtimeChannels, aby nie było starych wskaźników
  // Czyścimy runtimeChannels
  for (auto &rt : runtimeChannels) {
    for (auto r : rt.relays) delete r;
    for (auto b : rt.buttons) delete b;
  }
  runtimeChannels.clear();
  runtimeChannels.resize(channelCount);

  for (int i = 0; i < channelCount; i++) {
    auto &c = channels[i];
    auto &rt = runtimeChannels[i];

    switch (c.type) {
      case CHANNEL_RELAY:
      case CHANNEL_RELAY_INVERTED: {
        auto relay = new Supla::Control::Relay(c.gpio, true, true);
        relay->keepTurnOnDuration();
        relay->setDefaultStateRestore();
        relay->getChannel()->setDefault(SUPLA_CHANNELFNC_POWERSWITCH);
        rt.relays.push_back(relay);
        break;
      }

      case CHANNEL_BUTTON:
      case CHANNEL_BUTTON_INVERTED: {
        auto button = new Supla::Control::Button(c.gpio, true, true);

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
          default:
            bt = Supla::Control::Button::ButtonType::MONOSTABLE;
            break;
        }

        button->setButtonType(bt);
        rt.buttons.push_back(button);
        break;
      }

      case CHANNEL_DHT22:
        new Supla::Sensor::DHT(c.gpio, DHT22);
        break;

      case CHANNEL_DS18x20:
        //    new Supla::Sensor::DS18x20(c.gpio);
        break;

      default:
        break;
    }
  }

  attachButtons();

  // Po utworzeniu wszystkich przycisków i przekaźników, przypisz je

  // // fallback jeśli relay nie istnieje
  // else if (buttons[i] && relays[1]) {

  //   Serial.print("Attach BUTTON ");
  //   Serial.print(i);
  //   Serial.println(" -> RELAY 1 (fallback)");

  //   relays[1]->attach(buttons[i]);
  // }

  // new Supla::Html::StatusLedParameters;
  //  new Supla::Html::ButtonMulticlickParameters;
  //  new Supla::Html::ButtonHoldTimeParameters;
  // new Supla::Html::ButtonUpdate(&suplaServer);
  // new Supla::Html::DeviceParameter();

  // Wire.begin(SDA_PIN, SCL_PIN);
  // new Supla::Html::I2Cscanner();

  // auto cfgButton = new Supla::Control::Button(BUTTON_PIN, true, true);
  // cfgButton->configureAsConfigButton(&SuplaDevice);

  //   sensorType = cfgGetUInt32(SENSOR_TYPE, 0, 0, 5);
  // Serial.println("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  // Serial.println(sensorType);

  // auto type = new Supla::Html::SelectInputParameter(TYP_WLACZNIKA, "Typ włącznika");
  // type->registerValue("Bistabilny", 0);
  // type->registerValue("Monostabilny", 1);

  // auto mySelect = new Supla::Html::SelectInputParameter(SENSOR_TYPE, "Test Input");
  // mySelect->registerValue("key1", 0);
  // mySelect->registerValue("key2", 1);
  // mySelect->registerValue("key3", 2);

  // if (Supla::Storage::ConfigInstance()->getString(DEV_NAME, devName, 30)) {
  //   SUPLA_LOG_DEBUG("# Param[%s]: %s", DEV_NAME, devName);
  // }
  // else {
  //   SUPLA_LOG_DEBUG("# Param[%s] is not set", DEV_NAME);
  // }

  // nazwa urządzenia
  //  new Supla::Html::CustomTextParameter(DEV_NAME, "Nazwa testowa", 30);

  // selectMode = cfgGetUInt32(SELECT_MODE, 0, 0, 5);
  // typ_tasmy = cfgGetUInt32(TYP_TASMY, 0, 0, 10);
  // Typ_Wlacznika = cfgGetUInt32(TYP_WLACZNIKA, 0, 0, 3);

  // btnStep = cfgGetInt32(BUTTON_STEP, 1, 1, 20);
  // fadeEffect_ = cfgGetInt32(FADE_EFFECT, 2000, 1, 3000);
  // iterationDelay = cfgGetInt32(ITERATION_DELAY, 2000, 1, 5000);

  // ilosc_diod = cfgGetUInt32(ILOSC_DIOD, 180, 0, 600);
  // Predkosc = cfgGetUInt32(PARAM3, 10, 0, 1000);

  // Serial.println("==== Konfiguracja ====");

  // Serial.print("selectMode: ");
  // Serial.println(selectMode);

  // Serial.print("typ_tasmy: ");
  // Serial.println(typ_tasmy);

  // Serial.print("Typ_Wlacznika: ");
  // Serial.println(Typ_Wlacznika);

  // Serial.print("btnStep: ");
  // Serial.println(btnStep);

  // Serial.print("fadeEffect_: ");
  // Serial.println(fadeEffect_);

  // Serial.print("iterationDelay: ");
  // Serial.println(iterationDelay);

  // Serial.print("ilosc_diod: ");
  // Serial.println(ilosc_diod);

  // Serial.print("Predkosc: ");
  // Serial.println(Predkosc);

  // auto rgbw = new Supla::Control::RGBWLeds(RED_PIN, GREEN_PIN, BLUE_PIN, BRIGHTNESS_PIN);
  // auto button = new Supla::Control::Button(BUTTON_PIN, true, true);
  // button->setButtonType(Supla::Control::Button::ButtonType::MONOSTABLE);

  // button->setMulticlickTime(200);
  // button->setHoldTime(400);
  // button->repeatOnHoldEvery(35);

  // auto buttonGroup = new Supla::Control::GroupButtonControlRgbw;

  // buttonGroup->attach(button);
  // buttonGroup->addToGroup(rgbw);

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
