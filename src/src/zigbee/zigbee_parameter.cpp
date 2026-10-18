// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zigbee_parameter.h"

#ifdef SUPLA_ZIGBEE

#include "zigbee_bridge.h"
#include "zigbee_interview.h"
#include "zigbee_capabilities.h"
#include "zigbee_definitions.h"
#include "../html/web_message.h"
#include "../network/flash_web.h"
#include "../device/channel_manager.h"
#include "../device/device_config.h"
#include <supla/channels/channel.h>
#include <supla/channels/binary_sensor_channel.h>
#include <supla/log_wrapper.h>

#include <cstring>
#include <cstdio>
#include <cstdlib>

extern ChannelManager cm;

namespace {
bool learningCommand(const uint8_t ieee[8], ZigbeeBridge::LastCommand *command,
                     uint32_t after = 0, bool next = false) {
#ifdef SUPLA_ZIGBEE_GENERIC
  return ZigbeeBridge::getLearningCommand(ieee, command, after, next);
#else
  (void)ieee;
  (void)after;
  (void)next;
  return ZigbeeBridge::getLastCommand(command);
#endif
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

bool parseNetworkAction(const char *value, const char *prefix, uint8_t ieee[8]) {
  const size_t offset = strlen(prefix);
  if (!value || strncmp(value, prefix, offset) != 0 ||
      strlen(value) != offset + 16)
    return false;
  for (uint8_t i = 0; i < 8; ++i) {
    const int high = hexDigit(value[offset + 2 * i]);
    const int low = hexDigit(value[offset + 1 + 2 * i]);
    if (high < 0 || low < 0) return false;
    ieee[7 - i] = (high << 4) | low;
  }
  return true;
}

const char *interviewState(ZigbeeInterview::State state) {
  switch (state) {
    case ZigbeeInterview::State::Joined: return "Waiting";
    case ZigbeeInterview::State::Interviewing: return "Interviewing";
    case ZigbeeInterview::State::Ready: return "Ready";
    case ZigbeeInterview::State::Partial: return "Partial";
    case ZigbeeInterview::State::Failed: return "Failed";
    case ZigbeeInterview::State::Left: return "Left";
  }
  return "Unknown";
}

bool parseDevice(const char *value, const char *prefix, uint8_t ieee[8], uint8_t *endpoint) {
  const size_t offset = strlen(prefix);
  if (!value || strncmp(value, prefix, offset) != 0 ||
      strlen(value) != offset + 19 || value[offset + 16] != ':')
    return false;
  for (uint8_t i = 0; i < 8; ++i) {
    const int high = hexDigit(value[offset + 2 * i]);
    const int low = hexDigit(value[offset + 1 + 2 * i]);
    if (high < 0 || low < 0) return false;
    ieee[7 - i] = (high << 4) | low;
  }
  const int high = hexDigit(value[offset + 17]);
  const int low = hexDigit(value[offset + 18]);
  if (high < 0 || low < 0) return false;
  *endpoint = (high << 4) | low;
  return *endpoint != 0;
}

bool parseLocalAction(const char *value, uint8_t ieee[8], uint8_t *endpoint,
                      uint8_t *button) {
  constexpr size_t prefixSize = sizeof("local:") - 1;
  if (!value || strncmp(value, "local:", prefixSize) != 0 ||
      strlen(value) != prefixSize + 21 || value[prefixSize + 19] != ':' ||
      value[prefixSize + 20] < '0' || value[prefixSize + 20] > '4')
    return false;
  char device[32] = {};
  memcpy(device, value, prefixSize + 19);
  if (!parseDevice(device, "local:", ieee, endpoint)) return false;
  *button = value[prefixSize + 20] - '0';
  return true;
}

uint8_t parseByte(const char *value) {
  if (!value || !*value) return 0;
  char *end = nullptr;
  const long parsed = strtol(value, &end, 10);
  return *end || parsed < 1 || parsed > 255 ? 0 : static_cast<uint8_t>(parsed);
}

Supla::Html::ZigbeeSourceSelection parseSourceSelection(const char *value) {
  Supla::Html::ZigbeeSourceSelection source = {};
  if (value && strcmp(value, "N") == 0) return source;
  source.kind = Supla::Html::ZigbeeSourceSelection::Kind::Invalid;
  if (!value) return source;
  if (value[0] == 'D') {
    source.dp = parseByte(value + 1);
    if (source.dp)
      source.kind = Supla::Html::ZigbeeSourceSelection::Kind::TuyaDp;
  } else if (value[0] == 'Z' && strlen(value) == 9) {
    uint32_t address = 0;
    for (uint8_t i = 1; i < 9; ++i) {
      const int digit = hexDigit(value[i]);
      if (digit < 0) return source;
      address = (address << 4) | digit;
    }
    source.cluster = address >> 16;
    source.attribute = address;
    source.kind = Supla::Html::ZigbeeSourceSelection::Kind::Zcl;
  }
  return source;
}

const char *measurementName(ZigbeeBridge::MeasurementType type) {
  switch (type) {
    case ZigbeeBridge::MeasurementType::Temperature: return "Temperature";
    case ZigbeeBridge::MeasurementType::TemperatureHumidity: return "Temperature + humidity";
    case ZigbeeBridge::MeasurementType::Humidity: return "Humidity";
    case ZigbeeBridge::MeasurementType::VirtualBinary: return "VirtualBinary";
    case ZigbeeBridge::MeasurementType::ActionTrigger: return "Button (ActionTrigger)";
    case ZigbeeBridge::MeasurementType::Relay: return "Relay / Socket";
    case ZigbeeBridge::MeasurementType::ElectricityMeter: return "Electricity meter";
    case ZigbeeBridge::MeasurementType::Lighting: return "RGB + CCT";
    case ZigbeeBridge::MeasurementType::Kpop: return "General-purpose measurement (KPOP)";
  }
  return "Unknown";
}

enum SourceSlot : uint8_t { TemperatureSource, HumiditySource,
                            KpopSource, BinarySource };

bool supportsZclSource(SourceSlot slot, const ZigbeeBridge::RawZcl &value) {
  if (slot == TemperatureSource)
    return value.cluster == 0x0402 && value.attribute == 0 &&
           value.datatype == 0x29;
  if (slot == HumiditySource)
    return value.cluster == 0x0405 && value.attribute == 0 &&
           value.datatype == 0x21;
  if (slot == BinarySource)
    return (value.cluster == 0x0406 && value.attribute == 0 &&
            (value.datatype == 0x18 || value.datatype == 0x20)) ||
           (value.cluster == 0x0500 && value.attribute == 0x0002 &&
            value.datatype == 0x19);
  if (value.cluster == 0x0400)
    return value.attribute == 0 && value.datatype == 0x21;
  const bool numeric = value.datatype == 0x18 || value.datatype == 0x20 ||
                       value.datatype == 0x21 || value.datatype == 0x23 ||
                       value.datatype == 0x28 || value.datatype == 0x29 ||
                       value.datatype == 0x2B;
  return numeric && value.cluster != 0x0000 && value.cluster != 0x0001 &&
         value.cluster != 0x0006 && value.cluster != 0x0406 &&
         value.cluster != 0x0500 && value.cluster != 0x0702 &&
         value.cluster != 0x0B04;
}

void sendKpopUnit(Supla::WebSender *sender, uint8_t selected);

void sendSource(Supla::WebSender *sender, SourceSlot slot,
                const ZigbeeBridge::DiscoveredDevice &device,
                uint8_t suggestedDp = 0, uint8_t suggestedDivisor = 1,
                uint8_t suggestedUnit = 0) {
  const char *labels[] = {"Temperature", "Humidity", "KPOP", "VirtualBinary"};
  const char *divisors[] = {"tempDiv", "humiDiv", "kpopDiv"};
  char line[320] = {};
  snprintf(line, sizeof(line),
           "<fieldset style='margin:12px 0;padding:12px'><legend><strong>%s</strong></legend>"
           "<label style='display:block'>Source"
           "<select style='display:block;width:100%%;margin:6px 0' name='source%u' id='source%u' onchange='zbSourcePreview(%u)'>"
           "<option value='N'>%s</option>", labels[slot], slot, slot, slot,
           slot == KpopSource ? "None" : "Select source");
  sender->send(line);
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    if (slot == BinarySource
            ? value.datatype != 0x04 || value.value < 0 || value.value > 1 ||
                  value.dp >= 0xFE
            : value.datatype != 0x02)
      continue;
    snprintf(line, sizeof(line),
             "<option value='D%u' data-raw='%ld'%s>Tuya DP %u (raw %ld)</option>",
             value.dp, static_cast<long>(value.value),
             suggestedDp && value.dp == suggestedDp ? " selected" : "",
             value.dp, static_cast<long>(value.value));
    sender->send(line);
  }
  uint8_t standardCount = 0;
  for (uint8_t i = 0; i < device.zclValueCount; ++i)
    if (supportsZclSource(slot, device.zclValues[i]))
      ++standardCount;
  if (!standardCount && slot == TemperatureSource && device.hasTemperature) {
    snprintf(line, sizeof(line),
             "<option value='Z04020000' data-raw='%.0f'%s>ZCL Temperature Measurement</option>",
             device.temperature * 100, !suggestedDp ? " selected" : "");
    sender->send(line);
  } else if (!standardCount && slot == HumiditySource && device.hasHumidity) {
    snprintf(line, sizeof(line),
             "<option value='Z04050000' data-raw='%.0f'%s>ZCL Relative Humidity</option>",
             device.humidity * 100, !suggestedDp ? " selected" : "");
    sender->send(line);
  }
  for (uint8_t i = 0; i < device.zclValueCount; ++i) {
    const auto &value = device.zclValues[i];
    if (!supportsZclSource(slot, value)) continue;
    const char *name = slot == TemperatureSource ? "Temperature Measurement"
                       : slot == HumiditySource ? "Relative Humidity"
                       : slot == BinarySource
                           ? (value.cluster == 0x0500 ? "IAS Zone status" : "Occupancy Sensing")
                       : value.cluster == 0x0400 ? "Illuminance Measurement"
                       : "measurement";
    snprintf(line, sizeof(line),
             "<option value='Z%04X%04X' data-raw='%ld'%s>ZCL %s 0x%04X / 0x%04X (raw %ld)</option>",
             value.cluster, value.attribute, static_cast<long>(value.value),
#ifdef SUPLA_ZIGBEE_GENERIC
             !suggestedDp && standardCount == 1 && slot != KpopSource ? " selected" : "",
#else
             !suggestedDp && slot != KpopSource ? " selected" : "",
#endif
             name, value.cluster, value.attribute, static_cast<long>(value.value));
    sender->send(line);
  }
  Supla::sendFlash(sender, PSTR("</select></label>"));
#ifdef SUPLA_ZIGBEE_GENERIC
  if (!suggestedDp && standardCount != 1 &&
      !(slot == TemperatureSource && device.hasTemperature) &&
      !(slot == HumiditySource && device.hasHumidity) && slot != KpopSource)
    Supla::sendFlash(sender, PSTR("<p><strong>Requires confirmation:</strong> choose a source and verify its meaning before Save.</p>"));
#endif
  if (slot == KpopSource) {
    Supla::sendFlash(sender, PSTR("<div id='kpopExtras'>"));
    sendKpopUnit(sender, suggestedUnit);
  }
  if (slot != BinarySource) {
    snprintf(line, sizeof(line),
             "<label style='display:block' id='format%u'>Divisor"
             "<select style='display:block;margin:6px 0' name='%s' id='div%u' onchange='zbSourcePreview(%u)'>"
             "<option value='1'%s>/1</option><option value='10'%s>/10</option>"
             "<option value='100'%s>/100</option></select></label>",
             slot, divisors[slot], slot, slot,
             suggestedDivisor == 1 ? " selected" : "",
             suggestedDivisor == 10 ? " selected" : "",
             suggestedDivisor == 100 ? " selected" : "");
    sender->send(line);
  }
  snprintf(line, sizeof(line),
           "<p>Preview: <strong id='preview%u'>Select a source</strong></p>%s</fieldset>",
           slot, slot == KpopSource ? "</div>" : "");
  sender->send(line);
}

uint8_t soleCandidate(const ZigbeeBridge::DiscoveredDevice &device,
                      uint8_t datatype, int32_t minimum, int32_t maximum) {
  uint8_t candidate = 0;
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    if (value.datatype != datatype || value.value < minimum ||
        value.value > maximum) continue;
    if (candidate) return 0;
    candidate = value.dp;
  }
  return candidate;
}

#ifdef SUPLA_ZIGBEE_GENERIC
const char *observedCommandHint(const ZigbeeBridge::LastCommand &command) {
  if (command.cluster == 0x0006 && command.payloadLength == 0) {
    if (command.command == 0x00) return "Off";
    if (command.command == 0x01) return "On";
    if (command.command == 0x02) return "Toggle";
  }
  if (command.cluster == 0x0008) {
    if ((command.command == 0x01 || command.command == 0x05) && command.payloadLength == 2)
      return "Move (possible hold)";
    if ((command.command == 0x02 || command.command == 0x06) && command.payloadLength == 4)
      return "Step";
    if ((command.command == 0x03 || command.command == 0x07) && command.payloadLength == 0)
      return "Stop (possible release)";
  }
  if (command.cluster == 0x0005) return "Scenes command";
  if (command.cluster == 0x0012 && command.command == 0xFE)
    return "Multistate Input PresentValue (not a wire command)";
  if (command.cluster == 0x0012) return "Multistate Input command";
  if (command.cluster == 0x0500) return "IAS Zone command (not proof of a button)";
  if (command.cluster == 0xEF00 && command.command == 0xFF) return "Decoded Tuya DP (not a wire command)";
  return "Unknown event";
}

bool sameSignature(const ZigbeeBridge::ButtonSignature &a,
                   const ZigbeeBridge::ButtonSignature &b) {
  return a.enabled == b.enabled && (!a.enabled ||
      (a.endpoint == b.endpoint && a.cluster == b.cluster && a.command == b.command &&
       a.length == b.length && a.length <= sizeof(a.payload) &&
       memcmp(a.payload, b.payload, a.length) == 0));
}

bool savedButtonConfiguration(const uint8_t ieee[8], uint8_t endpoint,
                              ZigbeeBridge::ButtonConfiguration *configuration) {
  for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
    ZigbeeBridge::DeviceInfo saved = {};
    if (ZigbeeBridge::getDevice(i, &saved) && saved.endpoint == endpoint &&
        memcmp(saved.ieee, ieee, 8) == 0 &&
        ZigbeeBridge::getButtonSignatures(ieee, endpoint, saved.channel,
                                          configuration->signatures)) return true;
  }
  return false;
}

void sendButtonActions(Supla::WebSender *sender,
                       const ZigbeeBridge::ButtonConfiguration &current,
                       const ZigbeeBridge::ButtonConfiguration &saved) {
  const char *actions[] = {"Single", "Double", "Hold"};
  for (uint8_t action = 0; action < 3; ++action) {
    const auto &signature = current.signatures[action];
    const bool staged = !sameSignature(signature, saved.signatures[action]);
    char row[320] = {};
    snprintf(row, sizeof(row), "<p><strong>%s</strong>: %s%s</p>", actions[action],
             signature.enabled ? (staged ? "Confirmed (Staged)" : "Saved") : "Not assigned",
             !signature.enabled && staged ? " (Staged)" : "");
    sender->send(row);
    if (!signature.enabled) continue;
    char payload[49] = {};
    for (uint8_t i = 0; i < signature.length && i < sizeof(signature.payload); ++i)
      snprintf(payload + i * 2, 3, "%02X", signature.payload[i]);
    snprintf(row, sizeof(row), "<details><summary>Advanced</summary>Fingerprint: <code>%u/%04X/%02X/%u/%s</code></details>",
             signature.endpoint, signature.cluster, signature.command, signature.length, payload);
    sender->send(row);
  }
}

struct TuyaProposals {
  uint8_t temperature;
  uint8_t humidity;
  uint8_t divisor;
  uint8_t temperatureCount;
  uint8_t percentCount;
};

uint8_t tuyaPossibleRoles(const ZigbeeBridge::RawDp &value) {
  if (!value.dp || value.datatype != 0x02) return 0;
  uint8_t roles = 0;
  if ((value.value >= 150 && value.value <= 350) ||
      (value.value >= 1500 && value.value <= 3500)) roles |= 1;
  if (value.value > 0 && value.value <= 100) roles |= 2;
  return roles;
}

TuyaProposals tuyaProposals(const ZigbeeBridge::DiscoveredDevice &device) {
  TuyaProposals result = {};
  if (device.recognized || ZigbeeDefinitions::suggestedMapping(device.manufacturer, device.model))
    return result;
  ZigbeeInterview::Info interview = {};
  if (ZigbeeInterview::get(device.ieee, &interview)) {
    bool environmental = false;
    bool otherSensor = false;
    for (uint8_t i = 0; interview.hasDetails && i < interview.endpointCount; ++i) {
      const auto &endpoint = interview.endpoints[i];
      if (endpoint.id != device.endpoint || !endpoint.described) continue;
      for (uint8_t j = 0; j < endpoint.inputCount; ++j) {
        const uint16_t cluster = endpoint.input[j];
        environmental |= cluster == 0x0402 || cluster == 0x0405;
        otherSensor |= cluster == 0x0500 || cluster == 0x0400 || cluster == 0x0406;
      }
    }
    if (otherSensor && !environmental) return result;
  }
  uint8_t lowTemperatureCount = 0;
  uint8_t lowTemperature = 0;
  uint8_t lowDivisor = 0;
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    const uint8_t roles = tuyaPossibleRoles(value);
    if (roles & 1) {
      ++result.temperatureCount;
      result.temperature = value.dp;
      result.divisor = value.value > 350 ? 100 : 10;
      if (value.dp <= 5) {
        ++lowTemperatureCount;
        lowTemperature = value.dp;
        lowDivisor = result.divisor;
      }
    }
    if (roles & 2) ++result.percentCount;
  }
  if (result.temperatureCount != 1) {
    result.temperature = lowTemperatureCount == 1 ? lowTemperature : 0;
    if (result.temperature) result.divisor = lowDivisor;
  }
  if (result.temperature == 1)
    for (uint8_t i = 0; i < device.valueCount; ++i)
      if (device.values[i].dp == 2 && (tuyaPossibleRoles(device.values[i]) & 2))
        result.humidity = 2;
  return result;
}

