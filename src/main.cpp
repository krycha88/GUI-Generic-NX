#include <SuplaDevice.h>

#include <supla/network/esp_web_server.h>
#include <supla/network/html/wifi_parameters.h>
#include <supla/network/html/i2cscanner.h>
#include <supla/network/html/button_multiclick_parameters.h>
#include <supla/network/esp_wifi.h>
#include <supla/device/status_led.h>
#include <supla/storage/littlefs_config.h>
#include <supla/network/html/device_info.h>
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#include <supla/network/html/button_update.h>
#include <supla/network/html/button_type_parameters.h>
#include <supla/network/html/button_hold_time_parameters.h>

#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

#include "storage.h"
#include "i2c_sensor_parameter.h"
#include "device_parameter.h"
#include "button_parameter.h"
#include "template_board.h"
#include "channel_manager.h"
#include "oled.h"

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla;
Supla::EspWebServer suplaServer;
ChannelManager cm;

void setup() {
  Serial.begin(115200);
  Supla::Storage::Init();
  // cleanupChannels();

  // HTML www component
  new Supla::Html::DeviceInfo(&SuplaDevice);
  //new Supla::Html::I2Cscanner;
  new Supla::Html::WifiParameters;
  new Supla::Html::ButtonMulticlickParameters;
  new Supla::Html::ButtonHoldTimeParameters;
  new Supla::Html::StatusLedParameters;
  new Supla::Html::DeviceParameter;
  new Supla::Html::ButtonParameter;
  new Supla::Html::ProtocolParameters;
  new Supla::Html::I2CSensorParameter;
  new Supla::Html::TemplateParameter;
  new Supla::Html::OledParameter;
  
  loadChannels();

  cm.processAllChannels(channels, channelCount);
  cm.initializeAll();

  // --- WiFi Stability Test ---
#ifdef ARDUINO_ARCH_ESP8266
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setPhyMode(WIFI_PHY_MODE_11G);
  WiFi.setOutputPower(20.5);
  WiFi.setAutoConnect(true);
  WiFi.persistent(false);
#endif

#ifdef ARDUINO_ARCH_ESP32
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
#endif

  SuplaDevice.setInitialMode(Supla::InitialMode::StartInCfgMode);
  wifi.setSSLEnabled(false);
  SuplaDevice.setSwVersion(BUILD_VERSION);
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
