// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

// TODO wsparcie dla ATH10

#include <SuplaDevice.h>

#ifdef SUPLA_ZIGBEE
#include "src/zigbee/zigbee_bridge.h"
#include "src/zigbee/zigbee_parameter.h"
#endif

#include <supla/network/esp_web_server.h>
#include <supla/network/html/wifi_parameters.h>
#ifdef SUPLA_BUTTON
#include <supla/network/html/button_multiclick_parameters.h>
#include <supla/network/html/button_hold_time_parameters.h>
#include "src/html/config_gesture_settings.h"
#endif
#include "src/network/device_wifi.h"
#include "src/network/lan_config.h"
#if defined(SUPLA_LAN_W5500) && defined(SUPLA_LAN_RMII)
#error "Select only one LAN module"
#endif
#if defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII)
#ifndef ARDUINO_ARCH_ESP32
#error "SUPLA LAN requires ESP32"
#else
#include <supla/network/html/ethernet_parameters.h>
#ifdef SUPLA_LAN_W5500
#include <supla/network/esp32ethspi.h>
#else
#ifndef CONFIG_IDF_TARGET_ESP32
#error "LAN8720 requires classic ESP32 with RMII support"
#else
#include <supla/network/esp32eth.h>
#endif
#endif
#endif
#endif
#include <supla/device/status_led.h>
#include <supla/storage/littlefs_config.h>
#include "src/device/meter_state_eeprom.h"
#ifdef SUPLA_MB85RC64TA
#include "src/device/mb85rc64ta.h"
#endif
#include "src/html/device_info.h"
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#ifdef SUPLA_HTTP_UPDATE
#include <supla/network/html/button_update.h>
#endif
#include <supla/protocol/supla_srpc.h>
#include <supla/actions.h>

#include "src/device/storage.h"
#include "src/device/device_utils.h"
#include "src/device/channel_manager.h"
#ifdef SUPLA_CALCULATED_SENSORS
#include "src/sensor/calculated_sensors.h"
#endif
#ifdef SUPLA_DISTANCE_SENSOR
#include "src/sensor/distance_sensor_parameter.h"
#endif
#ifdef SUPLA_OUTPUT_PROTECTION
#include "src/device/output_protection.h"
#endif
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
#include "src/lua/lua_device.h"
#endif

#include "src/template/template_board.h"
#include "src/html/tools_parameter.h"
#include "src/html/device_parameter.h"
#include "src/html/gpio_parameter.h"
#ifdef SUPLA_ADC
#include "src/sensor/AdcPin.h"
#endif
#include "src/html/free_memory_display.h"
#include "src/html/auth_parameters.h"
#include "src/html/custom_html_generator.h"
#include "src/html/i2c_diagnostics.h"
#include "src/html/settings_pages.h"
#include "src/html/mqtt_settings_page.h"
#ifdef SUPLA_MQTT
#include <supla/protocol/esp_mqtt.h>
#include <supla/protocol/arduino_mqtt.h>
#endif
#include "src/html/settings_views.h"
#include "src/html/local_web_server_parameter.h"
#ifdef SUPLA_I2C_SENSOR_UI
#include "src/sensor/i2c_sensor_parameter.h"
#endif
#ifdef SUPLA_IO_EXPANDER
#include <Wire.h>
#include "src/io_expander/io_expander.h"
#endif
#ifdef SUPLA_DIRECT_LINKS
#include "src/sensor/direct_links.h"
#endif
#ifdef SUPLA_DISPLAY
#include "src/display/display_common.h"
#endif
#include "src/network/esp_web_server_auth.h"
#if defined(CONFIG_IDF_TARGET_ESP32S3) && (defined(BOARD_HAS_PSRAM) || defined(CONFIG_SPIRAM))
#include <esp_arduino_version.h>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>
#if ESP_ARDUINO_VERSION_MAJOR == 3 && defined(MBEDTLS_PLATFORM_MEMORY) && !defined(CONFIG_MBEDTLS_CUSTOM_MEM_ALLOC) && \
    !defined(MBEDTLS_PLATFORM_CALLOC_MACRO) && !defined(MBEDTLS_PLATFORM_FREE_MACRO)