uint8_t sendTuyaValuePatterns(Supla::WebSender *sender,
                           const ZigbeeBridge::DiscoveredDevice &device,
                           uint8_t *suggestedDivisor,
                           bool expanded = false) {
  const auto proposals = tuyaProposals(device);
  if (!proposals.temperatureCount && !proposals.percentCount) return 0;
  Supla::sendFlash(sender, expanded
                               ? PSTR("<details open><summary>Suggested sources</summary>")
                               : PSTR("<details><summary>Suggested sources</summary>"));
  Supla::sendFlash(sender, PSTR("<p>Suggested meanings are unverified. Low DP numbers are a priority hint, not proof of a measurement. Ambiguous sources require selection in Configure. Only Save confirms the mapping.</p>"));
  char line[256] = {};
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    const uint8_t roles = tuyaPossibleRoles(value);
    if (!roles) continue;
    const bool temperature = roles & 1;
    const bool humidity = proposals.humidity && value.dp == proposals.humidity;
    const uint8_t divisor = temperature ? (value.value > 350 ? 100 : 10) : 1;
    snprintf(line, sizeof(line),
             "<p><strong>DP %u</strong>: %s &mdash; %.*f %s%s%s</p>",
             value.dp, temperature ? "Possible temperature" :
                       humidity ? "Possible humidity" :
                                  "Possible humidity / battery",
             temperature ? 1 : 0, static_cast<double>(value.value) / divisor,
             temperature ? "&deg;C" : "%",
             (temperature && proposals.temperature == value.dp) || humidity
                 ? " (Suggested)" : " (requires confirmation)",
             value.dp <= 5 ? " <strong>Low DP</strong>" : "");
    sender->send(line);
  }
  Supla::sendFlash(sender, PSTR("</details>"));
  if (proposals.temperature) *suggestedDivisor = proposals.divisor;
  return proposals.temperature;
}

struct GenericSuggestions {
  uint8_t declared;
  uint8_t confirmed;
  uint8_t temperature;
  uint8_t humidity;
  uint8_t battery;
};

GenericSuggestions genericSuggestions(const ZigbeeBridge::DiscoveredDevice &device) {
  GenericSuggestions result = {};
  if (device.recognized || ZigbeeDefinitions::suggestedMapping(
          device.manufacturer, device.model)) return result;
  ZigbeeInterview::Info interview = {};
  if (!ZigbeeInterview::get(device.ieee, &interview)) return result;
  bool homeAutomation = false;
  for (uint8_t i = 0; interview.hasDetails && i < interview.endpointCount; ++i)
    if (interview.endpoints[i].id == device.endpoint &&
        interview.endpoints[i].described && interview.endpoints[i].profileId == 0x0104)
      homeAutomation = true;
  if (!homeAutomation) return result;
  for (uint8_t i = 0; i < interview.capabilityCount; ++i)
    if (interview.capabilities[i].endpoint == device.endpoint) {
      result.declared = interview.capabilities[i].candidates;
      result.confirmed = interview.capabilities[i].confirmed;
    }
  const auto proposals = tuyaProposals(device);
  result.temperature = proposals.temperature;
  result.humidity = proposals.humidity;
  return result;
}

void sendGenericSuggestions(Supla::WebSender *sender,
                            const ZigbeeBridge::DiscoveredDevice &device,
                            const GenericSuggestions &suggestions) {
  bool observedIas = false;
  for (uint8_t i = 0; i < device.zclValueCount; ++i) {
    const auto &value = device.zclValues[i];
    observedIas |= value.cluster == 0x0500 && value.attribute == 0x0002 &&
                   value.datatype == 0x19;
  }
  if (!suggestions.declared && !observedIas) return;
  Supla::sendFlash(sender, PSTR("<h4>Measurements and sources</h4>"
                                "<p><strong>Suggested</strong> values require confirmation "
                                "against the device readings in Configure.</p>"));
  const uint8_t capabilities[] = {ZigbeeCapabilities::Temperature,
                                  ZigbeeCapabilities::Humidity,
                                  ZigbeeCapabilities::Battery};
  const char *names[] = {"Temperature", "Humidity", "Battery"};
  const uint16_t clusters[] = {0x0402, 0x0405, 0x0001};
  char line[280] = {};
  if (observedIas)
    Supla::sendFlash(sender, PSTR("<p><strong>Suggested: VirtualBinary / binary sensor</strong><br>"
                                  "IAS Zone status received. Sensor type and open/closed polarity "
                                  "require confirmation in Configure.</p>"));
  for (uint8_t i = 0; i < 3; ++i) {
    if (!(suggestions.declared & capabilities[i])) continue;
    const bool verified = suggestions.confirmed & capabilities[i];
    snprintf(line, sizeof(line),
             "<p><strong>%s: %s</strong><br>%s</p>",
             names[i], verified ? "Standard source observed" : "Declared only",
             verified ? "Standard Zigbee value received."
                      : "Awaiting a valid standard reading; no value confirmed.");
    sender->send(line);
    snprintf(line, sizeof(line),
             "<details><summary>Zigbee source details</summary>"
             "<p>Endpoint %u; declared cluster: 0x%04X; source: %s</p></details>",
             device.endpoint, clusters[i], verified ? "STANDARD_ZCL" : "UNKNOWN");
    sender->send(line);
  }
}
#endif


void sendBinaryFunction(Supla::WebSender *sender, uint16_t selected) {
  struct FunctionOption { uint16_t function; const char *name; };
  static const FunctionOption options[] = {
      {SUPLA_CHANNELFNC_NONE, "Disabled"},
      {SUPLA_CHANNELFNC_NOLIQUIDSENSOR, "No liquid"},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_DOOR, "Door opening"},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_WINDOW, "Window opening"},
      {SUPLA_CHANNELFNC_HOTELCARDSENSOR, "Hotel card"},
      {SUPLA_CHANNELFNC_ALARMARMAMENTSENSOR, "Alarm armament"},
      {SUPLA_CHANNELFNC_MAILSENSOR, "Mail"},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_ROLLERSHUTTER, "Roller shutter opening"},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_ROOFWINDOW, "Roof window opening"},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_GARAGEDOOR, "Garage door opening"},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_GATE, "Gate opening"},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_GATEWAY, "Gateway opening"},
      {SUPLA_CHANNELFNC_CONTAINER_LEVEL_SENSOR, "Container level"},
      {SUPLA_CHANNELFNC_FLOOD_SENSOR, "Flood"},
      {SUPLA_CHANNELFNC_BINARY_SENSOR, "Binary sensor"},
      {SUPLA_CHANNELFNC_MOTION_SENSOR, "Motion sensor"},
  };
  Supla::BinarySensorChannel channel;
  Supla::sendFlash(sender, PSTR("<label>SUPLA channel function<select name='binaryFunction'>"));
  for (const auto &option : options) {
    if (!channel.isFunctionValid(option.function)) continue;
    char line[112] = {};
    snprintf(line, sizeof(line), "<option value='%u'%s>%s</option>",
             option.function, option.function == selected ? " selected" : "",
             option.name);
    sender->send(line);
  }
  Supla::sendFlash(sender, PSTR("</select></label>"));
}

const char *kpopUnitName(uint8_t unit) {
  switch (unit) {
    case 1: return " lx";
    case 2: return " \xC2\xB0" "C";
    case 3: return " %";
    default: return "";
  }
}

void sendKpopUnit(Supla::WebSender *sender, uint8_t selected) {
  Supla::sendFlash(sender, PSTR("<label>Unit<select name='kpopUnit' id='kpopUnit' onchange=\"if(typeof zbSourcePreview==='function')zbSourcePreview(2)\">"));
  const char *names[] = {"No unit", "lx", "&deg;C", "%"};
  for (uint8_t i = 0; i < 4; ++i) {
    char option[80] = {};
    snprintf(option, sizeof(option), "<option value='%u'%s>%s</option>",
             i, i == selected ? " selected" : "", names[i]);
    sender->send(option);
  }
  Supla::sendFlash(sender, PSTR("</select></label>"));
}
}  // namespace

namespace Supla {
namespace Html {

ZigbeeParameter::ZigbeeParameter()
    : Supla::CustomHtmlElement("/zigbee", HTML_SECTION_BUTTON_AFTER) {}

void ZigbeeParameter::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type='button' onclick=\"location.href='/zigbee'\">ZIGBEE</button>"));
}

#ifdef SUPLA_ZIGBEE_GENERIC
void ZigbeeParameter::startGenericLearning() {
  ZigbeeBridge::endButtonLearning();
  genericLearning = false;
  if (learningButton >= buttonCount || learningEvent >= 3) return;
  uint8_t endpoint = 0;
  for (const auto &signature : buttonConfigurations[learningButton].signatures)
    if (signature.enabled) endpoint = signature.endpoint;
  if (editingButton || addingButton) endpoint = wizardDevice.endpoint;
  genericLearning = ZigbeeBridge::beginButtonLearning(wizardIeee, learningEvent, endpoint);
}
#endif

