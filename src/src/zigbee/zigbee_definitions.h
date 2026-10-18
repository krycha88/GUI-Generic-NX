// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ZIGBEE

#include "zigbee_bridge.h"

namespace ZigbeeDefinitions {
constexpr uint8_t kProfileBase = 0x80;
enum : uint8_t { Query = 1, ManualOnly = 2 };
enum class ButtonProtocol : uint8_t { None, TuyaOnOff };
enum class ButtonAction : uint8_t { Single, Double, Hold };

struct Definition {
  uint8_t id;
  const char *manufacturer;
  const char *model;
  uint8_t signature;
  ZigbeeBridge::MeasurementType measurementType;
  ZigbeeBridge::Source temperature;
  ZigbeeBridge::Source humidity;
  uint8_t batteryDp;
  uint8_t flags;
  uint8_t binaryDp;
  ZigbeeBridge::Source kpop;
  uint8_t kpopUnit;
  ButtonProtocol buttonProtocol;
  uint8_t buttonCount;
};

const Definition *find(const ZigbeeInterview::Info &device);
const Definition *suggestedMapping(const char *manufacturer, const char *model);
const Definition *byProfileId(uint8_t profileId);
uint8_t profileId(const Definition &definition);
bool decodeButton(const Definition &definition, uint16_t cluster,
                  uint8_t command, const uint8_t *payload, uint16_t length,
                  uint8_t endpoint,
                  ZigbeeBridge::PhysicalButtonIdentity *button,
                  ButtonAction *action);
}

#endif
