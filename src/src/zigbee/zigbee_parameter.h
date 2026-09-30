#pragma once

#ifdef SUPLA_ZIGBEE

#include "../network/custom_html_element.h"
#include "zigbee_bridge.h"

namespace Supla {
namespace Html {

class ZigbeeParameter : public Supla::CustomHtmlElement {
 public:
  ZigbeeParameter();
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  uint8_t wizardStep = 0;
  uint8_t wizardIeee[8] = {};
  ZigbeeBridge::MeasurementType measurementType =
      ZigbeeBridge::MeasurementType::TemperatureHumidity;
  ZigbeeBridge::Source temperature = {};
  ZigbeeBridge::Source humidity = {};
  ZigbeeBridge::Source illuminance = {};
  uint8_t batteryDp = 0;
  uint8_t motionDp = 0;
  bool saveRequested = false;
};

}  // namespace Html
}  // namespace Supla

#endif