void ZigbeeParameter::sendCustom(Supla::WebSender *sender) {
  auto sendNetworkDetails = [&](const ZigbeeBridge::NetworkDevice &device,
                                bool added, uint8_t endpointFilter) {
    const char *state = device.state == ZigbeeBridge::NetworkState::Left
                            ? "Left"
                            : device.state == ZigbeeBridge::NetworkState::Saved
                                  ? "Saved before restart"
                            : device.state == ZigbeeBridge::NetworkState::Rejoined
                                  ? "Rejoined" : "Joined";
    char row[180] = {};
    char nwk[8] = "unknown";
    if (device.state != ZigbeeBridge::NetworkState::Saved)
      snprintf(nwk, sizeof(nwk), "0x%04X", device.nwk);
    if (added)
      snprintf(row, sizeof(row), "<p>NWK: %s; State: %s</p>", nwk, state);
    else
      snprintf(row, sizeof(row),
               "<p>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X"
               "<br>NWK: %s<br>State: %s</p>",
               device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
               device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
               nwk, state);
    sender->send(row);
    for (uint8_t savedIndex = 0; savedIndex < ZigbeeBridge::deviceCount();
         ++savedIndex) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (!ZigbeeBridge::getDevice(savedIndex, &saved) ||
          memcmp(saved.ieee, device.ieee, sizeof(device.ieee)) != 0 ||
          (added && saved.endpoint != endpointFilter))
        continue;
      const char *origin = saved.mappingOrigin == ZigbeeBridge::MappingOrigin::StandardZcl
                               ? "standard ZCL"
                           : saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile
                               ? "profile configured in GUI"
                               : "built-in device definition";
      snprintf(row, sizeof(row),
               "<p>SUPLA channel %u%s, endpoint %u: %s</p>",
               saved.channel,
               saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary
                   ? " (VirtualBinary)" : "",
               saved.endpoint, origin);
      sender->send(row);
      if (saved.measurementType == ZigbeeBridge::MeasurementType::ElectricityMeter)
        Supla::sendFlash(sender, PSTR("<p>Standard ZCL: 0x0B04 voltage/current/power; 0x0702 energy. "
                                    "Device scaling when available; fallback V, mA, W, 0.01 kWh is unverified.</p>"));
#ifdef SUPLA_ZIGBEE_GENERIC
      const char *mappingSource = saved.mappingOrigin == ZigbeeBridge::MappingOrigin::StandardZcl
                                      ? "STANDARD_ZCL"
                                  : saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile
                                      ? "SAVED_PROFILE" : "KNOWN_MODEL";
      const bool hasTemperature = saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
                                  saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity;
      const bool hasHumidity = saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
                               saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity;
      const char *names[] = {"Temperature", "Humidity", "Battery"};
      const bool present[] = {hasTemperature, hasHumidity, saved.batteryDp || saved.hasBattery};
      const bool verified[] = {saved.hasTemperature, saved.hasHumidity, saved.hasBattery};
      const uint8_t dps[] = {saved.temperatureSource.dp, saved.humiditySource.dp, saved.batteryDp};
      for (uint8_t capability = 0; capability < 3; ++capability) {
        if (!present[capability]) continue;
        snprintf(row, sizeof(row),
                 "<p>%s source: %s; transport: %s; status: %s</p>",
                 names[capability], mappingSource, dps[capability] ? "TUYA_DP" : "STANDARD_ZCL",
                 verified[capability] ? "verified by valid value" : "mapped; awaiting valid value");
        sender->send(row);
      }
#endif
      if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
          saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile) {
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"));
        sendBinaryFunction(sender, saved.binaryFunction);
        snprintf(row, sizeof(row),
                 "<button name='zbAction' value='function:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Save channel function</button></form>",
                 saved.ieee[7], saved.ieee[6], saved.ieee[5], saved.ieee[4],
                 saved.ieee[3], saved.ieee[2], saved.ieee[1], saved.ieee[0],
                 saved.endpoint);
        sender->send(row);
      }
      if (saved.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
          saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile) {
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"));
        sendKpopUnit(sender, saved.kpopUnit);
        snprintf(row, sizeof(row),
                 "<button name='zbAction' value='unit:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Save KPOP unit</button></form>",
                 saved.ieee[7], saved.ieee[6], saved.ieee[5], saved.ieee[4],
                 saved.ieee[3], saved.ieee[2], saved.ieee[1], saved.ieee[0],
                 saved.endpoint);
        sender->send(row);
      }
      if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::BuiltinDefinition &&
          (saved.requiredSignature & ZigbeeInterview::kTuyaSignature))
        Supla::sendFlash(sender, PSTR("<p>Matched by manufacturer, model and EF00 cluster.</p>"));
      else if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile &&
               saved.measurementType != ZigbeeBridge::MeasurementType::ActionTrigger)
        Supla::sendFlash(sender, PSTR("<p>Matched by manufacturer and model.</p>"));
      if (saved.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
#ifdef SUPLA_ZIGBEE_GENERIC
        if (saved.mappingOrigin != ZigbeeBridge::MappingOrigin::BuiltinDefinition) {
          snprintf(row, sizeof(row), "<form method='post' action='/zigbee'><button name='zbAction' value='editbutton:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Learn actions</button></form>",
                   saved.ieee[7], saved.ieee[6], saved.ieee[5], saved.ieee[4],
                   saved.ieee[3], saved.ieee[2], saved.ieee[1], saved.ieee[0], saved.endpoint);
          sender->send(row);
        }
#endif
        if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::BuiltinDefinition)
          Supla::sendFlash(sender, PSTR("<p>Actions: cluster 0x0006, Tuya command 0xFD; 0 = single, 1 = double, 2 = hold.</p>"));
        else {
#ifdef SUPLA_ZIGBEE_GENERIC
          ZigbeeBridge::ButtonConfiguration configuration = {};
          if (ZigbeeBridge::getButtonSignatures(saved.ieee, saved.endpoint,
                                               saved.channel, configuration.signatures))
            sendButtonActions(sender, configuration, configuration);
#else
          ZigbeeBridge::ButtonSignature signatures[3] = {};
          if (ZigbeeBridge::getButtonSignatures(saved.ieee, saved.endpoint,
                                                 saved.channel, signatures))
            for (uint8_t event = 0; event < 3; ++event) {
              const auto &signature = signatures[event];
              char payloadHex[49] = {};
              for (uint8_t i = 0; i < signature.length; ++i)
                snprintf(payloadHex + i * 2, sizeof(payloadHex) - i * 2,
                         "%02X", signature.payload[i]);
              snprintf(row, sizeof(row), "<p>%s: %s</p>",
                       event == 0 ? "Single click" : event == 1 ? "Double click" : "Hold",
                       signature.enabled ? "Learned" : "Not learned");
              sender->send(row);
              if (signature.enabled) {
                snprintf(row, sizeof(row),
                         "<p>endpoint=%u cluster=0x%04X command=0x%02X payload=%s</p>",
                         signature.endpoint, signature.cluster, signature.command, payloadHex);
                sender->send(row);
              }
            }
#endif
        }
      } else if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::StandardZcl) {
        if (saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
            saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>Temperature: ZCL 0x0402, attribute 0x0000 / 100</p>"));
        if (saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
            saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>Humidity: ZCL 0x0405, attribute 0x0000 / 100</p>"));
        if (saved.measurementType != ZigbeeBridge::MeasurementType::Relay &&
            saved.measurementType != ZigbeeBridge::MeasurementType::ElectricityMeter &&
            saved.measurementType != ZigbeeBridge::MeasurementType::Lighting)
          Supla::sendFlash(sender, PSTR("<p>Battery, if reported: ZCL 0x0001, attribute 0x0021 / 2</p>"));
      } else {
        if ((saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
             saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity) &&
            saved.temperatureSource.dp) {
          snprintf(row, sizeof(row), "<p>Temperature: DP %u / %u</p>",
                   saved.temperatureSource.dp, saved.temperatureSource.divisor);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
                   saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>Temperature: standard ZCL 0x0402</p>"));
        if ((saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
             saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity) &&
            saved.humiditySource.dp) {
          snprintf(row, sizeof(row), "<p>Humidity: DP %u / %u</p>",
                   saved.humiditySource.dp, saved.humiditySource.divisor);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
                   saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>Humidity: standard ZCL 0x0405</p>"));
        if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
            saved.binaryDp == 0xFF)
          Supla::sendFlash(sender, PSTR("<p>VirtualBinary source: standard ZCL Occupancy Sensing</p>"));
        else if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
                 saved.binaryDp == 0xFE)
          Supla::sendFlash(sender, PSTR("<p>VirtualBinary source: IAS Zone status (alarm = active)</p>"));
        else if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
                 saved.binaryDp) {
          snprintf(row, sizeof(row), "<p>VirtualBinary source: DP %u (0 = active, 1 = inactive)</p>",
                   saved.binaryDp);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary)
          Supla::sendFlash(sender, PSTR("<p>VirtualBinary source: standard ZCL Occupancy Sensing</p>"));
        if (saved.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
            saved.kpopSource.dp) {
          snprintf(row, sizeof(row), "<p>Measurement: DP %u / %u%s</p>",
                   saved.kpopSource.dp,
                   saved.kpopSource.divisor,
                   kpopUnitName(saved.kpopUnit));
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
                   saved.kpopCluster) {
          snprintf(row, sizeof(row),
                   "<p>Measurement: ZCL 0x%04X / 0x%04X / %u%s</p>",
                   saved.kpopCluster, saved.kpopAttribute,
                   saved.kpopSource.divisor,
                   kpopUnitName(saved.kpopUnit));
          sender->send(row);
        }
        if (saved.batteryDp) {
          snprintf(row, sizeof(row), "<p>Battery: DP %u (raw %%)</p>",
                   saved.batteryDp);
          sender->send(row);
        }
      }
    }
    ZigbeeInterview::Info interview = {};
    if (ZigbeeInterview::get(device.ieee, &interview)) {
      char detail[240] = {};
      snprintf(detail, sizeof(detail),
               "<p>Interview: %s; endpoints: %u%s</p>",
               interviewState(interview.state), interview.endpointCount,
               interview.truncated ? " (local descriptor buffer limited)" : "");
      sender->send(detail);
      if (interview.truncated)
        Supla::sendFlash(sender, PSTR("<p>Partial may reflect the local descriptor limit; it does not mean pairing failed. Events from additional endpoints remain available.</p>"));
      else if (interview.state == ZigbeeInterview::State::Partial)
        Supla::sendFlash(sender, PSTR("<p>Some interview responses could not be obtained.</p>"));
      for (uint8_t capabilityIndex = 0;
           capabilityIndex < interview.capabilityCount; ++capabilityIndex) {
        const auto &capability = interview.capabilities[capabilityIndex];
        if (added && capability.endpoint != endpointFilter) continue;
#ifdef SUPLA_ZIGBEE_GENERIC
        if (!ZigbeeDefinitions::find(interview))
          for (uint8_t bit = 1; bit <= 64; bit <<= 1)
            if (capability.genericCandidates & bit) {
              ZigbeeBridge::LastCommand buttonCommand = {};
              ZigbeeBridge::ButtonConfiguration savedButton = {};
              if (bit <= 2 && (ZigbeeBridge::getButtonEvidence(device.ieee, capability.endpoint, &buttonCommand) ||
                              savedButtonConfiguration(device.ieee, capability.endpoint, &savedButton))) continue;
              snprintf(detail, sizeof(detail),
                       "<p>Endpoint %u: %s; cluster declared, channel mapping required</p>",
                       capability.endpoint, ZigbeeCapabilities::genericName(bit));
              sender->send(detail);
            }
#endif
        const uint8_t available = capability.confirmed;
        if (capability.candidates & ZigbeeCapabilities::Temperature) {
          snprintf(detail, sizeof(detail),
                   "<p>Endpoint %u temperature: %s</p>", capability.endpoint,
                   capability.confirmed & ZigbeeCapabilities::Temperature
                       ? "confirmed by ZCL value" : "cluster declared; awaiting ZCL value");
          sender->send(detail);
        }
        if (capability.candidates & ZigbeeCapabilities::Humidity) {
          snprintf(detail, sizeof(detail),
                   "<p>Endpoint %u humidity: %s</p>", capability.endpoint,
                   capability.confirmed & ZigbeeCapabilities::Humidity
                       ? "confirmed by ZCL value" : "cluster declared; awaiting ZCL value");
          sender->send(detail);
        }
        if (capability.candidates & ZigbeeCapabilities::Battery) {
          snprintf(detail, sizeof(detail),
                   "<p>Endpoint %u battery: %s</p>", capability.endpoint,
                   capability.confirmed & ZigbeeCapabilities::Battery
                       ? "confirmed by ZCL value"
                       : "cluster declared; awaiting ZCL value");
          sender->send(detail);
        }
        if (available && device.state != ZigbeeBridge::NetworkState::Saved
#ifdef SUPLA_ZIGBEE_GENERIC
            && ZigbeeDefinitions::find(interview)
#endif
        ) {
          bool endpointAdded = false;
          for (uint8_t savedIndex = 0; savedIndex < ZigbeeBridge::deviceCount(); ++savedIndex) {
            ZigbeeBridge::DeviceInfo saved = {};
            if (ZigbeeBridge::getDevice(savedIndex, &saved) &&
                memcmp(saved.ieee, device.ieee, 8) == 0 &&
                saved.endpoint == capability.endpoint)
              endpointAdded = true;
          }
          if (!endpointAdded) {
            char action[180] = {};
            const uint8_t confirmed = available;
            const char *prefixes[] = {"addt:", "addh:", "add:"};
            const char *labels[] = {"temperature", "humidity", "temperature + humidity"};
            const uint8_t required[] = {ZigbeeCapabilities::Temperature,
                                        ZigbeeCapabilities::Humidity,
                                        ZigbeeCapabilities::Temperature | ZigbeeCapabilities::Humidity};
            for (uint8_t choice = 0; choice < 3; ++choice) {
              if ((confirmed & required[choice]) != required[choice]) continue;
              snprintf(action, sizeof(action),
                       "<form method='post' action='/zigbee'><button name='zbAction' value='%s%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Add %s</button></form>",
                       prefixes[choice], device.ieee[7], device.ieee[6],
                       device.ieee[5], device.ieee[4], device.ieee[3],
                       device.ieee[2], device.ieee[1], device.ieee[0],
                       capability.endpoint, labels[choice]);
              sender->send(action);
            }
          }
        }
      }
      if (interview.manufacturer[0] || interview.model[0]) {
        snprintf(detail, sizeof(detail), "<p>Manufacturer: %s; Model: %s</p>",
                 interview.manufacturer[0] ? interview.manufacturer : "unknown",
                 interview.model[0] ? interview.model : "unknown");
        sender->send(detail);
      }
      for (uint8_t epIndex = 0; interview.hasDetails &&
                                  epIndex < interview.endpointCount; ++epIndex) {
        const auto &ep = interview.endpoints[epIndex];
        if (added && ep.id != endpointFilter) continue;
        snprintf(detail, sizeof(detail),
                 "<p>Endpoint %u: profile 0x%04X, device 0x%04X%s</p>",
                 ep.id, ep.profileId, ep.deviceId,
                 ep.described ? "" : " (descriptor unavailable)");
        sender->send(detail);
        if (!ep.described) continue;
        Supla::sendFlash(sender, PSTR("<p>Input clusters: "));
        for (uint8_t cluster = 0; cluster < ep.inputCount; ++cluster) {
          snprintf(detail, sizeof(detail), "0x%04X ", ep.input[cluster]);
          sender->send(detail);
        }
        Supla::sendFlash(sender, PSTR("</p><p>Output clusters: "));
        for (uint8_t cluster = 0; cluster < ep.outputCount; ++cluster) {
          snprintf(detail, sizeof(detail), "0x%04X ", ep.output[cluster]);
          sender->send(detail);
        }
        Supla::sendFlash(sender, PSTR("</p>"));
      }
      for (uint8_t i = 0; i < interview.endpointCount; ++i) {
        const auto &ep = interview.endpoints[i];
        if (ep.profileId != 0x0104 || (added && ep.id != endpointFilter)) continue;
        bool metering = false;
        for (uint8_t j = 0; j < ep.inputCount; ++j)
          metering |= ep.input[j] == 0x0702 || ep.input[j] == 0x0B04;
        if (metering) {
        bool configured = false;
        for (uint8_t index = 0; index < ZigbeeBridge::deviceCount(); ++index) {
          ZigbeeBridge::DeviceInfo mapped = {};
          if (ZigbeeBridge::getDevice(index, &mapped) && mapped.endpoint == ep.id &&
              memcmp(mapped.ieee, device.ieee, 8) == 0 &&
              mapped.measurementType == ZigbeeBridge::MeasurementType::ElectricityMeter)
            configured = true;
        }
        bool onOff = false;
        for (uint8_t j = 0; j < ep.inputCount; ++j) onOff |= ep.input[j] == 0x0006;
        if (!configured && added && onOff) {
          snprintf(detail, sizeof(detail),
                   "<form method='post' action='/zigbee'><button name='zbAction' "
                   "value='relay:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Configure Relay / Socket &mdash; EP%u</button></form>",
                   device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                   device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0], ep.id, ep.id);
          sender->send(detail);
        }
        snprintf(detail, sizeof(detail),
                 "<form method='post' action='/zigbee'><button name='zbAction' "
                 "value='metering:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Read metering diagnostics &mdash; EP%u</button></form>",
                 device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                 device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0], ep.id, ep.id);
        sender->send(detail);
        }
        ZigbeeBridge::MeteringDiagnostic value = {};
        if (!ZigbeeBridge::getMeteringDiagnostic(device.ieee, ep.id, 0, &value)) continue;
        Supla::sendFlash(sender, PSTR("<details><summary>ZCL attribute diagnostics (raw)</summary>"
            "<p>0x0B04: 0505 voltage, 0508 current, 050B signed power; 0600/0601 voltage, "
            "0602/0603 current, 0604/0605 power multiplier/divisor. "
            "0x0702: 0000 energy, 0300 unit, 0301 multiplier, 0302 divisor, 0303 formatting. "
            "Raw values are unscaled; signed values retain their raw bits. HEX includes string length prefixes; at most 32 bytes per attribute. "
            "Status FF: no valid response captured; FE: SDK send failed; FD: cluster not declared, read skipped; other nonzero: ZCL error.</p>"));
        for (uint8_t j = 0; ZigbeeBridge::getMeteringDiagnostic(device.ieee, ep.id, j, &value); ++j) {
          snprintf(detail, sizeof(detail),
                   "<p>EP%u / cluster 0x%04X / attribute 0x%04X / status 0x%02X / datatype 0x%02X / raw %llu (0x%llX)</p>",
                   ep.id, value.cluster, value.attribute, value.status, value.datatype,
                   static_cast<unsigned long long>(value.raw), static_cast<unsigned long long>(value.raw));
          sender->send(detail);
          snprintf(detail, sizeof(detail), "<p>Raw length: %u bytes; HEX: ", value.length);
          sender->send(detail);
          for (uint8_t k = 0; k < value.length && k < sizeof(value.bytes); ++k) {
            snprintf(detail, sizeof(detail), "%02X ", value.bytes[k]);
            sender->send(detail);
          }
          if (value.length > sizeof(value.bytes)) sender->send("(truncated)");
          sender->send("</p>");
        }
        Supla::sendFlash(sender, PSTR("</details>"));
      }
      if (device.state != ZigbeeBridge::NetworkState::Saved &&
          device.state != ZigbeeBridge::NetworkState::Left) {
        snprintf(detail, sizeof(detail),
                 "<form method='post' action='/zigbee'><button name='zbAction' value='retry:%02X%02X%02X%02X%02X%02X%02X%02X'>Retry interview</button></form>",
                 device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                 device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0]);
        sender->send(detail);
      } else if (device.state == ZigbeeBridge::NetworkState::Saved) {
        Supla::sendFlash(sender, PSTR("<p>Retry interview is available after the device rejoins and its NWK address is known.</p>"));
      }
      if (!added) {
        snprintf(detail, sizeof(detail),
                 "<form method='post' action='/zigbee'><button style='background:#b71c1c;color:white' name='zbAction' value='forget:%02X%02X%02X%02X%02X%02X%02X%02X'>Forget from list</button></form>",
                 device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                 device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0]);
        sender->send(detail);
      }
    }
  };
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>Zigbee network and pairing</h3>"));
  if (!ZigbeeBridge::isReady()) {
    Supla::sendFlash(sender, PSTR("<p>Pairing unavailable: Zigbee coordinator is not running. Connect Wi-Fi in normal mode and refresh this page. If the problem persists, check the device log for the coordinator startup error.</p>"));
  } else if (ZigbeeBridge::isPairingOpen()) {
    Supla::sendFlash(sender, PSTR("<p id='zbPairingWindow'>Pairing is open.</p>"));
  } else {
    Supla::sendFlash(sender, PSTR("<p id='zbPairingWindow'>Pairing is closed.</p>"));
  }

  char pairingStatus[320] = {};
  snprintf(pairingStatus, sizeof(pairingStatus),
           "<p id='zbPairingStatus' data-seconds='%u'><strong>Time remaining: <span id='zbPairingSeconds'>%u</span> s</strong><br>%s</p>",
           ZigbeeBridge::pairingSecondsRemaining(), ZigbeeBridge::pairingSecondsRemaining(),
           ZigbeeBridge::pairingDeviceDetected() ? "Device detected. Check Last discovered device."
               : ZigbeeBridge::isPairingOpen() ? "Waiting for device..."
                                             : "No device detected during this pairing window.");
  if (ZigbeeBridge::isReady()) sender->send(pairingStatus);
  if (ZigbeeBridge::isReady())
    Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                  "<button type='submit' name='zbAction' value='pair'>Pair new device (180 s)</button>"
                                  "</form>"));
  Supla::sendFlash(sender, PSTR("<details><summary>Device does not pair?</summary>"
                                "<p>Open pairing, then put the sensor into pairing mode within 180 seconds. "
                                "If it was joined to another Zigbee network, reset it according to its instructions. "
                                "Wake battery sensors to check the device list. "
                                "If the device appears there but has no SUPLA channel, open its details or retry the interview.</p>"
                                "</details>"));
  Supla::sendFlash(sender, PSTR("</div><div class=\"box\" id='zbDiagnostics'><h3>Last discovered device</h3>"
                                "<p>Details and profile setup for one device.</p>"));
  ZigbeeBridge::DiscoveredDevice discovered = {};
  bool hasDiscovered = ZigbeeBridge::getDiscoveredDevice(&discovered);
  bool keepButtonDevice = false;
#ifdef SUPLA_ZIGBEE_GENERIC
  if (hasDiscovered && discovered.addedToSupla && !discovered.recognized) {
    for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (ZigbeeBridge::getDevice(i, &saved) &&
          saved.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
          memcmp(saved.ieee, discovered.ieee, 8) == 0) {
        keepButtonDevice = true;
        break;
      }
    }
  }
