// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ZIGBEE

#include "../network/custom_html_element.h"
#include "zigbee_bridge.h"

namespace Supla {
namespace Html {

struct ZigbeeSourceSelection {
  enum class Kind : uint8_t { None, TuyaDp, Zcl, Invalid } kind = Kind::None;
  uint8_t dp = 0;
  uint16_t cluster = 0;
  uint16_t attribute = 0;
};

class ZigbeeParameter : public Supla::CustomHtmlElement {
 public:
  ZigbeeParameter();
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
#ifdef SUPLA_ZIGBEE_GENERIC
  void startGenericLearning();
  char tuyaPresetMapping[3 * ZigbeeBridge::kMaxTuyaPresetButtons + 1] = {};
  uint8_t tuyaPresetIeee[8] = {};
  bool tuyaPresetApply = false;
  bool portableExportRequested = false;
  bool portablePreviewRequested = false;
  bool genericLearning = false;
  bool editingButton = false;
  bool addingButton = false;
#endif
  uint8_t wizardStep = 0;
  uint8_t wizardIeee[8] = {};
  ZigbeeBridge::DiscoveredDevice wizardDevice = {};
  ZigbeeBridge::MeasurementType measurementType =
      ZigbeeBridge::MeasurementType::TemperatureHumidity;
  ZigbeeBridge::Source temperature = {};
  ZigbeeBridge::Source humidity = {};
  ZigbeeBridge::Source kpop = {};
  ZigbeeSourceSelection sources[4] = {};
  uint16_t kpopCluster = 0;
  uint16_t kpopAttribute = 0;
  uint8_t kpopUnit = 0;
  uint16_t binaryFunction = 0;
  uint8_t batteryDp = 0;
  uint8_t binaryDp = 0;
  ZigbeeBridge::ButtonConfiguration buttonConfigurations[
      ZigbeeBridge::kMaxActionTriggerButtons] = {};
  uint8_t buttonCount = 1;
  uint8_t learningButton = 0xFF;
  uint8_t learningEvent = 0xFF;
  uint32_t learningAfter = 0;
  uint32_t learningStarted = 0;
  bool learningDiscovery = false;
  char learningStatus[160] = {};
  bool saveRequested = false;
  bool relayMeter = true;
  ZigbeeBridge::RelayMeterPreset relayMeterPreset = ZigbeeBridge::RelayMeterPreset::Default;
  ZigbeeBridge::LocalBinding localBindings[3] = {};
  uint8_t localIeee[8] = {};
  uint8_t localEndpoint = 0;
  uint8_t localButton = 0;
  bool localSaveRequested = false;
  uint8_t localFieldsSeen = 0;
  uint8_t functionIeee[8] = {};
  uint8_t functionEndpoint = 0;
  bool functionSaveRequested = false;
  uint8_t unitIeee[8] = {};
  uint8_t unitEndpoint = 0;
  bool unitSaveRequested = false;
};

}  // namespace Html
}  // namespace Supla

#endif
