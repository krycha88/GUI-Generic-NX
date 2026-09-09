#include <SuplaDevice.h>

#include <supla/network/esp_web_server.h>
#include <supla/network/html/wifi_parameters.h>
#include <supla/network/html/i2cscanner.h>
#include <supla/network/html/button_multiclick_parameters.h>
#include <supla/network/esp_wifi.h>
#include <supla/device/status_led.h>
#include <supla/storage/littlefs_config.h>
#include <supla/storage/eeprom.h>
#include <supla/network/html/device_info.h>
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#include <supla/network/html/button_update.h>
#include <supla/network/html/button_type_parameters.h>
#include <supla/network/html/button_hold_time_parameters.h>
#include <supla/protocol/supla_srpc.h>
#include <supla/actions.h>

#include "src/device/storage.h"
#include "src/device/device_utils.h"
#include "src/template/template_board.h"
#include "src/device/channel_manager.h"

#include "src/html/device_parameter.h"
#include "src/html/button_parameter.h"
#include "src/html/firmware_update_parameter.h"
#include "src/html/free_memory_display.h"
#include "src/update/HTTPUpdateServer.h"
#include "src/html/auth_parameters.h"
#include "src/html/custom_html_generator.h"
#include "src/html/HLWCalibrationParameters.h"

#include "src/sensor/i2c_sensor_parameter.h"
#include "src/display/oled.h"
#include "src/network/esp_web_server_auth.h"

#define LOOP_INTERVAL 16
uint32_t last_loop = 0;

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla;

#define SAVE_PERIOD_NORMAL 5000  // 5 sekund
#define SAVE_PERIOD_METER  600000  // 10 minut
#define STORAGE_OFFSET     0

Supla::Eeprom eeprom(STORAGE_OFFSET);

Supla::CustomHtmlGenerator customHtmlGenerator;
Supla::EspWebServerAuth authServer(&customHtmlGenerator);

ChannelManager cm;

void setup() {
  Serial.begin(115200);
  Supla::Storage::Init();
  uint32_t savePeriod = SAVE_PERIOD_NORMAL;

#if defined(SUPLA_CSE7766) || defined(SUPLA_CSE7759B)
  savePeriod = SAVE_PERIOD_METER;
#else
  eeprom.setStateSavePeriod(savePeriod);
#endif

  // cleanupChannelsAndI2C();

  // HTML www component
  new Supla::Html::DeviceInfo(&SuplaDevice);
  // new Supla::Html::I2Cscanner;
  new Supla::Html::FreeMemoryDisplay;

  new Supla::Html::WifiParameters;

  //new Supla::Html::ProtocolParameters;
  new Supla::Html::DeviceParameter;

#ifdef SUPLA_BUTTON
  new Supla::Html::ButtonMulticlickParameters;
  new Supla::Html::ButtonHoldTimeParameters;
#endif

  new Supla::Html::StatusLedParameters;

#ifdef SUPLA_BUTTON
  new Supla::Html::ButtonParameter;
#endif

#ifdef SUPLA_I2C
  new Supla::Html::I2CSensorParameter;
#endif

  new Supla::Html::TemplateParameter;
  
#ifdef SUPLA_OLED
  new Supla::Html::OledParameter;
#endif

  // new Supla::Html::FirmwareUpdateParameter;
  new Supla::Html::HTTPUpdateServer(&authServer);
  new Supla::Html::AuthParameters;

  loadChannels();

  cm.processAllChannels(config.channels, config.channelCount);
  cm.initializeAll();

  SuplaDevice.setInitialMode(Supla::InitialMode::StartInCfgMode);
  wifi.setSSLEnabled(false);

  SuplaDevice.setSwVersion(BUILD_VERSION);
  SuplaDevice.begin();

  DeviceUtils::setupWiFiStability();
}

void loop() {
  uint32_t now = millis();

  if ((uint32_t)(now - last_loop) >= LOOP_INTERVAL) {
    SuplaDevice.iterate();

    last_loop += LOOP_INTERVAL;
    if ((uint32_t)(now - last_loop) >= LOOP_INTERVAL)
      last_loop = now;

    delay(1);
  }

  static bool LOCAL_WEB_SERVER = false;
  if (!LOCAL_WEB_SERVER) {
    if (Supla::Network::IsReady()) {
      LOCAL_WEB_SERVER = true;
      SuplaDevice.handleAction(0, Supla::START_LOCAL_WEB_SERVER);
    }
  }
}