#endif
  if (hasDiscovered && discovered.addedToSupla && !wizardStep && !keepButtonDevice)
    hasDiscovered = false;
  if (wizardStep && (measurementType == ZigbeeBridge::MeasurementType::Relay ||
                    measurementType == ZigbeeBridge::MeasurementType::Lighting)) {
    discovered = wizardDevice;
    hasDiscovered = true;
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if ((editingButton || addingButton) && wizardStep) {
    discovered = wizardDevice;
    hasDiscovered = true;
  }
#endif
  if (hasDiscovered) {
    if (wizardStep && memcmp(wizardIeee, discovered.ieee, sizeof(wizardIeee)) != 0)
      discovered = wizardDevice;
    bool hasTuya = discovered.valueCount || discovered.tuyaDiagnostic.length;
    ZigbeeInterview::Info deviceInterview = {};
    if (ZigbeeInterview::get(discovered.ieee, &deviceInterview)) {
      for (uint8_t i = 0; deviceInterview.hasDetails && i < deviceInterview.endpointCount; ++i) {
        const auto &ep = deviceInterview.endpoints[i];
        for (uint8_t j = 0; j < ep.inputCount; ++j) hasTuya |= ep.input[j] == 0xEF00;
        for (uint8_t j = 0; j < ep.outputCount; ++j) hasTuya |= ep.output[j] == 0xEF00;
      }
    }
    if (wizardStep == 2 && measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
        learningButton < buttonCount && learningEvent < 3 &&
        memcmp(wizardIeee, discovered.ieee, 8) == 0) {
      if (static_cast<uint32_t>(millis() - learningStarted) >= 30000) {
        learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
        ZigbeeBridge::endButtonLearning();
        genericLearning = false;
#endif
        learningEvent = 0xFF;
        learningDiscovery = false;
        snprintf(learningStatus, sizeof(learningStatus), "Learning timed out. Learned actions have been kept.");
      } else {
        ZigbeeBridge::LastCommand command = {};
        if (learningCommand(wizardIeee, &command, learningAfter, true) &&
            command.serial != learningAfter &&
            memcmp(command.ieee, wizardIeee, 8) == 0) {
          learningAfter = command.serial;
          uint8_t expectedEndpoint = 0;
          for (uint8_t action = 0; action < 3; ++action) {
            const auto &existing = buttonConfigurations[learningButton].signatures[action];
            if (existing.enabled) expectedEndpoint = existing.endpoint;
          }
          const bool ts0044 = strcmp(discovered.model, "TS0044") == 0;
          if (!command.endpoint || command.payloadLength != command.capturedLength ||
              command.capturedLength > sizeof(command.payload) ||
              (expectedEndpoint && expectedEndpoint != command.endpoint) ||
              (ts0044 && (command.cluster != 0x0006 || command.command != 0xFD ||
                          command.capturedLength != 1 || command.payload[0] != learningEvent))) {
            snprintf(learningStatus, sizeof(learningStatus), "Command does not match the selected button/action. Try again.");
            SUPLA_LOG_WARNING("Zigbee learning rejected: endpoint or command does not match selected action");
          } else {
            uint8_t duplicateButton = 0xFF;
            uint8_t duplicateAction = 0xFF;
            for (uint8_t button = 0; button < buttonCount; ++button) {
              for (uint8_t action = 0; action < 3; ++action) {
                if (button == learningButton && action == learningEvent) continue;
                const auto &other = buttonConfigurations[button].signatures[action];
                if (other.enabled && other.endpoint == command.endpoint &&
                    other.cluster == command.cluster && other.command == command.command &&
                    other.length == command.capturedLength &&
                    memcmp(other.payload, command.payload, other.length) == 0) {
                  duplicateButton = button;
                  duplicateAction = action;
                }
              }
            }
            const char *actions[] = {"Single click", "Double click", "Hold"};
            if (duplicateButton != 0xFF) {
              snprintf(learningStatus, sizeof(learningStatus),
                       "Cannot learn %s. This Zigbee command is already assigned to: Button %u -> %s",
                       actions[learningEvent], duplicateButton + 1, actions[duplicateAction]);
              SUPLA_LOG_WARNING("Zigbee learning rejected: duplicate signature");
            } else {
              auto &signature = buttonConfigurations[learningButton].signatures[learningEvent];
              signature = {};
              signature.endpoint = command.endpoint;
              signature.cluster = command.cluster;
              signature.command = command.command;
              signature.length = command.capturedLength;
              memcpy(signature.payload, command.payload, signature.length);
              signature.enabled = true;
#ifdef SUPLA_ZIGBEE_GENERIC
              SUPLA_LOG_DEBUG("Learned action: %s; Button=%u; staged, awaiting Save",
                              actions[learningEvent], learningButton + 1);
              ZigbeeBridge::LastCommand newest = {};
              if (learningCommand(wizardIeee, &newest)) learningAfter = newest.serial;
#endif
              learningStatus[0] = 0;
              uint8_t nextButton = learningButton + 1;
              if (learningDiscovery && learningEvent != 0) {
                for (; nextButton < buttonCount; ++nextButton) {
                  bool configured = false;
                  for (uint8_t action = 0; action < 3; ++action)
                    configured |= buttonConfigurations[nextButton].signatures[action].enabled;
                  if (configured) break;
                }
              }
              if (learningDiscovery &&
#ifdef SUPLA_ZIGBEE_GENERIC
                  !editingButton && !addingButton &&
#endif
                  (learningEvent == 0
                       ? nextButton < ZigbeeBridge::kMaxActionTriggerButtons
                       : nextButton < buttonCount)) {
                learningButton = nextButton;
                if (learningEvent == 0 && learningButton >= buttonCount) ++buttonCount;
                learningStarted = millis();
#ifdef SUPLA_ZIGBEE_GENERIC
                startGenericLearning();
#endif
              } else {
                learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
                ZigbeeBridge::endButtonLearning();
                genericLearning = false;
#endif
                learningEvent = 0xFF;
                learningDiscovery = false;
              }
            }
          }
        }
      }
    }
    char viewContext[180] = {};
    snprintf(viewContext, sizeof(viewContext), "<span id='zbViewContext' data-ieee='%02X%02X%02X%02X%02X%02X%02X%02X' data-step='%u' data-learn='%lu/%u/%u'></span>",
             discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
             discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0],
             wizardStep, static_cast<unsigned long>(learningStarted), learningButton, learningEvent);
    sender->send(viewContext);
    char row[320] = {};
    snprintf(row, sizeof(row),
             "<h4>%s</h4>"
             "<p>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X; endpoint: %u<br>"
             "Manufacturer: %s<br>Model: %s</p>",
             discovered.recognized ? "Recognized Zigbee device" :
             (!discovered.manufacturer[0] || !discovered.model[0])
                 ? "Waiting for interview" : "Unknown Zigbee device",
             discovered.ieee[7], discovered.ieee[6], discovered.ieee[5],
             discovered.ieee[4], discovered.ieee[3], discovered.ieee[2],
             discovered.ieee[1], discovered.ieee[0], discovered.endpoint,
             discovered.manufacturer[0] ? discovered.manufacturer : "waiting for response",
             discovered.model[0] ? discovered.model : "waiting for response");
    sender->send(row);
    bool hasSavedChannel = false;
    for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (!ZigbeeBridge::getDevice(i, &saved) ||
          memcmp(saved.ieee, discovered.ieee, 8) != 0) continue;
      if (!hasSavedChannel)
        Supla::sendFlash(sender, PSTR("<p><strong>Already configured in SUPLA.</strong><br>"));
      snprintf(row, sizeof(row), "SUPLA channel %u &mdash; %s, endpoint %u<br>",
               saved.channel, measurementName(saved.measurementType), saved.endpoint);
      sender->send(row);
      hasSavedChannel = true;
    }
    if (hasSavedChannel)
      Supla::sendFlash(sender, PSTR("Pairing again does not create another channel.</p>"));
    bool cancelInForm = false;
    if (!discovered.recognized) {
#ifdef SUPLA_ZIGBEE_GENERIC
      uint8_t buttonEndpoints[4] = {};
      uint8_t endpointCount = 0;
      for (uint8_t i = 0; i < 4; ++i) {
        ZigbeeBridge::LastCommand command = {};
        if (ZigbeeBridge::getButtonEvidenceAt(discovered.ieee, i, &command))
          buttonEndpoints[endpointCount++] = command.endpoint;
      }
      for (uint8_t i = 0; i < ZigbeeBridge::deviceCount() && endpointCount < 4; ++i) {
        ZigbeeBridge::DeviceInfo saved = {};
        ZigbeeBridge::ButtonConfiguration configuration = {};
        if (!ZigbeeBridge::getDevice(i, &saved) || memcmp(saved.ieee, discovered.ieee, 8) != 0 ||
            !ZigbeeBridge::getButtonSignatures(saved.ieee, saved.endpoint, saved.channel,
                                              configuration.signatures)) continue;
        bool listed = false;
        for (uint8_t j = 0; j < endpointCount; ++j) listed |= buttonEndpoints[j] == saved.endpoint;
        if (!listed) buttonEndpoints[endpointCount++] = saved.endpoint;
      }
      for (uint8_t i = 1; i < endpointCount; ++i)
        for (uint8_t j = i; j > 0 && buttonEndpoints[j] < buttonEndpoints[j - 1]; --j) {
          const uint8_t endpoint = buttonEndpoints[j];
          buttonEndpoints[j] = buttonEndpoints[j - 1];
          buttonEndpoints[j - 1] = endpoint;
        }
      const bool buttonDevice = endpointCount || editingButton || addingButton;
      if (buttonDevice && !wizardStep)
        Supla::sendFlash(sender, PSTR("<h4>Observed button events</h4>"));
      for (uint8_t i = 0; i < endpointCount && !wizardStep; ++i) {
        const uint8_t endpoint = buttonEndpoints[i];
        ZigbeeBridge::ButtonConfiguration saved = {};
        const bool added = savedButtonConfiguration(discovered.ieee, endpoint, &saved);
        char candidate[420] = {};
        snprintf(candidate, sizeof(candidate), "<p><strong>Endpoint %u</strong><br>%s<br>Channel: %s</p>", endpoint,
                 added ? "ActionTrigger channel" : "Button / ActionTrigger candidate",
                 added ? "ActionTrigger added &mdash; Saved" : "Not added");
        sender->send(candidate);
        bool described = false;
        for (uint8_t j = 0; deviceInterview.hasDetails && j < deviceInterview.endpointCount; ++j)
          described |= deviceInterview.endpoints[j].id == endpoint && deviceInterview.endpoints[j].described;
        sender->send(described ? "<p>Endpoint described by interview.</p>"
                               : "<p>Endpoint observed in events; descriptor not available locally.</p>");
        sendButtonActions(sender, saved, saved);
        ZigbeeBridge::LastCommand command = {};
        if (ZigbeeBridge::getButtonEvidence(discovered.ieee, endpoint, &command)) {
          const char *assignment = "Unassigned";
          const char *actionNames[] = {"Single", "Double", "Hold"};
          for (uint8_t action = 0; action < 3; ++action) {
            const auto &signature = saved.signatures[action];
            if (signature.enabled && signature.endpoint == command.endpoint &&
                signature.cluster == command.cluster && signature.command == command.command &&
                signature.length == command.capturedLength &&
                memcmp(signature.payload, command.payload, signature.length) == 0)
              assignment = actionNames[action];
          }
          char payload[49] = {};
          for (uint8_t j = 0; j < command.capturedLength; ++j)
            snprintf(payload + j * 2, 3, "%02X", command.payload[j]);
          snprintf(candidate, sizeof(candidate), "<details><summary>Advanced / Observed pattern</summary><p>%s%s<br>Fingerprint: <code>%u/%04X/%02X/%u/%s</code></p></details>",
                   strcmp(assignment, "Unassigned") == 0 ? "" : "Assigned to: ", assignment,
                   endpoint, command.cluster, command.command, command.capturedLength, payload);
          sender->send(candidate);
        }
        snprintf(candidate, sizeof(candidate), "<form method='post' action='/zigbee'><button name='zbAction' value='%s%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>%s &mdash; EP%u</button></form>",
                 added ? "editbutton:" : "addbutton:", discovered.ieee[7], discovered.ieee[6],
                 discovered.ieee[5], discovered.ieee[4], discovered.ieee[3], discovered.ieee[2],
                 discovered.ieee[1], discovered.ieee[0], endpoint,
                 added ? "Learn actions" : "Add ActionTrigger", endpoint);
        sender->send(candidate);
      }
      const GenericSuggestions suggestions = genericSuggestions(discovered);
      sendGenericSuggestions(sender, discovered, suggestions);
      if (!wizardStep) {
        uint8_t suggestedDivisor = 0;
        sendTuyaValuePatterns(sender, discovered, &suggestedDivisor, true);
        const auto proposals = tuyaProposals(discovered);
        uint8_t functions = proposals.temperature ? 1 : 0;
        if (proposals.temperature && proposals.percentCount) functions |= 2;
        char source[200] = {};
        if (discovered.valueCount || discovered.zclValueCount)
          Supla::sendFlash(sender, PSTR("<details><summary>Available sources</summary>"));
        for (uint8_t i = 0; i < discovered.valueCount; ++i) {
          const auto &value = discovered.values[i];
          snprintf(source, sizeof(source), "<p>Tuya DP %u / type 0x%02X / raw %ld &mdash; meaning requires confirmation</p>",
                   value.dp, value.datatype, static_cast<long>(value.value));
          sender->send(source);
        }
        for (uint8_t i = 0; i < discovered.zclValueCount; ++i) {
          const auto &value = discovered.zclValues[i];
          if (supportsZclSource(TemperatureSource, value)) functions |= 1;
          if (supportsZclSource(HumiditySource, value)) functions |= 2;
          if (supportsZclSource(BinarySource, value)) functions |= 4;
          snprintf(source, sizeof(source), "<p>ZCL 0x%04X / 0x%04X / type 0x%02X / raw %ld</p>",
                   value.cluster, value.attribute, value.datatype, static_cast<long>(value.value));
          sender->send(source);
        }
        if (discovered.hasTemperature) functions |= 1;
        if (discovered.hasHumidity) functions |= 2;
        if (discovered.valueCount || discovered.zclValueCount)
          Supla::sendFlash(sender, PSTR("</details>"));
        if (functions && discovered.manufacturer[0] && discovered.model[0]) {
          Supla::sendFlash(sender, PSTR("<h4>Choose channel function</h4><p>Choose a function, review sources in Configure, then Save.</p><form method='post' action='/zigbee'>"));
          if (functions & 1)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:1'>Temperature</button>"));
          if (functions & 2)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:3'>Humidity</button>"));
          if ((functions & 3) == 3)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:2'>Temperature + humidity</button>"));
          if (functions & 4)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:4'>Binary sensor</button>"));
          Supla::sendFlash(sender, PSTR("</form>"));
        }
      }
#endif
      if (!wizardStep) {
        ZigbeeInterview::Info interview = {};
        if (ZigbeeInterview::get(discovered.ieee, &interview) && interview.hasDetails)
          for (uint8_t i = 0; i < interview.endpointCount; ++i) {
            const auto &endpoint = interview.endpoints[i];
            if (endpoint.profileId != 0x0104) continue;
            bool onOff = false, level = false, color = false;
            for (uint8_t j = 0; j < endpoint.inputCount; ++j) {
              onOff |= endpoint.input[j] == 0x0006;
              level |= endpoint.input[j] == 0x0008;
              color |= endpoint.input[j] == 0x0300;
            }
            if (!onOff) continue;
            if (level && color) {
              snprintf(row, sizeof(row),
                       "<form method='post' action='/zigbee'><button name='zbAction' "
                       "value='light:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Add RGB + CCT &mdash; EP%u</button></form>",
                       discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                       discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0], endpoint.id, endpoint.id);
              sender->send(row);
              continue;
            }
            snprintf(row, sizeof(row),
                     "<form method='post' action='/zigbee'><button name='zbAction' "
                     "value='relay:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>"
                     "Add Relay / Socket &mdash; EP%u</button></form>",
                     discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                     discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0],
                     endpoint.id, endpoint.id);
            sender->send(row);
          }
      }
      if (!wizardStep && discovered.manufacturer[0] && discovered.model[0])
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='configure'>Configure</button></form>"));
      if (hasTuya) {
      Supla::sendFlash(sender, PSTR("<details><summary>Received values (raw Tuya DPs)</summary>"));
      if (!discovered.valueCount)
        Supla::sendFlash(sender, PSTR("<p>Waiting for Zigbee values. Wake the sensor and refresh this page.</p>"));
      for (uint8_t i = 0; i < discovered.valueCount; ++i) {
        char value[80] = {};
        snprintf(value, sizeof(value), "<p>DP %u &nbsp; %ld</p>",
                 discovered.values[i].dp,
                 static_cast<long>(discovered.values[i].value));
        sender->send(value);
      }
      Supla::sendFlash(sender, PSTR("<details><summary>Last Tuya frame (EF00)</summary>"));
      const auto &diagnostic = discovered.tuyaDiagnostic;
      if (diagnostic.result) {
        char line[240] = {};
        const uint8_t headerSize = diagnostic.capturedLength &&
                                          (diagnostic.frame[0] & 0x04) ? 5 : 3;
        snprintf(line, sizeof(line),
                 "<p>Source endpoint: %u; destination endpoint: %u<br>EF00 ZCL frame length: %u bytes; decoded DPs: %u<br>%s</p>",
                 diagnostic.sourceEndpoint, diagnostic.destinationEndpoint,
                 diagnostic.length, diagnostic.decodedCount, diagnostic.result);
        sender->send(line);
        if (diagnostic.sourceEndpoint != discovered.endpoint) {
          snprintf(line, sizeof(line),
                   "<p>Excluded from this device's Received values by source endpoint filter: selected endpoint is %u.</p>",
                   discovered.endpoint);
          sender->send(line);
        }
        if (diagnostic.capturedLength >= headerSize) {
          snprintf(line, sizeof(line), "<p>ZCL command: 0x%02X</p>",
                   diagnostic.frame[headerSize - 1]);
          sender->send(line);
        } else {
          Supla::sendFlash(sender, PSTR("<p>ZCL command: unavailable (incomplete header)</p>"));
        }
        const uint16_t payloadOffset = diagnostic.length >= headerSize ? headerSize : 0;
        snprintf(line, sizeof(line), "<p>%s length: %u bytes; HEX: <code>",
                 payloadOffset ? "Payload" : "Incomplete ZCL frame",
                 diagnostic.length - payloadOffset);
        sender->send(line);
        for (uint16_t i = payloadOffset; i < diagnostic.capturedLength; ++i) {
          snprintf(line, sizeof(line), "%02X ", diagnostic.frame[i]);
          sender->send(line);
        }
        Supla::sendFlash(sender, PSTR("</code></p>"));
        if (diagnostic.capturedLength != diagnostic.length)
          Supla::sendFlash(sender, PSTR("<p>Payload HEX truncated: capture buffer is limited to 256 bytes including ZCL header.</p>"));
      } else {
        Supla::sendFlash(sender, PSTR("<p>No EF00 frame captured for this device yet. This does not prove absence of transmission: capture requires the current discovered IEEE and a resolved source address.</p>"));
      }
      Supla::sendFlash(sender, PSTR("</details></details>"));
      }
      if (wizardStep && memcmp(wizardIeee, discovered.ieee, 8) != 0)
        wizardStep = 0;
      if (!discovered.manufacturer[0] || !discovered.model[0]) {
#ifdef SUPLA_ZIGBEE_GENERIC
        if (buttonDevice)
          Supla::sendFlash(sender, PSTR("<p>Waiting for manufacturer and model. Retry interview and refresh.</p>"));
        else
#endif
        Supla::sendFlash(sender, PSTR("<p>Waiting for manufacturer and model. Wake the sensor, retry interview and refresh this page.</p>"));
      } else if (wizardStep == 1) {
        Supla::sendFlash(sender, PSTR(
                                      "<h4>Step 1: Channel function</h4>"
                                      "<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='type:1'>Temperature</button> "
                                      "<button name='zbAction' value='type:2'>Temperature + humidity</button> "
                                      "<button name='zbAction' value='type:3'>Humidity</button> "
                                      "<button name='zbAction' value='type:4'>VirtualBinary</button> "
                                      "<button name='zbAction' value='type:5'>Button</button> "
                                      "<button name='zbAction' value='type:6'>KPOP</button>"
                                      "<button name='zbAction' value='type:7'>Relay / Socket</button>"
                                      "<button name='zbAction' value='type:9'>RGB + CCT</button>"
                                      "</form>"));
      } else if (wizardStep == 2) {
        Supla::sendFlash(sender, PSTR("<h4>Step 2: Channel configuration</h4>"));
        snprintf(row, sizeof(row), "<p><strong>Main channel: %s</strong><br>Endpoint %u</p>",
                 measurementName(measurementType), discovered.endpoint);
        sender->send(row);
        Supla::sendFlash(sender, PSTR("<p>Review the configuration, then Save. Cancel discards unsaved changes.</p>"));
        if (measurementType == ZigbeeBridge::MeasurementType::Lighting) {
          Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
            "<fieldset style='margin:12px 0;padding:12px'><legend><strong>RGB + CCT</strong></legend>"
            "<p><strong>Source:</strong> Standard Zigbee On/Off, Level and Color Control.</p>"
            "<p>RGB color, brightness and white temperature use the same SUPLA channel as local RGB + CCT lighting.</p>"
            "<p>White temperature uses the device range when reported; fallback: approximately 2700&ndash;6500 K.</p></fieldset>"
            "<button name='zbAction' value='save'>Save and add to SUPLA</button>"
            "<button name='zbAction' value='cancel'>Cancel</button></form>"));
          cancelInForm = true;
        } else if (measurementType == ZigbeeBridge::MeasurementType::Relay) {
          bool metering = false, meterSaved = false;
          for (uint8_t i = 0; deviceInterview.hasDetails && i < deviceInterview.endpointCount; ++i) {
            const auto &ep = deviceInterview.endpoints[i];
            if (ep.id != discovered.endpoint || ep.profileId != 0x0104) continue;
            for (uint8_t j = 0; j < ep.inputCount; ++j)
              metering |= ep.input[j] == 0x0702 || ep.input[j] == 0x0B04;
          }
          for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
            ZigbeeBridge::DeviceInfo saved = {};
            if (ZigbeeBridge::getDevice(i, &saved) && saved.endpoint == discovered.endpoint &&
                memcmp(saved.ieee, discovered.ieee, 8) == 0 &&
                saved.measurementType == ZigbeeBridge::MeasurementType::ElectricityMeter) meterSaved = true;
          }
          Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                        "<fieldset style='margin:12px 0;padding:12px'><legend><strong>Relay / Socket</strong></legend>"
                                        "<p><strong>Source:</strong> Standard ZCL On/Off (0x0006 / 0x0000)</p>"
                                        "<p>The gateway reads the actual On/Off state. Timed switching is not supported.</p></fieldset>"));
          if (meterSaved)
            Supla::sendFlash(sender, PSTR("<input type='hidden' name='zbRelayMeter' value='0'><p>Additional channel: electricity meter already added.</p>"));
          else if (metering) {
            Supla::sendFlash(sender, PSTR("<details open><summary>Additional channel (optional)</summary>"
                     "<fieldset style='margin:12px 0;padding:12px'><legend><strong>Electricity meter</strong></legend>"
                     "<label style='display:block'>Channel <select style='display:block;width:100%;margin:6px 0' name='zbRelayMeter'>"));
            snprintf(row, sizeof(row),
                     "<option value='0'%s>None</option><option value='1'%s>Electricity meter</option></select></label>",
                     relayMeter ? "" : " selected", relayMeter ? " selected" : "");
            sender->send(row);
            Supla::sendFlash(sender, PSTR("<p><strong>Source:</strong> Standard ZCL 0x0B04 / 0x0702</p>"
                                          "<p>Voltage, current, power and energy. Unverified fallback scales: V, mA, W, 0.01 kWh.</p></fieldset></details>"));
          } else
            Supla::sendFlash(sender, PSTR("<input type='hidden' name='zbRelayMeter' value='0'>"));
          Supla::sendFlash(sender, PSTR("<button name='zbAction' value='save'>Save and add to SUPLA</button>"
                                        "<button name='zbAction' value='cancel'>Cancel</button></form>"));
          cancelInForm = true;
        } else
        if (measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
          Supla::sendFlash(sender, PSTR("<fieldset style='margin:12px 0;padding:12px'><legend><strong>Learn actions</strong></legend>"));
#ifdef SUPLA_ZIGBEE_GENERIC
          if (editingButton || addingButton) {
            ZigbeeBridge::ButtonConfiguration saved = {};
            savedButtonConfiguration(wizardIeee, wizardDevice.endpoint, &saved);
            bool changed = addingButton;
            for (uint8_t action = 0; action < 3; ++action)
              changed |= !sameSignature(buttonConfigurations[0].signatures[action], saved.signatures[action]);
            char status[160] = {};
            snprintf(status, sizeof(status), "<p><strong>Endpoint %u &mdash; %s</strong><br>%s</p>",
                     wizardDevice.endpoint, addingButton ? "Channel pending Save" : "ActionTrigger added",
                     changed ? "Unsaved changes" : "Saved");
            sender->send(status);
            sendButtonActions(sender, buttonConfigurations[0], saved);
            if (learningButton >= buttonCount || learningEvent >= 3)
              Supla::sendFlash(sender, PSTR("<p>Choose an action to learn:</p><form method='post' action='/zigbee'>"
                  "<button name='zbAction' value='learnaction:0:0'>Single</button> "
                  "<button name='zbAction' value='learnaction:0:1'>Double</button> "
                  "<button name='zbAction' value='learnaction:0:2'>Hold</button></form>"));
          }
#endif
#ifdef SUPLA_ZIGBEE_GENERIC
          const char *actions[] = {"Single", "Double", "Hold"};
#else
          const char *actions[] = {"Single click", "Double click", "Hold"};
#endif
#ifdef SUPLA_ZIGBEE_GENERIC
          const char *mappingActions[] = {"Single", "Double", "Hold"};
#endif
          const bool learning = learningButton < buttonCount && learningEvent < 3;
          if (learning) {
#ifdef SUPLA_ZIGBEE_GENERIC
            if (genericLearning) {
              Supla::sendFlash(sender, PSTR("<div id='zbLearningCandidates'>"));
              char line[640] = {};
              uint8_t candidateCount = 0;
              for (uint8_t i = 0; i < ZigbeeBridge::kObservedEvents; ++i) {
                ZigbeeBridge::ObservedEvent candidate = {};
                candidateCount += ZigbeeBridge::getObservedEvent(wizardIeee, i, &candidate);
              }
              if (!candidateCount) {
                snprintf(line, sizeof(line), "<p><strong>Waiting for %s press...</strong> %s %u</p><p>Perform the gesture. The received command will appear automatically.</p>",
                         actions[learningEvent], editingButton || addingButton ? "Endpoint" : "Button",
                         editingButton || addingButton ? wizardDevice.endpoint : learningButton + 1);
              } else {
                snprintf(line, sizeof(line), "<p><strong>&#10003; Command received</strong><br>Selected action: <strong>%s</strong></p><p>%s Confirm assigns in RAM; Save stores changes.</p>",
                         actions[learningEvent], candidateCount == 1 ? "Confirm the received command below." : "Several different commands received. Choose the one to assign.");
              }
              sender->send(line);
              for (uint8_t i = 0; i < ZigbeeBridge::kObservedEvents; ++i) {
                ZigbeeBridge::ObservedEvent candidate = {};
                if (!ZigbeeBridge::getObservedEvent(wizardIeee, i, &candidate)) continue;
                const auto &command = candidate.fingerprint;
                char payload[49] = {};
                for (uint8_t j = 0; j < command.capturedLength; ++j)
                  snprintf(payload + j * 2, 3, "%02X", command.payload[j]);
                snprintf(line, sizeof(line), "<form method='post' action='/zigbee'><p><strong>Received: %u time(s)</strong><br>Last received: %lu s ago</p><details><summary>Advanced / Observed pattern</summary>Fingerprint: <code>%u/%04X/%02X/%u/%s</code></details><button name='zbAction' value='confirmcandidate:%lu'>Confirm as %s</button></form>",
                         candidate.count, static_cast<unsigned long>(static_cast<uint32_t>(millis() - candidate.lastReceived) / 1000),
                         command.endpoint, command.cluster, command.command,
                         command.capturedLength, payload,
                         static_cast<unsigned long>(command.serial), actions[learningEvent]);
                sender->send(line);
                bool assigned = false;
                for (uint8_t button = 0; button < buttonCount; ++button) {
                  for (uint8_t action = 0; action < 3; ++action) {
                    const auto &signature = buttonConfigurations[button].signatures[action];
                    if (!signature.enabled || signature.endpoint != command.endpoint ||
                        signature.cluster != command.cluster || signature.command != command.command ||
                        signature.length != command.capturedLength ||
                        memcmp(signature.payload, command.payload, signature.length) != 0) continue;
                    snprintf(line, sizeof(line), "<p><strong>Assigned to: %s</strong> &mdash; %s %u%s</p>",
                             mappingActions[action], editingButton || addingButton ? "Endpoint" : "Button",
                             editingButton || addingButton ? signature.endpoint : button + 1,
                             button == learningButton && action == learningEvent ? " (current action)" : " (another mapping)");
                    sender->send(line);
                    assigned = true;
                  }
                }
                if (!assigned)
                  Supla::sendFlash(sender, PSTR("<p>Awaiting your confirmation.</p>"));
              }
              Supla::sendFlash(sender, PSTR("</div>"));
            }
#endif
            char heading[120] = {};
            snprintf(heading, sizeof(heading), "<h4>Learn actions &mdash; %s</h4>",
                     actions[learningEvent]);
#ifdef SUPLA_ZIGBEE_GENERIC
            if (!editingButton && !addingButton)
#endif
            sender->send(heading);
#ifdef SUPLA_ZIGBEE_GENERIC
            if (!editingButton && !addingButton)
#endif
            for (uint8_t button = 0; button < buttonCount; ++button) {
              bool configured = false;
              for (uint8_t event = 0; event < 3; ++event)
                configured |= buttonConfigurations[button].signatures[event].enabled;
              char row[200] = {};
              snprintf(row, sizeof(row), button == learningButton
                                             ? "<p><strong>&rarr; %s Button %u</strong></p>"
                                             : "<p>%s Button %u</p>",
                       button == learningButton ? "Waiting:" :
                       configured ? "&#10003;" : "&#9675;", button + 1);
#ifdef SUPLA_ZIGBEE_GENERIC
              const auto &signature = buttonConfigurations[button].signatures[learningEvent];
              if (signature.enabled) {
                char payload[49] = {};
                for (uint8_t j = 0; j < signature.length && j < sizeof(signature.payload); ++j)
                  snprintf(payload + j * 2, 3, "%02X", signature.payload[j]);
                snprintf(row, sizeof(row), "<p>&#10003; Button %u &mdash; Fingerprint: <code>%u/%04X/%02X/%u/%s</code></p>",
                         button + 1, signature.endpoint, signature.cluster,
                         signature.command, signature.length, payload);
              }
#endif
              sender->send(row);
            }
            char instruction[280] = {};
            snprintf(instruction, sizeof(instruction),
                     "<p><strong>Perform %s on Button %u, then refresh this page.</strong></p>",
                     actions[learningEvent], learningButton + 1);
#ifdef SUPLA_ZIGBEE_GENERIC
            if (!editingButton && !addingButton)
#endif
            sender->send(instruction);
            if (learningStatus[0]) {
              char status[220] = {};
              snprintf(status, sizeof(status), "<p>%s</p>", learningStatus);
              sender->send(status);
            }
#ifdef SUPLA_ZIGBEE_GENERIC
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                          "<button name='zbAction' value='stoplearning'>Stop learning</button></form>"));
#else
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                          "<button name='zbAction' value='finishbutton'>Finish</button> "
                                          "<button name='zbAction' value='stoplearning'>Stop learning</button></form>"));
