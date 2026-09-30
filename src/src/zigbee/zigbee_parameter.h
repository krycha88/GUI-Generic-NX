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
  ZigbeeBridge::Source kpop = {};
  uint16_t kpopCluster = 0;
  uint16_t kpopAttribute = 0;
  uint8_t batteryDp = 0;
  uint8_t motionDp = 0;
  ZigbeeBridge::ButtonSignature buttonSignatures[3] = {};
  uint8_t learningEvent = 0xFF;
  uint32_t learningAfter = 0;
  bool saveRequested = false;
  ZigbeeBridge::LocalBinding localBindings[3] = {};
  uint8_t localIeee[8] = {};
  uint8_t localEndpoint = 0;
  uint8_t localButton = 0;
  bool localSaveRequested = false;
  uint8_t localFieldsSeen = 0;
};

}  // namespace Html
}  // namespace Supla

#endif
