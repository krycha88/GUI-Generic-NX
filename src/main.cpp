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
#endif
#include <supla/network/esp_wifi.h>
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
#include <supla/storage/eeprom.h>
#include <supla/network/html/device_info.h>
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
#ifdef SUPLA_OUTPUT_PROTECTION
#include "src/device/output_protection.h"
#endif

#include "src/template/template_board.h"
#include "src/html/tools_parameter.h"
#include "src/html/device_parameter.h"
#include "src/html/gpio_parameter.h"
#include "src/html/free_memory_display.h"
#include "src/html/auth_parameters.h"
#include "src/html/custom_html_generator.h"
#ifdef SUPLA_SETTINGS_PAGES
#include "src/html/settings_pages.h"
#include "src/html/settings_views.h"
#endif
#include "src/html/local_web_server_parameter.h"
#ifdef SUPLA_I2C_SENSOR_UI
#include "src/sensor/i2c_sensor_parameter.h"
#endif
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
#include <Wire.h>
#include "src/io_expander/io_expander.h"
#endif
#ifdef SUPLA_DIRECT_LINKS
#include "src/sensor/direct_links.h"
#endif
#ifdef SUPLA_OLED
#include "src/display/oled.h"
#endif
#include "src/network/esp_web_server_auth.h"
#ifdef SUPLA_IMPROV_SERIAL
#include "src/network/improv_serial.h"
#endif

Supla::ESPWifi wifi;
#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_LAN_W5500)
Supla::ESPETHSPI ethernet(ETH_PHY_W5500, 1, SUPLA_LAN_CS, SUPLA_LAN_IRQ, SUPLA_LAN_RST, SPI2_HOST, SUPLA_LAN_SCK, SUPLA_LAN_MISO, SUPLA_LAN_MOSI);
#elif defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
Supla::Lan::Ethernet ethernet;
#endif
Supla::LittleFsConfig configSupla(2048);

#define SAVE_PERIOD_NORMAL 5000  // 5 sekund
#define SAVE_PERIOD_METER  600000  // 10 minut
#define STORAGE_OFFSET     0

Supla::Eeprom eeprom(STORAGE_OFFSET);

Supla::CustomHtmlGenerator customHtmlGenerator;
Supla::EspWebServerAuth authServer(&customHtmlGenerator);

ChannelManager cm;

#ifdef SUPLA_IMPROV_SERIAL
DeviceUtils::ImprovSerial improvSerial;
#endif