#endif
          } else {
#ifdef SUPLA_ZIGBEE_GENERIC
            if (!editingButton && !addingButton) {
#endif
            Supla::sendFlash(sender, PSTR("<p>Each configured physical button gets its own ActionTrigger channel.</p>"));
            for (uint8_t button = 0; button < buttonCount; ++button) {
              char row[240] = {};
              snprintf(row, sizeof(row), "<p><strong>Button %u</strong> &nbsp; Single %s &nbsp; Double %s &nbsp; Hold %s</p>",
                       button + 1,
                       buttonConfigurations[button].signatures[0].enabled ? "&#10003;" : "-",
                       buttonConfigurations[button].signatures[1].enabled ? "&#10003;" : "-",
                       buttonConfigurations[button].signatures[2].enabled ? "&#10003;" : "-");
              sender->send(row);
            }
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                          "<button name='zbAction' value='learnbuttons'>Learn buttons</button></form>"
                                          "<details><summary>Advanced / Raw Zigbee data</summary>"));
            for (uint8_t button = 0; button < buttonCount; ++button) {
              for (uint8_t event = 0; event < 3; ++event) {
                const auto &signature = buttonConfigurations[button].signatures[event];
                if (!signature.enabled) continue;
                char payloadHex[49] = {};
                for (uint8_t i = 0; i < signature.length; ++i)
                  snprintf(payloadHex + i * 2, sizeof(payloadHex) - i * 2, "%02X", signature.payload[i]);
                char row[320] = {};
                snprintf(row, sizeof(row),
                         "<p><strong>Button %u / %s</strong><br>endpoint=%u<br>cluster=0x%04X<br>command=0x%02X<br>payload=%s</p>",
                         button + 1, actions[event], signature.endpoint, signature.cluster,
                         signature.command, payloadHex);
                sender->send(row);
              }
            }
            Supla::sendFlash(sender, PSTR("</details><form method='post' action='/zigbee'>"
                                          "<button name='zbAction' value='save'>Save and add to SUPLA</button>"
                                          "<button name='zbAction' value='cancel'>Cancel</button></form>"));
            cancelInForm = true;
#ifdef SUPLA_ZIGBEE_GENERIC
            }
#endif
          }
#ifdef SUPLA_ZIGBEE_GENERIC
          if (editingButton || addingButton) {
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                "<button name='zbAction' value='save'>Save and add to SUPLA</button> "
                "<button name='zbAction' value='cancel'>Cancel</button></form>"));
            cancelInForm = true;
          }
