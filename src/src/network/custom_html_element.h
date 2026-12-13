// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/web_sender.h>
#include <supla/network/html_element.h>
#include <stdint.h>
#include "../device/device_types.h"

namespace Supla {

class EspWebServer;

class CustomHtmlElement : public HtmlElement {
 public:
  enum class MenuGroup : uint8_t { None, Connectivity, Hardware, Integrations, System };

  explicit CustomHtmlElement(const char *url, HtmlSection section = HTML_SECTION_FORM);
  virtual ~CustomHtmlElement() = default;

  virtual void sendCustom(Supla::WebSender *sender) = 0;
  virtual bool customHandleResponse(const char *key, const char *value);
  virtual bool handlePost(Supla::EspWebServer *) { return false; }
  virtual bool isSettingsPage() const { return false; }
  virtual MenuGroup getMenuGroup() const { return MenuGroup::None; }

  static void sendMenu(Supla::WebSender *sender, MenuGroup group);

  const char *getUrl() const {
    return url_;
  }

  static CustomHtmlElement **elements() {
    return registry;
  }

  static uint8_t count() {
    return registryCount;
  }

 private:
  static constexpr uint8_t MAX_ELEMENTS = 6
#if defined(ARDUINO_ARCH_ESP32) && (defined(SUPLA_LAN_W5500) || defined(SUPLA_LAN_RMII))
      + 1
#endif
#ifdef SUPLA_MQTT
      + 1
#endif
#ifdef SUPLA_IO_PARAMETERS
      + 1
#endif
#ifdef SUPLA_RF433
      + 1
#endif
#ifdef SUPLA_ADC
      + 1
#endif
#ifdef SUPLA_HVAC
      + 1
#endif
#ifdef SUPLA_I2C_SENSOR_UI
      + 1
#endif
#ifdef SUPLA_CALCULATED_SENSORS
      + 1
#endif
#ifdef SUPLA_I2C
      + 1
#endif
#ifdef SUPLA_ULTRASONIC
      + 1
#endif
#ifdef SUPLA_VL53L0X
      + 1
#endif
#ifdef SUPLA_IO_EXPANDER
      + 1
#endif
#ifdef SUPLA_DISPLAY
      + 1
#endif
#ifdef SUPLA_ZIGBEE
      + 1
#endif
#ifdef SUPLA_DIRECT_LINKS
      + 1
#endif
#ifdef SUPLA_METER_CALIBRATION
      + 1
#endif
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
      + 1
#endif
      ;

  const char *url_;

  static void registerElement(CustomHtmlElement *el) {
    if (registryCount < MAX_ELEMENTS) {
      registry[registryCount++] = el;
    }
  }

  static CustomHtmlElement *registry[MAX_ELEMENTS];
  static uint8_t registryCount;
};

}  // namespace Supla