void setup() {
  Serial.begin(115200);
  Supla::Storage::Init();
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
  Supla::IoExpander::load();
#endif
  uint32_t savePeriod = SAVE_PERIOD_NORMAL;

#if defined(SUPLA_HLW8012) || defined(SUPLA_PZEM) || defined(SUPLA_CSE7766) || defined(SUPLA_CSE7759B) || defined(SUPLA_CSE7761) || defined(SUPLA_BL0939) || defined(SUPLA_INA219)
  savePeriod = SAVE_PERIOD_METER;
#endif
  eeprom.setStateSavePeriod(savePeriod);

  // cleanupChannelsAndI2C();

  // Local web configuration components
  new Supla::Html::DeviceInfo(&SuplaDevice);
  // new Supla::Html::I2Cscanner;
  new Supla::Html::FreeMemoryDisplay;

#ifdef SUPLA_SETTINGS_PAGES
  using Supla::Html::SettingsPageKind;
  auto *wifiSettings = new Supla::Html::SettingsWifiParameters;
  auto *protocolSettings = new Supla::Html::SettingsProtocolParameters;
  auto *deviceNameSettings = new Supla::Html::DeviceNameParameter;
  auto *gpioSettings = new Supla::Html::DeviceParameter;
  new Supla::Html::SettingsPage("/wifi", SettingsPageKind::Wifi, wifiSettings, deviceNameSettings);
  new Supla::Html::SettingsPage("/supla", SettingsPageKind::Supla, protocolSettings);
  new Supla::Html::SettingsPage("/mqtt", SettingsPageKind::Mqtt, protocolSettings);
  new Supla::Html::SettingsPage("/additional", SettingsPageKind::Additional);
  new Supla::Html::SettingsPage("/gpio", SettingsPageKind::Gpio, gpioSettings);
#ifdef SUPLA_HVAC
  new Supla::Html::SettingsPage("/hvac", SettingsPageKind::Hvac);
#endif
#ifdef SUPLA_BUTTON
  new Supla::Html::SettingsButtonMulticlickParameters;
  new Supla::Html::SettingsButtonHoldTimeParameters;
#endif
  new Supla::Html::SettingsStatusLedParameters;
  new Supla::Html::SettingsLocalWebServerParameter;
#else
  new Supla::Html::WifiParameters;
#endif
#if defined(ARDUINO_ARCH_ESP32) && (defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII))
#ifdef SUPLA_SETTINGS_PAGES
  auto *ethernetSettings = new Supla::Html::SettingsEthernetParameters;
  new Supla::Html::SettingsPage("/ethernet", SettingsPageKind::Ethernet, ethernetSettings);
#elif defined(SUPLA_LAN_RMII)
  new Supla::Html::LanEthernetParameters;
#else
  new Supla::Html::EthernetParameters;
#endif
#endif
#ifndef SUPLA_SETTINGS_PAGES
  new Supla::Html::DeviceNameParameter;
#endif

#ifndef SUPLA_SETTINGS_PAGES
  new Supla::Html::ProtocolParameters;
#endif

#ifndef SUPLA_SETTINGS_PAGES
  new Supla::Html::DeviceParameter;
#endif

#ifndef SUPLA_SETTINGS_PAGES
#ifdef SUPLA_BUTTON
  new Supla::Html::ButtonMulticlickParameters;
  new Supla::Html::ButtonHoldTimeParameters;
#endif

  new Supla::Html::StatusLedParameters;
  new Supla::Html::LocalWebServerParameter;
#endif

#ifdef SUPLA_IO_PARAMETERS
  new Supla::Html::IoParameter;
#endif

#ifdef SUPLA_I2C_SENSOR_UI
  new Supla::Html::I2CSensorParameter;
#endif

#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
  new Supla::IoExpander::Parameter;
#endif

#ifdef SUPLA_OLED
  new Supla::Html::OledParameter;
#endif

  new Supla::Html::AuthParameters(&authServer);

  new Supla::Html::ToolsParameter(&authServer);
#ifdef SUPLA_ZIGBEE
  new Supla::Html::ZigbeeParameter;
#endif

  if (!loadChannels()) {
#ifdef TEMPLATE_JSON
    Supla::Html::TemplateParameter::applyTemplateToChannels(TEMPLATE_JSON);
#else
    Supla::Html::TemplateParameter::applyTemplateToChannels("{\"GPIO\":[0,0,544]}");
#endif
  }

#ifdef SUPLA_OUTPUT_PROTECTION
  OutputProtection::load();
#endif

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
  Supla::Lan::loadRuntime();
#endif
  cm.processAllChannels(config.channels, config.channelCount);
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
  if (cm.sdaPin >= 0 && cm.sclPin >= 0)
    Wire.begin(cm.sdaPin, cm.sclPin);
  Supla::IoExpander::setup();
#endif
  cm.initializeAll();
#ifdef SUPLA_ZIGBEE
  ZigbeeBridge::begin();
#endif
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017) || defined(SUPLA_PCA9685)
  Supla::IoExpander::connectButtons(cm);
#endif
#ifdef SUPLA_DIRECT_LINKS
  setupDirectLinks();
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
#ifdef SUPLA_ZIGBEE
  ZigbeeBridge::loop();
#endif

  SuplaDevice.iterate();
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