#endif
          Supla::sendFlash(sender, PSTR("</fieldset>"));
        } else {
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"));
        const uint8_t onlyNumeric = soleCandidate(
            discovered, 0x02,
            measurementType == ZigbeeBridge::MeasurementType::Temperature
                ? -10000 : 0, 1000000);
#ifdef SUPLA_ZIGBEE_GENERIC
        const uint8_t suggestedBattery = suggestions.battery;
#else
        const uint8_t suggestedBattery = soleCandidate(discovered, 0x02, 0, 100);
#endif
        const uint8_t suggestedMeasurement =
            measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity
                ? 0 : onlyNumeric;
        const auto *knownMapping = ZigbeeDefinitions::suggestedMapping(
            discovered.manufacturer, discovered.model);
        if (knownMapping && knownMapping->measurementType != measurementType)
          knownMapping = nullptr;
#ifdef SUPLA_ZIGBEE_GENERIC
        uint8_t patternDivisor = 10;
        const uint8_t patternTemperature = sendTuyaValuePatterns(sender, discovered, &patternDivisor);
        const uint8_t suggestedTemperature = suggestions.confirmed & ZigbeeCapabilities::Temperature
                                                 ? 0 : suggestions.temperature
                                                           ? suggestions.temperature : patternTemperature;
        const uint8_t temperatureDivisor = patternDivisor;
        if (!knownMapping && patternTemperature && suggestedTemperature == patternTemperature &&
            (measurementType == ZigbeeBridge::MeasurementType::Temperature ||
             measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity))
          Supla::sendFlash(sender, PSTR("<p><strong>Temperature: Suggested</strong> &mdash; check the preview. "
                                        "Only Save stores the mapping.</p>"));
        const uint8_t suggestedHumidity = suggestions.confirmed & ZigbeeCapabilities::Humidity
                                              ? 0 : suggestions.humidity
                                                        ? suggestions.humidity : tuyaProposals(discovered).humidity;
        if (!knownMapping && suggestedHumidity &&
            (measurementType == ZigbeeBridge::MeasurementType::Humidity ||
             measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity))
          Supla::sendFlash(sender, PSTR("<p><strong>Humidity: Suggested</strong> &mdash; verify the source and preview. "
                                        "Battery remains an alternative. Only Save stores the mapping.</p>"));
#else
        const uint8_t temperatureDivisor = 10;
        const uint8_t suggestedTemperature = suggestedMeasurement;
        const uint8_t suggestedHumidity = suggestedMeasurement;
#endif
        if (measurementType == ZigbeeBridge::MeasurementType::VirtualBinary) {
          sendSource(sender, BinarySource, discovered,
                           knownMapping ? knownMapping->binaryDp
#ifdef SUPLA_ZIGBEE_GENERIC
                                        : 0);
#else
                                        : soleCandidate(discovered, 0x04, 0, 1));
#endif
          sendBinaryFunction(sender, binaryFunction);
        }
        if (measurementType != ZigbeeBridge::MeasurementType::VirtualBinary &&
            measurementType != ZigbeeBridge::MeasurementType::Humidity &&
                   measurementType != ZigbeeBridge::MeasurementType::Kpop)
          sendSource(sender, TemperatureSource, discovered,
                     knownMapping ? knownMapping->temperature.dp
                                  : suggestedTemperature,
                     knownMapping ? knownMapping->temperature.divisor : temperatureDivisor);
        if (measurementType == ZigbeeBridge::MeasurementType::Humidity ||
            measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          sendSource(sender, HumiditySource, discovered,
                     knownMapping ? knownMapping->humidity.dp
                                  : suggestedHumidity,
                     knownMapping ? knownMapping->humidity.divisor : 1);
        if (measurementType != ZigbeeBridge::MeasurementType::Kpop)
          Supla::sendFlash(sender, PSTR("<details><summary>Additional channel (optional)</summary>"));
        sendSource(sender, KpopSource, discovered,
                   knownMapping ? knownMapping->kpop.dp : 0,
                   knownMapping ? knownMapping->kpop.divisor : 1,
                   knownMapping && knownMapping->kpop.dp ? 1 : 0);
        if (measurementType != ZigbeeBridge::MeasurementType::Kpop)
          Supla::sendFlash(sender, PSTR("</details>"));
        Supla::sendFlash(sender, PSTR("<fieldset style='margin:12px 0;padding:12px'><legend><strong>Battery</strong></legend>"
                                      "<label style='display:block'>Source"
                                      "<select style='display:block;width:100%;margin:6px 0' name='batteryDp' id='batteryDp' onchange='zbBatteryPreview()'>"
                                      "<option value='0'>None</option>"));
        for (uint8_t i = 0; i < discovered.valueCount; ++i) {
          const auto &value = discovered.values[i];
          if (value.datatype != 0x02 || value.value < 0 || value.value > 100)
            continue;
          char option[90] = {};
          snprintf(option, sizeof(option),
                   "<option value='%u' data-raw='%ld'%s>DP %u (raw %ld)</option>",
                   value.dp, static_cast<long>(value.value),
                   (knownMapping ? value.dp == knownMapping->batteryDp
                                 : suggestedBattery &&
                                       suggestedBattery != suggestedMeasurement &&
                                       value.dp == suggestedBattery)
                       ? " selected" : "",
                   value.dp, static_cast<long>(value.value));
          sender->send(option);
        }
        Supla::sendFlash(sender, PSTR("</select></label><p>Preview: "
                                      "<strong id='batteryPreview'>Select a source</strong></p></fieldset>"));
        cancelInForm = true;
        Supla::sendFlash(sender, PSTR("<button type='submit' name='zbAction' value='save'>Save and add to SUPLA</button>"
                                      "<button type='submit' name='zbAction' value='cancel'>Cancel</button></form>"
                                      "<script>function zbSourcePreview(i){"
                                      "var s=document.getElementById('source'+i),p=document.getElementById('preview'+i);"
                                      "if(!s||!p)return;var source=s.value,f=document.getElementById('format'+i);"
                                      "if(i===2){var e=document.getElementById('kpopExtras');"
                                      "if(e)e.style.display=source==='N'?'none':'';}"
                                      "if(f)f.style.display=source.charAt(0)==='Z'&&(i!==2||source==='Z04000000')?'none':'';"
                                      "if(source==='N'){p.textContent='Select a source';return;}"
                                      "var raw=Number(s.options[s.selectedIndex].getAttribute('data-raw'));"
                                      "if(i===3){p.textContent=raw+' -> '+"
                                      "(source.charAt(0)==='Z'?(raw&1?'active':'inactive'):"
                                      "(raw===0?'active':'inactive'));return;}"
                                      "var d=document.getElementById('div'+i),scale=Number(d.value),v=raw/scale;"
                                      "if(source==='Z04000000'){v=raw===0?0:Math.pow(10,(raw-1)/10000);"
                                      "document.getElementById('kpopUnit').value='1';}"
                                      "else if(source.charAt(0)==='Z'&&i!==2)v=raw/100;"
                                      "p.textContent=raw+' -> '+v.toFixed(source.charAt(0)==='Z'&&i!==2?2:"
                                      "scale===1?0:scale===10?1:2)+(i===0?' '+String.fromCharCode(176)+'C':"
                                      "i===1?' %':i===2?document.getElementById('kpopUnit').selectedOptions[0].textContent"
                                      "==='No unit'?'':' '+document.getElementById('kpopUnit').selectedOptions[0].textContent:'');"
                                      "}function zbBatteryPreview(){"
                                      "var s=document.getElementById('batteryDp'),p=document.getElementById('batteryPreview');"
                                      "if(!s||!p)return;"
                                      "p.textContent=s.value==='0'?'Select a source':"
                                      "s.options[s.selectedIndex].getAttribute('data-raw')+' %';"
                                      "}for(var i=0;i<4;i++)zbSourcePreview(i);zbBatteryPreview();</script>"));
        }
      }
      if (wizardStep && !cancelInForm)
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='cancel'>Cancel</button></form>"));
    } else {
      if (discovered.addedToSupla) {
        Supla::sendFlash(sender, PSTR("<p>Device added to SUPLA.</p>"));
      } else {
        Supla::sendFlash(sender, PSTR("<p>Profile recognized. Add this device to SUPLA:</p>"));
        char action[150] = {};
        snprintf(action, sizeof(action),
                 "<form method='post' action='/zigbee'><button name='zbAction' value='add:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Add to SUPLA</button></form>",
                 discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                 discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0],
                 discovered.endpoint);
        sender->send(action);
      }
      char readings[100] = {};
      if (discovered.hasTemperature) {
        snprintf(readings, sizeof(readings), "<p>Temperature: %.2f &deg;C</p>",
                 discovered.temperature);
        sender->send(readings);
      }
      if (discovered.hasHumidity) {
        snprintf(readings, sizeof(readings), "<p>Humidity: %.1f %%</p>",
                 discovered.humidity);
        sender->send(readings);
      }
      if (discovered.hasBattery) {
        snprintf(readings, sizeof(readings), "<p>Battery: %u %%</p>",
                 discovered.batteryLevel);
        sender->send(readings);
      }
      if (discovered.hasBinary)
        Supla::sendFlash(sender, discovered.binary
                                     ? PSTR("<p>Binary source: active</p>")
                                     : PSTR("<p>Binary source: inactive</p>"));
      if (discovered.hasKpop) {
        snprintf(readings, sizeof(readings), "<p>Additional measurement: %.2f</p>",
                 discovered.kpop);
        sender->send(readings);
      }
    }
    Supla::sendFlash(sender, PSTR("<details><summary>Advanced / Raw Zigbee data</summary>"));
    for (uint8_t i = 0; i < discovered.valueCount; ++i) {
      char value[100] = {};
      snprintf(value, sizeof(value), "<p>Endpoint %u, DP %u, datatype 0x%02X, raw %ld</p>",
               discovered.endpoint, discovered.values[i].dp,
               discovered.values[i].datatype,
               static_cast<long>(discovered.values[i].value));
      sender->send(value);
    }
    ZigbeeBridge::LastCommand command = {};
    if (ZigbeeBridge::getDeviceLastCommand(discovered.ieee, &command)) {
      Supla::sendFlash(sender, PSTR("<h4>Last command from this device</h4>"));
      char row[230] = {};
      snprintf(row, sizeof(row),
               "<p>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X<br>"
               "NWK: 0x%04X; endpoint: %u<br>Cluster: 0x%04X; command: 0x%02X; sequence: %u</p>",
               command.ieee[7], command.ieee[6], command.ieee[5], command.ieee[4],
               command.ieee[3], command.ieee[2], command.ieee[1], command.ieee[0],
               command.nwk, command.endpoint, command.cluster, command.command,
               command.sequence);
      sender->send(row);
      char payload[3 * sizeof(command.payload) + 1] = {};
      for (uint8_t i = 0; i < command.capturedLength; ++i)
        snprintf(payload + 3 * i, sizeof(payload) - 3 * i,
                 "%02X ", command.payload[i]);
      snprintf(row, sizeof(row),
               "<p>Payload (%u B%s): %s</p>", command.payloadLength,
               command.payloadLength > command.capturedLength ? ", first 24 B shown" : "",
               command.capturedLength ? payload : "empty");
      sender->send(row);
    }
    Supla::sendFlash(sender, PSTR("</details>"));
    if (ZigbeeBridge::getLastCommand(&command)) {
      char networkCommand[240] = {};
      snprintf(networkCommand, sizeof(networkCommand), "<details><summary>Network diagnostic: last command from any device</summary><p>IEEE: %02X%02X%02X%02X%02X%02X%02X%02X; EP %u; cluster 0x%04X; command 0x%02X</p></details>",
               command.ieee[7], command.ieee[6], command.ieee[5], command.ieee[4],
               command.ieee[3], command.ieee[2], command.ieee[1], command.ieee[0],
               command.endpoint, command.cluster, command.command);
      sender->send(networkCommand);
    }
    for (uint8_t i = 0; i < ZigbeeBridge::networkDeviceCount(); ++i) {
      ZigbeeBridge::NetworkDevice network = {};
      if (ZigbeeBridge::getNetworkDevice(i, &network) &&
          memcmp(network.ieee, discovered.ieee, sizeof(discovered.ieee)) == 0) {
        Supla::sendFlash(sender, PSTR("<details><summary>Network and interview</summary>"));
        sendNetworkDetails(network, discovered.addedToSupla,
                           discovered.endpoint);
        Supla::sendFlash(sender, PSTR("</details>"));
        break;
      }
    }
  } else {
    Supla::sendFlash(sender, PSTR("<p>No newly discovered device awaiting configuration. Devices already added are listed under SUPLA channels.</p>"));
  }
  Supla::sendFlash(sender, PSTR("</div>"));
#ifdef SUPLA_ZIGBEE_GENERIC
  Supla::sendFlash(sender, PSTR("<button type='button' onclick='zbCopyDiagnostics(this)'>Copy diagnostics</button>"
                                "<script>function zbCopyDiagnostics(button,root){"
                                "root=root||document.getElementById('zbDiagnostics');var buttons=[];root.querySelectorAll('button').forEach(function(b){"
                                "if(b.getClientRects().length&&getComputedStyle(b).visibility!=='hidden')buttons.push(b.textContent.trim());});"
                                "var copy=root.cloneNode(true);"
                                "var fields=[];root.querySelectorAll('select[name],input[name]').forEach(function(e){"
                                "if(!/^(source[0-3]|tempDiv|humiDiv|batteryDp|kpopDiv|kpopUnit|binaryFunction)$/.test(e.name))return;"
                                "var label=e.tagName==='SELECT'&&e.selectedIndex>=0?e.options[e.selectedIndex].textContent.trim():e.value;"
                                "fields.push(e.name+': '+label+' (value='+e.value+')');});"
                                "if(fields.length){var heading=document.createElement('h3');heading.textContent='Current form selections (unsaved)';copy.appendChild(heading);"
                                "fields.forEach(function(value){var line=document.createElement('p');line.textContent=value;copy.appendChild(line);});}"
                                "if(root.id==='zbDiagnostics'){var saved=document.createElement('h3');saved.textContent='Saved Zigbee channels';copy.appendChild(saved);document.querySelectorAll('.zigbee-channel').forEach(function(c){copy.appendChild(c.cloneNode(true));});}"
                                "copy.removeAttribute('id');"
                                "copy.querySelectorAll('script,style,form,button').forEach(function(e){e.remove();});"
                                "copy.querySelectorAll('details').forEach(function(e){e.open=true;});"
                                "copy.querySelectorAll('h1,h2,h3,h4,summary,.zigbee-channel-head strong').forEach(function(e){e.textContent='[ '+e.textContent.trim()+' ]';});"
                                "copy.style.cssText='position:absolute;left:-10000px;top:0;width:600px';"
                                "document.body.appendChild(copy);var text=copy.innerText;copy.remove();"
                                "text=text.replace(/\\r/g,'').replace(/[ \\t]*;[ \\t]*/g,'\\n').split('\\n').map(function(line){"
                                "line=line.trim();return line.charAt(0)==='['?'\\n'+line+'\\n':line;}).join('\\n').replace(/\\n{3,}/g,'\\n\\n').trim();"
#ifdef BUILD_VERSION
                                "text='Build: " BUILD_VERSION "\\n\\n'+text;"
#endif
                                "text+='\\n\\n[ Displayed buttons ]\\n\\n'+(buttons.length?'- '+buttons.join('\\n- '):'None');"
                                "function done(){button.textContent='Copied';}"
                                "function fallback(){var area=document.createElement('textarea');"
                                "area.value=text;area.style.cssText='position:fixed;left:-10000px;top:0';"
                                "document.body.appendChild(area);area.focus();area.select();"
                                "try{if(document.execCommand('copy'))done();"
                                "else button.textContent='Copy failed';}"
                                "catch(e){button.textContent='Copy failed';}area.remove();button.focus();}"
                                "if(navigator.clipboard&&window.isSecureContext)"
                                "navigator.clipboard.writeText(text).then(done,fallback);else fallback();"
                                "}</script>"));
#endif
  bool autoRefresh = !wizardStep;
#ifdef SUPLA_ZIGBEE_GENERIC
  autoRefresh |= genericLearning && learningButton < buttonCount && learningEvent < 3;