#define SUPLA_TLS_PSRAM_ALLOCATOR
static void *tlsCalloc(size_t count, size_t size) {
  if (size && count > SIZE_MAX / size) return nullptr;
  if (count * size >= 4096) {
    void *block = heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (block) return block;
  }
  return heap_caps_calloc(count, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
#endif
#endif
#ifdef SUPLA_IMPROV_SERIAL
#include "src/network/improv_serial.h"
#endif

DeviceWifi wifi;
#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_LAN_W5500)
Supla::ESPETHSPI ethernet(ETH_PHY_W5500, 1, SUPLA_LAN_CS, SUPLA_LAN_IRQ, SUPLA_LAN_RST, SPI2_HOST, SUPLA_LAN_SCK, SUPLA_LAN_MISO, SUPLA_LAN_MOSI);
#elif defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
Supla::Lan::Ethernet ethernet;
#endif
Supla::LittleFsConfig configSupla(2048);

#define SAVE_PERIOD_NORMAL 5000  // 5 sekund
#define SAVE_PERIOD_WITH_METER 600000  // 10 minut dla wspolnego stanu
#define STORAGE_OFFSET     0

#ifdef SUPLA_LOCAL_METER_STATE
MeterStateEeprom eeprom(STORAGE_OFFSET);
#else
Supla::Eeprom eeprom(STORAGE_OFFSET);
#endif

Supla::CustomHtmlGenerator customHtmlGenerator;
Supla::EspWebServerAuth authServer(&customHtmlGenerator);

#ifdef SUPLA_RF433
#include "src/rf/rf433.h"
#endif

ChannelManager cm;

#ifdef SUPLA_IMPROV_SERIAL
DeviceUtils::ImprovSerial improvSerial;
#endif

void setup() {
#ifdef SUPLA_TLS_PSRAM_ALLOCATOR
  if (heap_caps_get_total_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) > 0) {
    mbedtls_platform_set_calloc_free(tlsCalloc, heap_caps_free);
  }
#endif
#if !defined(SUPLA_RF433) || !defined(ARDUINO_ARCH_ESP8266)
  Serial.begin(115200);
#endif
  Supla::Storage::Init();
  uint32_t savePeriod = SAVE_PERIOD_NORMAL;

#if defined(SUPLA_LOCAL_METER_STATE) || defined(SUPLA_PZEM) || defined(SUPLA_CSE7759B)
  savePeriod = SAVE_PERIOD_WITH_METER;
#endif
  eeprom.setStateSavePeriod(savePeriod);

  // cleanupChannelsAndI2C();

  // Local web configuration components
  new Supla::Html::CustomDeviceInfo(&SuplaDevice);
  // new Supla::Html::I2Cscanner;
  new Supla::Html::FreeMemoryDisplay;

  using Supla::Html::SettingsPageKind;
  auto *wifiSettings = new Supla::Html::SettingsWifiParameters;
  auto *protocolSettings = new Supla::Html::SettingsProtocolParameters;
  auto *deviceNameSettings = new Supla::Html::DeviceNameParameter;
  auto *gpioSettings = new Supla::Html::DeviceParameter;
  new Supla::Html::SettingsPage("/wifi", SettingsPageKind::Wifi, wifiSettings, deviceNameSettings);
#if defined(ARDUINO_ARCH_ESP32) && (defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII))
  auto *ethernetSettings = new Supla::Html::SettingsEthernetParameters;
  new Supla::Html::SettingsPage("/ethernet", SettingsPageKind::Ethernet, ethernetSettings);
#endif
  new Supla::Html::SettingsPage("/supla", SettingsPageKind::Supla, protocolSettings);
#ifdef SUPLA_MQTT
  new Supla::Html::MqttSettingsPage(protocolSettings);
#ifdef ARDUINO_ARCH_ESP32
  new Supla::Protocol::EspMqtt(&SuplaDevice);
#else
  new Supla::Protocol::ArduinoMqtt(&SuplaDevice);
#endif
#endif
  new Supla::Html::SettingsPage("/additional", SettingsPageKind::Additional);
  new Supla::Html::SettingsPage("/gpio", SettingsPageKind::Gpio, gpioSettings);
#ifdef SUPLA_IO_PARAMETERS
  new Supla::Html::IoParameter;
#endif
#ifdef SUPLA_ADC
  new Adc::Parameter;
#endif
#ifdef SUPLA_HVAC
  new Supla::Html::SettingsPage("/hvac", SettingsPageKind::Hvac);
#endif
#ifdef SUPLA_BUTTON
  new Supla::Html::SettingsButtonMulticlickParameters;
  new Supla::Html::SettingsButtonHoldTimeParameters;
  new Supla::Html::ConfigGestureSettings;
#endif
  new Supla::Html::SettingsStatusLedParameters;
  new Supla::Html::SettingsLocalWebServerParameter;





#ifdef SUPLA_I2C_SENSOR_UI
  new Supla::Html::I2CSensorParameter;
#endif
#ifdef SUPLA_CALCULATED_SENSORS
  new Supla::Html::CalculatedSensorsParameter;
#endif
#ifdef SUPLA_I2C
  static Supla::Html::I2cDiagnostics i2cDiagnostics;
#endif
#ifdef SUPLA_ULTRASONIC
  new Supla::Html::UltrasonicParameter;
#endif
#ifdef SUPLA_VL53L0X
  new Supla::Html::UltrasonicParameter(true);
#endif

#ifdef SUPLA_IO_EXPANDER
  new Supla::IoExpander::Parameter;
#endif

#ifdef SUPLA_DISPLAY
  new Supla::Html::OledParameter;
#endif

  new Supla::Html::AuthParameters(&authServer);

  new Supla::Html::ToolsParameter(&authServer);
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
  NxLua::registerPage();
#endif
#ifdef SUPLA_ZIGBEE
  new Supla::Html::ZigbeeParameter;
#endif

#ifdef SUPLA_RF433
  Rf433::load();
#endif
  if (!loadChannels()) {
#ifdef TEMPLATE_JSON
    Supla::Html::TemplateParameter::applyTemplateToChannels(TEMPLATE_JSON);
#else
    Supla::Html::TemplateParameter::applyTemplateToChannels("{\"GPIO\":[0,0,544]}");
#endif
  }
#ifdef SUPLA_RF433
  Rf433::startSerialConsole();
#endif

#ifdef SUPLA_IO_EXPANDER
  Supla::IoExpander::load();
#endif

#ifdef SUPLA_OUTPUT_PROTECTION
  OutputProtection::load();
#endif

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
  Supla::Lan::loadRuntime();
#endif
  cm.processAllChannels(config.channels, config.channelCount);
#ifdef SUPLA_IO_EXPANDER
  if (cm.sdaPin >= 0 && cm.sclPin >= 0)
    Wire.begin(cm.sdaPin, cm.sclPin);
  Supla::IoExpander::setup();
#endif
  cm.initializeAll();
#ifdef SUPLA_MB85RC64TA
  if (cm.sdaPin >= 0 && cm.sclPin >= 0) Mb85rc64ta::select(Wire);
#endif
#ifdef SUPLA_ZIGBEE
  ZigbeeBridge::begin();
#endif
#ifdef SUPLA_IO_EXPANDER
  Supla::IoExpander::connectButtons(cm);
#endif
#ifdef SUPLA_DIRECT_LINKS
  setupDirectLinks();
#endif
#ifdef SUPLA_RF433
  Rf433::begin(cm, authServer);
#endif

  SuplaDevice.setInitialMode(Supla::InitialMode::StartInCfgMode);
#ifdef ARDUINO_ARCH_ESP8266
  wifi.setSSLEnabled(false);
#endif

  SuplaDevice.setSwVersion(BUILD_VERSION);
  
  SuplaDevice.begin(25);

#ifdef SUPLA_OUTPUT_PROTECTION
  OutputProtection::bind();
#endif

  DeviceUtils::setupWiFiStability();
#ifdef SUPLA_IMPROV_SERIAL
  improvSerial.begin();
#endif
}

void loop() {
#ifdef SUPLA_RF433
  Rf433::loop();
#endif
#ifdef SUPLA_ZIGBEE
  ZigbeeBridge::loop();
#endif

  SuplaDevice.iterate();
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
  NxLua::iterate();
#endif
#ifdef SUPLA_IMPROV_SERIAL
  improvSerial.loop();
#endif

  static bool localWebServerStarted = false;
  uint8_t localWebServerEnabled = 1;
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg)
    cfg->getUInt8(Supla::Html::LocalWebServerTag, &localWebServerEnabled);
  if (localWebServerEnabled && !localWebServerStarted) {
    if (Supla::Network::IsReady()) {
      localWebServerStarted = true;
      SuplaDevice.handleAction(0, Supla::START_LOCAL_WEB_SERVER);
    }
  }

  delay(1);
}