#endif
  if (autoRefresh && ZigbeeBridge::isReady())
    Supla::sendFlash(sender, PSTR(
        "<p id='zbRefreshStatus'>Page data refresh: waiting...</p><script>(function(){\n"
        "var stopped=false,timer,ticker,controller;\n"
        "var context=document.getElementById('zbViewContext');\n"
        "var step=context?context.getAttribute('data-step'):'0';\n"
        "var learn=context?context.getAttribute('data-learn'):'';\n"
        "var ieee=context?context.getAttribute('data-ieee'):'';\n"
        "var deadline=Date.now(),status=document.getElementById('zbPairingStatus');\n"
        "if(status)deadline+=Number(status.getAttribute('data-seconds'))*1000;\n"
        "function stop(){stopped=true;clearTimeout(timer);clearInterval(ticker);if(controller)controller.abort();}\n"
        "window.addEventListener('pagehide',stop);document.addEventListener('submit',stop);\n"
        "ticker=setInterval(function(){var e=document.getElementById('zbPairingSeconds');if(e)e.textContent=Math.max(0,Math.ceil((deadline-Date.now())/1000));},1000);\n"
        "function swap(current,next,sameDevice){\n"
        "if(current.contains(document.activeElement))return false;\n"
        "function key(d,i){var s=d.querySelector('summary'),c=d.querySelector('code');return (s?s.textContent:'')+'/'+(c?c.textContent:i);}\n"
        "var open=[];if(sameDevice)current.querySelectorAll('details').forEach(function(d,i){if(d.open)open.push(key(d,i));});\n"
        "if(current.innerHTML===next.innerHTML)return true;\n"
        "current.innerHTML=next.innerHTML;\n"
        "current.querySelectorAll('details').forEach(function(d,i){if(open.indexOf(key(d,i))>=0)d.open=true;});return true;\n"
        "}\n"
        "function poll(){\n"
        "if(stopped)return;\n"
        "if(document.hidden){timer=setTimeout(poll,3000);return;}\n"
        "controller=new AbortController();var timeout=setTimeout(function(){controller.abort();},8000);\n"
        "fetch('/zigbee',{cache:'no-store',signal:controller.signal}).then(function(r){if(!r.ok)throw Error('refresh');return r.text();}).then(function(html){\n"
        "if(stopped)return;\n"
        "var page=new DOMParser().parseFromString(html,'text/html');\n"
        "var incoming=page.getElementById('zbViewContext');\n"
        "var incomingStep=incoming?incoming.getAttribute('data-step'):'0';\n"
        "if(incomingStep!==step){stop();return;}\n"
        "if(step!=='0'){\n"
        "if(!incoming||incoming.getAttribute('data-ieee')!==ieee||incoming.getAttribute('data-learn')!==learn){stop();return;}\n"
        "var candidates=page.getElementById('zbLearningCandidates'),liveCandidates=document.getElementById('zbLearningCandidates');\n"
        "if(candidates&&liveCandidates)swap(liveCandidates,candidates,true);\n"
        "}else{\n"
        "var next=page.getElementById('zbDiagnostics'),current=document.getElementById('zbDiagnostics');\n"
        "if(!next||!current)throw Error('missing diagnostics');\n"
        "var nextIeee=incoming?incoming.getAttribute('data-ieee'):'';\n"
        "if(swap(current,next,nextIeee===ieee))ieee=nextIeee;\n"
        "}\n"
        "var updated=page.getElementById('zbPairingStatus'),live=document.getElementById('zbPairingStatus');\n"
        "if(updated&&live){live.innerHTML=updated.innerHTML;deadline=Date.now()+Number(updated.getAttribute('data-seconds'))*1000;}\n"
        "var windowState=page.getElementById('zbPairingWindow'),liveWindow=document.getElementById('zbPairingWindow');\n"
        "if(windowState&&liveWindow)liveWindow.textContent=windowState.textContent;\n"
        "var error=document.getElementById('zbRefreshStatus');error.hidden=false;error.textContent='Page data refreshed: '+new Date().toLocaleTimeString()+' (every 3 s)';\n"
        "}).catch(function(){if(!stopped){var error=document.getElementById('zbRefreshStatus');error.hidden=false;error.textContent='Automatic refresh failed. Retrying...';}}).then(function(){clearTimeout(timeout);controller=null;if(!stopped)timer=setTimeout(poll,3000);});\n"
        "}timer=setTimeout(poll,3000);\n"
        "})();</script>\n"
    ));
  bool hasUnassigned = false;
  for (uint8_t i = 0; i < ZigbeeBridge::networkDeviceCount(); ++i) {
    ZigbeeBridge::NetworkDevice network = {};
    if (!ZigbeeBridge::getNetworkDevice(i, &network)) continue;
    bool assigned = false;
    for (uint8_t j = 0; j < ZigbeeBridge::deviceCount(); ++j) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (ZigbeeBridge::getDevice(j, &saved) &&
          memcmp(saved.ieee, network.ieee, 8) == 0) assigned = true;
    }
    if (assigned) continue;
    if (hasDiscovered &&
        memcmp(network.ieee, discovered.ieee, sizeof(discovered.ieee)) == 0)
      continue;
    if (!hasUnassigned)
      Supla::sendFlash(sender, PSTR("<div class=\"box\"><details><summary>Zigbee network devices not added to SUPLA</summary>"));
    hasUnassigned = true;
    sendNetworkDetails(network, false, 0);
  }
  if (hasUnassigned) Supla::sendFlash(sender, PSTR("</details></div>"));
  Supla::sendFlash(sender, PSTR("<div class=\"box\"><h3>SUPLA channels</h3>"));
  if (!ZigbeeBridge::deviceCount()) {
    Supla::sendFlash(sender, PSTR("<p>No Zigbee devices added to SUPLA.</p>"));
  }

  Supla::sendFlash(sender, PSTR("<style>.zigbee-channel{padding:10px 0}"
                                ".zigbee-channel+.zigbee-channel{border-top:1px solid #ddd}"
                                ".zigbee-channel-head{display:flex;align-items:center;justify-content:space-between;gap:8px}"
                                ".zigbee-channel form{display:inline;margin:0;flex:0 0 auto}"
                                ".zigbee-channel button.zigbee-remove{display:inline-flex;align-items:center;justify-content:center;"
                                "width:28px!important;min-width:28px!important;height:28px;padding:0!important;margin:0;line-height:1}"
                                ".zigbee-ieee{overflow-wrap:anywhere}</style>"));
  for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
    ZigbeeBridge::DeviceInfo device = {};
    if (!ZigbeeBridge::getDevice(i, &device)) continue;
    char lastValue[160] = {};
    if (device.hasTemperature && device.hasHumidity)
      snprintf(lastValue, sizeof(lastValue), "%.2f &deg;C / %.1f %%",
               device.temperature, device.humidity);
    else if (device.hasTemperature)
      snprintf(lastValue, sizeof(lastValue), "%.2f &deg;C", device.temperature);
    else if (device.hasHumidity)
      snprintf(lastValue, sizeof(lastValue), "%.1f %%", device.humidity);
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Relay && device.hasBinary)
      snprintf(lastValue, sizeof(lastValue), "%s", device.binary ? "On" : "Off");
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Lighting)
      snprintf(lastValue, sizeof(lastValue), "RGB + CCT control in SUPLA");
    else if (device.measurementType == ZigbeeBridge::MeasurementType::ElectricityMeter && device.meterValuesPresent) {
      char values[4][32] = {};
      const char *units[] = {"V", "A", "W", "kWh"};
      for (uint8_t value = 0; value < 4; ++value)
        if (device.meterValuesPresent & (1 << value))
          snprintf(values[value], sizeof(values[value]), "%.*f %s", value == 3 ? 5 : value == 1 ? 3 : 2,
                   device.meterValues[value], units[value]);
        else
          snprintf(values[value], sizeof(values[value]), "-- %s", units[value]);
      snprintf(lastValue, sizeof(lastValue), "%s / %s / %s / %s", values[0], values[1], values[2], values[3]);
    }
    else if (device.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
             device.hasBinary)
      snprintf(lastValue, sizeof(lastValue), "%s",
               device.binary ? "Active" : "Inactive");
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
             device.hasKpop)
      snprintf(lastValue, sizeof(lastValue), "%.2f%s", device.kpop,
               kpopUnitName(device.kpopUnit));
    else if (device.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger)
      snprintf(lastValue, sizeof(lastValue), "Press the button to send an action");
    else
      snprintf(lastValue, sizeof(lastValue), "Waiting for report");
    char row[512] = {};
    snprintf(row, sizeof(row),
             "<div class='zigbee-channel'><div class='zigbee-channel-head'>"
             "<strong>Channel %u</strong>"
             "<form method='post' action='/zigbee'>"
             "<button class='zigbee-remove' type='submit' name='zbAction' "
             "value='remove:%02X%02X%02X%02X%02X%02X%02X%02X:%02X' "
             "title='Remove device' aria-label='Remove device' "
             "onclick=\"return confirm('Remove this device?')\">&times;</button>"
             "</form></div>",
             device.channel,
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
             device.endpoint);
    sender->send(row);
    snprintf(row, sizeof(row),
             "<div>%s &middot; endpoint %u</div>"
             "<div class='zigbee-ieee'>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X</div>"
             "<div>Last value: %s</div>",
             measurementName(device.measurementType), device.endpoint,
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
             lastValue);
    sender->send(row);
    if (device.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger ||
        device.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary) {
      const bool binarySource =
          device.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary;
      snprintf(row, sizeof(row),
               "<details><summary>Local control</summary>"
               "<form method='post' action='/zigbee'>"
               "<input type='hidden' name='zbAction' "
               "value='local:%02X%02X%02X%02X%02X%02X%02X%02X:%02X:%u'>",
               device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
               device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
               device.endpoint, binarySource ? 0 : 1);
      sender->send(row);
      const char *buttonEvents[] = {"Single press", "Double press", "Hold"};
      const char *binaryEvents[] = {"Binary active", "Binary inactive"};
      const char *commands[] = {"No local action", "Turn on", "Turn off", "Toggle"};
      for (uint8_t event = 0; event < (binarySource ? 2 : 3); ++event) {
        snprintf(row, sizeof(row), "<p>%s<br>Action: <select name='zbCommand%u'>",
                 binarySource ? binaryEvents[event] : buttonEvents[event], event);
        sender->send(row);
        for (uint8_t command = 0; command < 4; ++command) {
          snprintf(row, sizeof(row), "<option value='%u'%s>%s</option>",
                   command,
                   device.localBindings[event].command ==
                           static_cast<ZigbeeBridge::LocalCommand>(command)
                       ? " selected" : "",
                   commands[command]);
          sender->send(row);
        }
        snprintf(row, sizeof(row),
                 "</select><br>Local target: <select name='zbTarget%u'>"
                 "<option value='255'>Select target</option>", event);
        sender->send(row);
        for (uint16_t target = 0; target < SUPLA_CHANNELMAXCOUNT; ++target) {
          if (!cm.getLocalActionTarget(static_cast<uint8_t>(target))) continue;
          auto *channel = Supla::Channel::GetByChannelNumber(target);
          const bool relay = channel &&
              channel->getChannelType() == SUPLA_CHANNELTYPE_RELAY;
          char targetLabel[64];
          int gpio = -1;
          if (relay)
            for (uint8_t i = 0; i < config.channelCount; ++i)
              if (config.channels[i].suplaChannelNumber == target &&
                  channelBase(config.channels[i].type) == CHANNEL_RELAY) {
                gpio = config.channels[i].gpio;
                break;
              }
          if (relay && gpio >= 0)
            snprintf(targetLabel, sizeof(targetLabel), "Relay / GPIO %d [%u]",
                     gpio, target);
          else
            snprintf(targetLabel, sizeof(targetLabel), "%s [%u]",
                     relay ? "Relay" : "RGBCCT", target);
          snprintf(row, sizeof(row),
                   "<option value='%u'%s>%s</option>", target,
                   device.localBindings[event].targetChannel == target &&
                           device.localBindings[event].command !=
                               ZigbeeBridge::LocalCommand::None
                       ? " selected" : "", targetLabel);
          sender->send(row);
        }
        Supla::sendFlash(sender, PSTR("</select></p>"));
      }
      Supla::sendFlash(sender, PSTR("<button type='submit'>Save local control</button>"
                                    "</form></details>"));
    }
    if (device.hasBattery) {
      snprintf(row, sizeof(row), "<div>Battery: %u %%</div>",
               device.batteryLevel);
      sender->send(row);
    }
    for (uint8_t networkIndex = 0;
         networkIndex < ZigbeeBridge::networkDeviceCount(); ++networkIndex) {
      ZigbeeBridge::NetworkDevice network = {};
      if (ZigbeeBridge::getNetworkDevice(networkIndex, &network) &&
          memcmp(network.ieee, device.ieee, 8) == 0) {
        Supla::sendFlash(sender, PSTR("<details><summary>Zigbee details</summary>"));
        sendNetworkDetails(network, true, device.endpoint);
        Supla::sendFlash(sender, PSTR("</details>"));
        break;
      }
    }
#ifdef SUPLA_ZIGBEE_GENERIC
    Supla::sendFlash(sender, PSTR("<details><summary>Saved mapping diagnostics</summary>"));
    snprintf(row, sizeof(row),
             "<p>Mapping origin: %u; measurement type: %u; required signature: 0x%02X</p>"
             "<p>Temperature source: %u; divisor: %u<br>Humidity source: %u; divisor: %u</p>"
             "<p>Battery source: %u; binary source: %u; binary function: %u</p>",
             static_cast<unsigned>(device.mappingOrigin), static_cast<unsigned>(device.measurementType),
             device.requiredSignature, device.temperatureSource.dp, device.temperatureSource.divisor,
             device.humiditySource.dp, device.humiditySource.divisor,
             device.batteryDp, device.binaryDp, device.binaryFunction);
    sender->send(row);
    snprintf(row, sizeof(row),
             "<p>Additional measurement source: %u; divisor: %u; cluster: 0x%04X; attribute: 0x%04X; unit: %u</p>",
             device.kpopSource.dp, device.kpopSource.divisor, device.kpopCluster,
             device.kpopAttribute, device.kpopUnit);
    sender->send(row);
    Supla::sendFlash(sender, PSTR("</details>"));
#endif
    sender->send("</div>");
  }
  if (ZigbeeBridge::restartRequired())
    Supla::sendFlash(sender, PSTR("<p>Zigbee channel changes will become active after restart.</p>"
                                  "<form method='post' action='/zigbee'><button name='zbAction' value='restart'>Restart gateway</button></form>"));
  else
    Supla::sendFlash(sender, PSTR("<p>Removed channels remain available for reuse.</p>"));
  Supla::sendFlash(sender, PSTR("</div>"));
}

bool ZigbeeParameter::handleResponse(const char *key, const char *value) {
  if (!key || !value) return false;
  if (strcmp(key, "zbRelayMeter") == 0) {
    relayMeter = strcmp(value, "1") == 0;
    return true;
  }
  if (strncmp(key, "zbTarget", 8) == 0 && key[8] >= '0' && key[8] <= '2' &&
      !key[9]) {
    char *end = nullptr;
    const long target = strtol(value, &end, 10);
    if (end != value && !*end &&
        (target == 255 || (target >= 0 && target < SUPLA_CHANNELMAXCOUNT))) {
      localBindings[key[8] - '0'].targetChannel = static_cast<uint8_t>(target);
      localFieldsSeen |= 1 << (key[8] - '0');
    }
    return true;
  }
  if (strncmp(key, "zbCommand", 9) == 0 && key[9] >= '0' && key[9] <= '2' &&
      !key[10]) {
    if (strlen(value) == 1 && value[0] >= '0' && value[0] <= '3') {
      localBindings[key[9] - '0'].command =
          static_cast<ZigbeeBridge::LocalCommand>(value[0] - '0');
      localFieldsSeen |= 1 << (key[9] - '0' + 3);
    }
    return true;
  }
  if (strncmp(key, "source", 6) == 0 && key[6] >= '0' && key[6] <= '3' &&
      !key[7]) {
    sources[key[6] - '0'] = parseSourceSelection(value);
    return true;
  }
  if (strcmp(key, "tempDiv") == 0) { temperature.divisor = parseByte(value); return true; }
  if (strcmp(key, "humiDiv") == 0) { humidity.divisor = parseByte(value); return true; }
  if (strcmp(key, "binaryFunction") == 0) {
    char *end = nullptr;
    const unsigned long parsed = value ? strtoul(value, &end, 10) : 65536;
    binaryFunction = end && !*end && parsed <= 65535
                         ? static_cast<uint16_t>(parsed) : 0xFFFF;
    return true;
  }
  if (strcmp(key, "kpopDiv") == 0) { kpop.divisor = parseByte(value); return true; }
  if (strcmp(key, "kpopUnit") == 0) {
    kpopUnit = parseByte(value);
    return true;
  }
  if (strcmp(key, "batteryDp") == 0) { batteryDp = parseByte(value); return true; }
  if (strcmp(key, "zbAction") != 0) return false;
#ifdef SUPLA_ZIGBEE_GENERIC
  uint8_t buttonIeee[8] = {};
  uint8_t buttonEndpoint = 0;
  const bool addButton = parseDevice(value, "addbutton:", buttonIeee, &buttonEndpoint);
  if (addButton || parseDevice(value, "editbutton:", buttonIeee, &buttonEndpoint)) {
    ZigbeeInterview::Info interview = {};
    if (!ZigbeeInterview::get(buttonIeee, &interview)) return false;
    bool found = false;
    ZigbeeBridge::ButtonConfiguration configuration = {};
    for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (ZigbeeBridge::getDevice(i, &saved) && saved.endpoint == buttonEndpoint &&
          memcmp(saved.ieee, buttonIeee, 8) == 0 &&
          ZigbeeBridge::getButtonSignatures(buttonIeee, buttonEndpoint, saved.channel,
                                            configuration.signatures)) found = true;
    }
    ZigbeeBridge::LastCommand evidence = {};
    bool endpointKnown = ZigbeeBridge::getButtonEvidence(buttonIeee, buttonEndpoint, &evidence);
    if (addButton ? found || !endpointKnown
                  : !found) return false;
    wizardDevice = {};
    memcpy(wizardDevice.ieee, buttonIeee, 8);
    memcpy(wizardIeee, buttonIeee, 8);
    memcpy(wizardDevice.manufacturer, interview.manufacturer, sizeof(wizardDevice.manufacturer));
    memcpy(wizardDevice.model, interview.model, sizeof(wizardDevice.model));
    wizardDevice.endpoint = buttonEndpoint;
    wizardStep = 2;
    editingButton = !addButton;
    addingButton = addButton;
    measurementType = ZigbeeBridge::MeasurementType::ActionTrigger;
    memset(buttonConfigurations, 0, sizeof(buttonConfigurations));
    buttonConfigurations[0] = configuration;
    buttonCount = 1;
    learningButton = learningEvent = 0xFF;
    learningDiscovery = genericLearning = false;
    learningStatus[0] = 0;
    ZigbeeBridge::endButtonLearning();
    return true;
  }
  if (strncmp(value, "confirmcandidate:", 17) == 0 && wizardStep == 2 &&
      genericLearning && learningButton < buttonCount && learningEvent < 3) {
    char *end = nullptr;
    const unsigned long serial = strtoul(value + 17, &end, 10);
    if (!end || end == value + 17 || *end || !serial ||
        !ZigbeeBridge::confirmButtonCandidate(serial)) {
      WebMessage::error("Candidate expired. Refresh and select an observed command.");
      return false;
    }
    return true;
  }
#endif
  if (strcmp(value, "restart") == 0) {
    if (ZigbeeBridge::restartGateway())
      WebMessage::success("Zigbee gateway restarting.", true, "/zigbee");
    else
      WebMessage::error("No Zigbee restart is pending");
    return true;
  }
  if (parseDevice(value, "function:", functionIeee, &functionEndpoint)) {
    functionSaveRequested = true;
    return true;
  }
  if (parseDevice(value, "unit:", unitIeee, &unitEndpoint)) {
    unitSaveRequested = true;
    return true;
  }
  if (parseLocalAction(value, localIeee, &localEndpoint, &localButton)) {
    localSaveRequested = true;
    return true;
  }
  uint8_t configureType = 0;
  uint8_t relayIeee[8] = {}, relayEndpoint = 0;
  if (strncmp(value, "readattr:", 9) == 0) {
    char device[29] = {};
    if (strlen(value) != 38 || value[28] != ':' || value[33] != ':') return false;
    memcpy(device, value, 28);
    if (!parseDevice(device, "readattr:", relayIeee, &relayEndpoint)) return false;
    uint16_t cluster = 0, attribute = 0;
    for (uint8_t i = 0; i < 4; ++i) {
      const int c = hexDigit(value[29 + i]), a = hexDigit(value[34 + i]);
      if (c < 0 || a < 0) return false;
      cluster = (cluster << 4) | c;
      attribute = (attribute << 4) | a;
    }
    if (ZigbeeBridge::requestMeteringDiagnostics(relayIeee, relayEndpoint, cluster, attribute))
      WebMessage::success("Attribute read queued. Result is included in Copy diagnostics.");
    else
      WebMessage::error("HA endpoint unavailable. Retry interview first.");
    return true;
  }
  if (parseDevice(value, "metering:", relayIeee, &relayEndpoint)) {
    if (ZigbeeBridge::requestMeteringDiagnostics(relayIeee, relayEndpoint))
      WebMessage::success("Metering reads queued. Refresh diagnostics after the replies arrive.");
    else
      WebMessage::error("Metering endpoint unavailable. Retry interview first.");
    return true;
  }
  bool configureLight = false;
  configureLight = parseDevice(value, "light:", relayIeee, &relayEndpoint);
  if (configureLight || parseDevice(value, "relay:", relayIeee, &relayEndpoint)) {
    ZigbeeInterview::Info interview = {};
    if (!ZigbeeInterview::get(relayIeee, &interview)) return false;
    wizardDevice = {};
    memcpy(wizardDevice.ieee, relayIeee, 8);
    memcpy(wizardIeee, relayIeee, 8);
    memcpy(wizardDevice.manufacturer, interview.manufacturer, sizeof(wizardDevice.manufacturer));
    memcpy(wizardDevice.model, interview.model, sizeof(wizardDevice.model));
    wizardDevice.endpoint = relayEndpoint;
    wizardStep = 2;
    measurementType = configureLight ? ZigbeeBridge::MeasurementType::Lighting : ZigbeeBridge::MeasurementType::Relay;
    relayMeter = true;
    for (auto &source : sources) source = {};
#ifdef SUPLA_ZIGBEE_GENERIC
    editingButton = addingButton = false;
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    return true;
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if (strncmp(value, "configure:", 10) == 0 && value[10] >= '1' &&
      value[10] <= '6' && !value[11])
    configureType = static_cast<uint8_t>(value[10] - '0');
#endif
  if (strcmp(value, "configure") == 0 || configureType) {
#ifdef SUPLA_ZIGBEE_GENERIC
    editingButton = false;
    addingButton = false;
#endif
    ZigbeeBridge::DiscoveredDevice device = {};
    if (ZigbeeBridge::getDiscoveredDevice(&device) && !device.recognized &&
        device.manufacturer[0] && device.model[0]) {
      wizardDevice = device;
      memcpy(wizardIeee, device.ieee, sizeof(wizardIeee));
      wizardStep = configureType ? 2 : 1;
      if (configureType)
        measurementType = static_cast<ZigbeeBridge::MeasurementType>(configureType);
      temperature = {};
      humidity = {};
      kpop = {};
      for (auto &source : sources) source = {};
      kpopCluster = kpopAttribute = 0;
      kpopUnit = 0;
      batteryDp = 0;
      binaryDp = 0;
      binaryFunction = SUPLA_CHANNELFNC_BINARY_SENSOR;
      memset(buttonConfigurations, 0, sizeof(buttonConfigurations));
      buttonCount = 1;
      learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
      ZigbeeBridge::endButtonLearning();
      genericLearning = false;
#endif
      learningEvent = 0xFF;
      learningDiscovery = false;
      learningStatus[0] = 0;
    }
    return true;
  }
  if (strncmp(value, "type:", 5) == 0 && value[5] >= '1' &&
      (value[5] <= '7'
       || value[5] == '9'
      )
      && !value[6] && wizardStep == 1) {
    measurementType = static_cast<ZigbeeBridge::MeasurementType>(value[5] - '0');
    relayMeter = true;
    wizardStep = 2;
    temperature = {};
    humidity = {};
    kpop = {};
    for (auto &source : sources) source = {};
    kpopCluster = kpopAttribute = 0;
    kpopUnit = 0;
    batteryDp = 0;
    binaryDp = 0;
    binaryFunction = SUPLA_CHANNELFNC_BINARY_SENSOR;
    memset(buttonConfigurations, 0, sizeof(buttonConfigurations));
    buttonCount = 1;
    learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    learningEvent = 0xFF;
    learningDiscovery = false;
    learningStatus[0] = 0;
    return true;
  }
  if (wizardStep == 2 && measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      (strncmp(value, "learn:", 6) == 0 || strncmp(value, "clear:", 6) == 0)) {
    char *end = nullptr;
    const long button = strtol(value + 6, &end, 10);
    if (!end || *end != ':' || button < 0 ||
        button >= buttonCount || end[1] < '0' || end[1] > '2' || end[2])
      return false;
    const uint8_t event = static_cast<uint8_t>(end[1] - '0');
    if (value[0] == 'c') {
      buttonConfigurations[button].signatures[event] = {};
      learningEvent = 0xFF;
      learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
      ZigbeeBridge::endButtonLearning();
      genericLearning = false;
#endif
      learningDiscovery = false;
    } else {
      ZigbeeBridge::LastCommand command = {};
      learningAfter = learningCommand(wizardIeee, &command) ? command.serial : 0;
      learningButton = static_cast<uint8_t>(button);
      learningEvent = event;
      learningDiscovery = false;
      learningStarted = millis();
#ifdef SUPLA_ZIGBEE_GENERIC
      startGenericLearning();
#endif
    }
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      (strcmp(value, "learnbuttons") == 0 ||
       strcmp(value, "learnbuttons:1") == 0 ||
       strcmp(value, "learnbuttons:2") == 0)) {
    uint8_t event = 0;
    for (; event < 3; ++event) {
      bool complete = true;
      for (uint8_t button = 0; button < buttonCount; ++button)
        complete &= buttonConfigurations[button].signatures[event].enabled;
      if (!complete) break;
    }
    if (event >= 3) event = 0;
    uint8_t button = 0;
    if (event != 0) {
      for (; button < buttonCount; ++button) {
        if (buttonConfigurations[button].signatures[event].enabled) continue;
        break;
      }
      if (button >= buttonCount) return false;
    }
    learningButton = button;
    learningEvent = event;
    learningDiscovery = true;
    learningStatus[0] = 0;
    learningStarted = millis();
#ifdef SUPLA_ZIGBEE_GENERIC
    startGenericLearning();
#endif
    learningAfter = 0;
    ZigbeeBridge::LastCommand command = {};
    if (learningCommand(wizardIeee, &command)) learningAfter = command.serial;
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strncmp(value, "learnbutton:", 12) == 0) {
    const long button = strtol(value + 12, nullptr, 10);
    if (button < 0 || button >= buttonCount) return false;
    learningButton = static_cast<uint8_t>(button);
    learningEvent = 0;
    learningDiscovery = false;
    learningStatus[0] = 0;
    learningStarted = millis();
#ifdef SUPLA_ZIGBEE_GENERIC
    startGenericLearning();
#endif
    learningAfter = 0;
    ZigbeeBridge::LastCommand command = {};
    if (learningCommand(wizardIeee, &command)) learningAfter = command.serial;
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strncmp(value, "learnaction:", 12) == 0) {
    char *end = nullptr;
    const long button = strtol(value + 12, &end, 10);
    if (!end || *end != ':' || button < 0 || button >= buttonCount ||
        end[1] < '0' || end[1] > '2' || end[2])
      return false;
    learningButton = static_cast<uint8_t>(button);
    learningEvent = static_cast<uint8_t>(end[1] - '0');
    learningDiscovery = false;
    learningStatus[0] = 0;
    learningStarted = millis();
#ifdef SUPLA_ZIGBEE_GENERIC
    startGenericLearning();
#endif
    learningAfter = 0;
    ZigbeeBridge::LastCommand command = {};
    if (learningCommand(wizardIeee, &command)) learningAfter = command.serial;
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strcmp(value, "finishbutton") == 0) {
    while (buttonCount > 1) {
      bool configured = false;
      for (uint8_t action = 0; action < 3; ++action)
        configured |= buttonConfigurations[buttonCount - 1].signatures[action].enabled;
      if (configured) break;
      --buttonCount;
    }
    learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    learningEvent = 0xFF;
    learningDiscovery = false;
    learningStatus[0] = 0;
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strcmp(value, "skipaction") == 0) {
    if (learningButton >= buttonCount || learningEvent >= 3) return false;
    learningStatus[0] = 0;
    ++learningEvent;
    learningDiscovery = false;
    learningStarted = millis();
#ifdef SUPLA_ZIGBEE_GENERIC
    startGenericLearning();
#endif
    ZigbeeBridge::LastCommand command = {};
    if (learningCommand(wizardIeee, &command)) learningAfter = command.serial;
    if (learningEvent >= 3) {
      learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
      ZigbeeBridge::endButtonLearning();
      genericLearning = false;
#endif
      learningEvent = 0xFF;
      learningDiscovery = false;
      learningStatus[0] = 0;
    }
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strcmp(value, "stoplearning") == 0) {
    while (buttonCount > 1) {
      bool configured = false;
      for (uint8_t action = 0; action < 3; ++action)
        configured |= buttonConfigurations[buttonCount - 1].signatures[action].enabled;
      if (configured) break;
      --buttonCount;
    }
    learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    learningEvent = 0xFF;
    learningDiscovery = false;
    learningStatus[0] = 0;
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strcmp(value, "addbutton") == 0 &&
      buttonCount < ZigbeeBridge::kMaxActionTriggerButtons) {
    uint8_t button = buttonCount - 1;
    bool configured = false;
    for (uint8_t action = 0; action < 3; ++action)
      configured |= buttonConfigurations[button].signatures[action].enabled;
    if (configured) button = buttonCount++;
    learningButton = button;
    learningEvent = 0;
    learningDiscovery = true;
    learningStatus[0] = 0;
    learningStarted = millis();
#ifdef SUPLA_ZIGBEE_GENERIC
    startGenericLearning();
#endif
    ZigbeeBridge::LastCommand command = {};
    learningAfter = learningCommand(wizardIeee, &command) ? command.serial : 0;
    return true;
  }
  if (wizardStep == 2 &&
      measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strncmp(value, "removebutton:", 13) == 0) {
    char *end = nullptr;
    const long button = strtol(value + 13, &end, 10);
    if (!end || *end || button <= 0 || button >= buttonCount) return false;
    for (uint8_t i = static_cast<uint8_t>(button); i + 1 < buttonCount; ++i)
      buttonConfigurations[i] = buttonConfigurations[i + 1];
    buttonConfigurations[buttonCount - 1] = {};
    --buttonCount;
    learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    learningEvent = 0xFF;
    learningDiscovery = false;
    return true;
  }
  if (strcmp(value, "save") == 0 && wizardStep == 2) {
    if (measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
        learningButton < buttonCount && learningEvent < 3) {
      WebMessage::error("Finish or stop learning before saving.");
      return false;
    }
    saveRequested = true;
    return true;
  }
  if (strcmp(value, "cancel") == 0) {
#ifdef SUPLA_ZIGBEE_GENERIC
    editingButton = false;
    addingButton = false;
#endif
    wizardStep = 0;
    learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    learningEvent = 0xFF;
    learningDiscovery = false;
    return true;
  }
  if (strcmp(value, "pair") == 0) {
    if (ZigbeeBridge::openPairing())
      WebMessage::success("Zigbee pairing open for 180 seconds");
    else
      WebMessage::error("Pairing unavailable: Zigbee coordinator is not running");
    return true;
  }
  uint8_t ieee[8] = {};
  uint8_t endpoint = 0;
  if (parseNetworkAction(value, "retry:", ieee)) {
    if (ZigbeeInterview::retry(ieee))
      WebMessage::success("Zigbee interview queued");
    else
      WebMessage::error("Could not retry Zigbee interview");
    return true;
  }
  if (parseNetworkAction(value, "forget:", ieee)) {
    if (ZigbeeBridge::forgetNetworkDevice(ieee))
      WebMessage::success("Zigbee device removed from saved list");
    else
      WebMessage::error("Could not forget Zigbee device");
    return true;
  }
  ZigbeeBridge::MeasurementType selectedType =
      ZigbeeBridge::MeasurementType::TemperatureHumidity;
  bool addRequested = parseDevice(value, "add:", ieee, &endpoint);
  if (!addRequested && parseDevice(value, "addt:", ieee, &endpoint)) {
    selectedType = ZigbeeBridge::MeasurementType::Temperature;
    addRequested = true;
  }
  if (!addRequested && parseDevice(value, "addh:", ieee, &endpoint)) {
    selectedType = ZigbeeBridge::MeasurementType::Humidity;
    addRequested = true;
  }
  if (addRequested) {
    if (ZigbeeBridge::addDiscovered(ieee, endpoint, selectedType))
      WebMessage::success("Zigbee device added. Add more devices or restart the gateway.", true, "/zigbee");
    else
      WebMessage::error("Could not add Zigbee device or no free SUPLA channel");
    return true;
  }
  if (parseDevice(value, "remove:", ieee, &endpoint) &&
      ZigbeeBridge::removeDevice(ieee, endpoint))
    WebMessage::success("Zigbee channel removed. Configure the device again below.", true, "/zigbee");
  else
    WebMessage::error("Could not remove Zigbee device");
  return true;
}

void ZigbeeParameter::onProcessingEnd() {
  if (unitSaveRequested) {
    unitSaveRequested = false;
    if (ZigbeeBridge::setKpopUnit(unitIeee, unitEndpoint, kpopUnit))
      WebMessage::success("KPOP unit saved. Restart Zigbee gateway to apply it.");
    else
      WebMessage::error("Could not save KPOP unit");
    return;
  }
  if (functionSaveRequested) {
    functionSaveRequested = false;
    if (ZigbeeBridge::setBinaryFunction(functionIeee, functionEndpoint,
                                       binaryFunction))
      WebMessage::success("VirtualBinary function saved. Restart Zigbee gateway to apply it.");
    else
      WebMessage::error("Could not save VirtualBinary function");
    return;
  }
  if (localSaveRequested) {
    localSaveRequested = false;
    if (localFieldsSeen == (localButton == 0 ? 0x1B : 0x3F) &&
        ZigbeeBridge::setLocalBindings(localIeee, localEndpoint, localButton,
                                       localBindings))
      WebMessage::success("Zigbee local control saved. Restarting.", true,
                          "/zigbee");
    else
      WebMessage::error("Could not save Zigbee local control");
  }
  memset(localBindings, 0, sizeof(localBindings));
  localEndpoint = localButton = 0;
  localFieldsSeen = 0;
  if (!saveRequested) return;
  saveRequested = false;
  using Kind = ZigbeeSourceSelection::Kind;
  if (measurementType != ZigbeeBridge::MeasurementType::ActionTrigger) {
    const bool needsTemperature =
        measurementType == ZigbeeBridge::MeasurementType::Temperature ||
        measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity;
    const bool needsHumidity =
        measurementType == ZigbeeBridge::MeasurementType::Humidity ||
        measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity;
    const bool needsBinary =
        measurementType == ZigbeeBridge::MeasurementType::VirtualBinary;
    const bool needsKpop = measurementType == ZigbeeBridge::MeasurementType::Kpop;
    bool valid = true;
    for (const auto &source : sources)
      valid &= source.kind != Kind::Invalid;
    valid &= (!needsTemperature || sources[TemperatureSource].kind != Kind::None) &&
             (!needsHumidity || sources[HumiditySource].kind != Kind::None) &&
             (!needsBinary || sources[BinarySource].kind != Kind::None) &&
             (!needsKpop || sources[KpopSource].kind != Kind::None);
    valid &= sources[TemperatureSource].kind != Kind::Zcl ||
             (sources[TemperatureSource].cluster == 0x0402 &&
              sources[TemperatureSource].attribute == 0);
    valid &= sources[HumiditySource].kind != Kind::Zcl ||
             (sources[HumiditySource].cluster == 0x0405 &&
              sources[HumiditySource].attribute == 0);
    valid &= sources[BinarySource].kind != Kind::Zcl ||
             (sources[BinarySource].cluster == 0x0406 &&
              sources[BinarySource].attribute == 0) ||
             (sources[BinarySource].cluster == 0x0500 &&
              sources[BinarySource].attribute == 0x0002);
    valid &= sources[BinarySource].kind != Kind::TuyaDp ||
             sources[BinarySource].dp < 0xFE;
    if (!valid) {
      WebMessage::error("Select a valid Zigbee source for each main channel");
      return;
    }
    temperature.dp = sources[TemperatureSource].kind == Kind::TuyaDp
                         ? sources[TemperatureSource].dp : 0;
    humidity.dp = sources[HumiditySource].kind == Kind::TuyaDp
                      ? sources[HumiditySource].dp : 0;
    if (sources[TemperatureSource].kind != Kind::TuyaDp) temperature.divisor = 0;
    if (sources[HumiditySource].kind != Kind::TuyaDp) humidity.divisor = 0;
    binaryDp = sources[BinarySource].kind == Kind::TuyaDp
                   ? sources[BinarySource].dp
               : sources[BinarySource].kind == Kind::Zcl
                   ? (sources[BinarySource].cluster == 0x0500 ? 0xFE : 0xFF)
                   : 0;
    kpop.dp = sources[KpopSource].kind == Kind::TuyaDp
                  ? sources[KpopSource].dp : 0;
    kpopCluster = sources[KpopSource].kind == Kind::Zcl
                      ? sources[KpopSource].cluster : 0;
    kpopAttribute = sources[KpopSource].kind == Kind::Zcl
                        ? sources[KpopSource].attribute : 0;
    if (sources[KpopSource].kind == Kind::None) kpop.divisor = 0;
  }
  ZigbeeBridge::DiscoveredDevice device = {};
  bool currentDevice = ZigbeeBridge::getDiscoveredDevice(&device);
  if (measurementType == ZigbeeBridge::MeasurementType::Relay ||
      measurementType == ZigbeeBridge::MeasurementType::Lighting) {
    device = wizardDevice;
    currentDevice = true;
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if (editingButton || addingButton) {
    device = wizardDevice;
    currentDevice = true;
  }
#endif
  if (currentDevice && memcmp(wizardIeee, device.ieee, sizeof(wizardIeee)) != 0)
    device = wizardDevice;
  if (currentDevice &&
      memcmp(wizardIeee, device.ieee, sizeof(wizardIeee)) == 0 &&
      (measurementType == ZigbeeBridge::MeasurementType::ActionTrigger
           ? ZigbeeBridge::configureButtons(device.ieee, device.endpoint,
                                            buttonConfigurations, buttonCount)
           : measurementType == ZigbeeBridge::MeasurementType::Relay
               ? ZigbeeBridge::configureRelay(device.ieee, device.endpoint, relayMeter)
           : measurementType == ZigbeeBridge::MeasurementType::Lighting
               ? ZigbeeBridge::configureLighting(device.ieee, device.endpoint)
           : ZigbeeBridge::configureDiscovered(measurementType, temperature,
                                               humidity, batteryDp, binaryDp,
                                               kpop, kpopCluster,
                                               kpopAttribute,
                                               kpopUnit, binaryFunction))) {
    wizardStep = 0;
    learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    learningEvent = 0xFF;
    learningDiscovery = false;
#ifdef SUPLA_ZIGBEE_GENERIC
    if (editingButton || addingButton) {
      editingButton = addingButton = false;
      WebMessage::success("Saved. Restart the gateway to apply the ActionTrigger channel.");
    } else
#endif
    WebMessage::success("Zigbee profile saved. Add more devices or restart the gateway.");
  } else {
    WebMessage::error("Invalid mapping or no free SUPLA channel");
  }
}

}  // namespace Html
}  // namespace Supla

#endif
