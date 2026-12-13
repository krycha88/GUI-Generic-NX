// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zigbee_parameter.h"

#ifdef SUPLA_ZIGBEE

#include "zigbee_bridge.h"
#include "zigbee_interview.h"
#include "zigbee_capabilities.h"
#include "zigbee_definitions.h"
#include "../html/web_message.h"
#include "../language/language.h"
#include "../network/flash_web.h"
#include "../device/channel_manager.h"
#include "../device/device_config.h"
#include <supla/channels/channel.h>
#include <supla/channels/binary_sensor_channel.h>
#include <supla/log_wrapper.h>

#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <cJSON.h>

extern ChannelManager cm;

namespace {
#ifdef SUPLA_ZIGBEE_GENERIC
uint8_t tuyaButtonPresetCount(const char *manufacturer, const char *model) {
  static constexpr struct {
    const char *manufacturer;
    const char *model;
    uint8_t buttons;
  } presets[] = {
      {"_TZ3000_dfgbtub0", "TS0042", 2},
      {"_TZ3000_tzvbimpq", "TS0042", 2},
      {"_TZ3000_famkxci2", "TS0043", 3},
      {"_TZ3000_zgyzgdua", "TS0044", 4},
      {"_TZ3000_wkai4ga5", "TS0044", 4},
      {"_TZ3000_mh9px7cq", "TS0044", 4},
      {"_TZ3000_j61x9rxn", "TS0044", 4},
      {"_TZ3000_a4xycprs", "TS0044", 4},
      {"_TZ3000_dziaict4", "TS0044", 4},
      {"_TZ3000_u3nv1jwk", "TS0044", 4},
      {"_TZ3000_bgtzm4ny", "TS0044", 4},
      {"_TZ3000_ee8nrt2l", "TS0044", 4},
      {"HOBEIAN", "TS0044", 4},
      {"_TZ3000_kfu8zapd", "TS0044", 4},
      {"_TZ3000_5tqxpine", "TS0044", 4},
      {"_TZ3000_iszegwpd", "TS0046", 6},
  };
  for (const auto &preset : presets)
    if (strcmp(manufacturer, preset.manufacturer) == 0 && strcmp(model, preset.model) == 0)
      return preset.buttons;
  return 0;
}

bool isTuyaPresetEvent(const ZigbeeBridge::LastCommand &event) {
  return event.cluster == 0x0006 && event.command == 0xFD &&
         event.payloadLength == 1 && event.capturedLength == 1 && event.payload[0] <= 2;
}

bool tuyaPresetConflicts(const uint8_t ieee[8], uint8_t buttons) {
  for (uint8_t i = 0; i < 4; ++i) {
    ZigbeeBridge::LastCommand event = {};
    if (ZigbeeBridge::getButtonEvidenceAt(ieee, i, &event) &&
        (event.endpoint > buttons || !isTuyaPresetEvent(event))) return true;
  }
  return false;
}
#endif

uint8_t learningButtonLimit(uint8_t activeEndpointCount,
                            const ZigbeeBridge::DiscoveredDevice &device) {
#ifdef SUPLA_ZIGBEE_GENERIC
  if (!activeEndpointCount)
    activeEndpointCount = tuyaButtonPresetCount(device.manufacturer, device.model);
#else
  (void)device;
#endif
  if (activeEndpointCount < 2) return 0;
  return activeEndpointCount < ZigbeeBridge::kMaxActionTriggerButtons
             ? activeEndpointCount : ZigbeeBridge::kMaxActionTriggerButtons;
}

bool hasLearnedActions(const ZigbeeBridge::ButtonConfiguration *buttons, uint8_t count) {
  for (uint8_t i = 0; i < count; ++i)
    for (const auto &signature : buttons[i].signatures)
      if (signature.enabled) return true;
  return false;
}

void nextButtonGesture(const ZigbeeBridge::ButtonConfiguration *buttons, uint8_t count,
                       uint8_t &button, uint8_t &gesture) {
  for (; gesture < 3; ++gesture, button = 0) {
    for (; button < count; ++button) {
      if (!buttons[button].signatures[gesture].enabled) return;
    }
  }
}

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

void sendProfileName(Supla::WebSender *sender, const char *name) {
  for (; *name; ++name) {
    switch (*name) {
      case '<': sender->send("&lt;"); break;
      case '>': sender->send("&gt;"); break;
      case '&': sender->send("&amp;"); break;
      default: sender->send(name, 1); break;
    }
  }
}

#ifdef SUPLA_ZIGBEE_GENERIC
void sendJsonDownloadPart(Supla::WebSender *sender, const char *part) {
  constexpr char digits[] = "0123456789ABCDEF";
  char chunk[96];
  while (*part) {
    uint8_t used = 0;
    for (; *part && used + 3 <= sizeof(chunk); ++part) {
      const uint8_t value = *part;
      chunk[used++] = '%';
      chunk[used++] = digits[value >> 4];
      chunk[used++] = digits[value & 15];
    }
    sender->send(chunk, used);
  }
}

bool sendJsonProfiles(Supla::WebSender *sender, uint8_t *data, size_t size) {
  constexpr char header[] = "{\n  \"version\": 1,\n  \"profiles\": [\n";
  constexpr char footer[] = "\n  ]\n}\n";
  struct Download {
    Supla::WebSender *sender;
    size_t bytes;
    bool first = true;
    bool valid = true;
  } download{sender, sizeof(header) + sizeof(footer) - 2};
  sendJsonDownloadPart(sender, header);
  const bool visited = ZigbeeBridge::visitPortableProfiles(data, size,
      [](const ZigbeeBridge::PortableProfileView &profile, void *context) {
        auto &download = *static_cast<Download *>(context);
        if (!download.valid) return;
        std::unique_ptr<cJSON, decltype(&cJSON_Delete)> entry(cJSON_CreateObject(), cJSON_Delete);
        if (!entry ||
            !cJSON_AddStringToObject(entry.get(), "manufacturer", profile.manufacturer) ||
            !cJSON_AddStringToObject(entry.get(), "model", profile.model) ||
            !cJSON_AddStringToObject(entry.get(), "type", ZigbeeBridge::portableProfileType(profile.type))) {
          download.valid = false;
          return;
        }
        const auto number = [&](cJSON *target, const char *key, unsigned value) {
          if (!cJSON_AddNumberToObject(target, key, value)) download.valid = false;
        };
        if (profile.buttons) {
          cJSON *rows = cJSON_AddArrayToObject(entry.get(), "buttons");
          const char *gestures[] = {"click", "doubleClick", "hold"};
          for (uint8_t i = 0; rows && i < profile.buttons->buttonCount; ++i) {
            cJSON *row = cJSON_CreateObject();
            if (!row || !cJSON_AddItemToArray(rows, row)) {
              cJSON_Delete(row);
              download.valid = false;
              return;
            }
            bool hasEndpoint = false;
            for (uint8_t action = 0; action < 3; ++action) {
              const auto &signature = profile.buttons->buttons[i].signatures[action];
              if (!signature.enabled) continue;
              if (!hasEndpoint) number(row, "endpoint", signature.endpoint);
              hasEndpoint = true;
              cJSON *gesture = cJSON_AddObjectToObject(row, gestures[action]);
              if (!gesture) { download.valid = false; return; }
              number(gesture, "cluster", signature.cluster);
              number(gesture, "command", signature.command);
              char payload[2 * sizeof(signature.payload) + 1] = {};
              for (uint8_t j = 0; j < signature.length; ++j)
                snprintf(payload + j * 2, 3, "%02X", signature.payload[j]);
              if (!cJSON_AddStringToObject(gesture, "payload", payload)) download.valid = false;
            }
          }
          if (!rows) download.valid = false;
        } else if (profile.type == ZigbeeBridge::MeasurementType::Relay) {
          number(entry.get(), "endpoint", profile.endpoint);
          const bool saved = profile.meter == ZigbeeBridge::RelayMeterPreset::Conflict
              ? cJSON_AddNullToObject(entry.get(), "energyMeter") != nullptr
              : cJSON_AddBoolToObject(entry.get(), "energyMeter",
                    profile.meter == ZigbeeBridge::RelayMeterPreset::Enabled) != nullptr;
          if (!saved) download.valid = false;
        } else {
          const auto optional = [&](const char *key, unsigned value) {
            if (value) number(entry.get(), key, value);
          };
          optional("temperatureDp", profile.temperature.dp);
          optional("temperatureDivisor", profile.temperature.divisor);
          optional("humidityDp", profile.humidity.dp);
          optional("humidityDivisor", profile.humidity.divisor);
          optional("batteryDp", profile.batteryDp);
          optional("binaryDp", profile.binaryDp);
          optional("binaryFunction", profile.binaryFunction);
          optional("addTamper", profile.addTamper);
          optional("measurementDp", profile.kpop.dp);
          optional("measurementDivisor", profile.kpop.divisor);
          optional("measurementCluster", profile.kpopCluster);
          optional("measurementAttribute", profile.kpopAttribute);
          optional("measurementUnit", profile.kpopUnit);
        }
        if (!download.valid) return;
        char *json = cJSON_Print(entry.get());
        if (!json) { download.valid = false; return; }
        const size_t bytes = strlen(json) + (download.first ? 0 : 2);
        if (bytes <= ZigbeeBridge::kMaxPortableProfileJsonBytes - download.bytes) {
          if (!download.first) sendJsonDownloadPart(download.sender, ",\n");
          sendJsonDownloadPart(download.sender, json);
          download.bytes += bytes;
          download.first = false;
        } else {
          download.valid = false;
        }
        cJSON_free(json);
      }, &download);
  sendJsonDownloadPart(sender, footer);
  return visited && download.valid;
}

uint32_t buttonProfileToken(const uint8_t *data, size_t size) {
  uint32_t token = 2166136261u;
  for (size_t i = 0; i < size; ++i) token = (token ^ data[i]) * 16777619u;
  return token;
}

bool saveConfiguredButtonProfile(const uint8_t ieee[8]) {
  std::unique_ptr<ZigbeeBridge::ButtonProfile> profile(new (std::nothrow) ZigbeeBridge::ButtonProfile);
  return profile && (!ZigbeeBridge::captureButtonProfile(ieee, profile.get()) ||
                     ZigbeeBridge::saveButtonProfile(*profile));
}

void sendProfileButtonMapping(Supla::WebSender *sender, uint8_t endpoint,
                              const ZigbeeBridge::ButtonSignature signatures[3]) {
  const char *gestures[] = {S_ZB_CLICK, S_ZB_DOUBLE_CLICK, S_ZB_HOLD};
  char line[120];
  snprintf(line, sizeof(line), "<li>EP%u", endpoint);
  sender->send(line);
  for (uint8_t action = 0; action < 3; ++action) {
    const auto &signature = signatures[action];
    if (!signature.enabled) continue;
    snprintf(line, sizeof(line), "<br>%s: %04X/%02X/", gestures[action],
             signature.cluster, signature.command);
    sender->send(line);
    for (uint8_t byte = 0; byte < signature.length && byte < sizeof(signature.payload); ++byte) {
      snprintf(line, sizeof(line), "%02X", signature.payload[byte]);
      sender->send(line);
    }
  }
  sender->send("</li>");
}

void sendButtonProfiles(Supla::WebSender *sender, const ZigbeeBridge::DiscoveredDevice &device) {
  std::unique_ptr<ZigbeeBridge::ButtonProfile> profile(new (std::nothrow) ZigbeeBridge::ButtonProfile);
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[ZigbeeBridge::kMaxButtonProfileBytes]);
  if (!profile || !data) return;
  for (unsigned i = 0; i < 0xFF && ZigbeeBridge::getButtonProfile(i, profile.get()); ++i) {
    if (strcmp(profile->manufacturer, device.manufacturer) != 0 ||
        strcmp(profile->model, device.model) != 0) continue;
    const size_t size = ZigbeeBridge::encodeButtonProfile(*profile, data.get(),
                                                         ZigbeeBridge::kMaxButtonProfileBytes);
    if (!size) continue;
    sender->send("<details><summary>" S_ZB_SAVED_FOR);
    sendProfileName(sender, profile->manufacturer);
    sender->send(" / ");
    sendProfileName(sender, profile->model);
    sender->send("</summary>");
    uint8_t matching = 0, different = 0;
    char line[250];
    sender->send("<ul>");
    for (uint8_t button = 0; button < profile->buttonCount; ++button) {
      const auto &signatures = profile->buttons[button].signatures;
      uint8_t endpoint = 0;
      for (const auto &signature : signatures)
        if (signature.enabled) endpoint = signature.endpoint;
      ZigbeeBridge::LastCommand evidence = {};
      const bool observed = ZigbeeBridge::getButtonEvidence(device.ieee, endpoint, &evidence);
      bool matches = false;
      sendProfileButtonMapping(sender, endpoint, signatures);
      for (const auto &signature : signatures) {
        if (!signature.enabled) continue;
        matches |= observed && evidence.cluster == signature.cluster &&
                   evidence.command == signature.command &&
                   evidence.payloadLength == signature.length &&
                   evidence.capturedLength == signature.length &&
                   memcmp(evidence.payload, signature.payload, signature.length) == 0;
      }
      matching += matches;
      different += observed && !matches;
    }
    sender->send("</ul>");
    snprintf(line, sizeof(line), "<p>%s" S_ZB_PROFILE_COMPARISON "</p>",
             S_ZB_MODEL_MATCH,
             matching, profile->buttonCount, different);
    sender->send(line);
    if (different)
      sender->send("<form method='post' action='/zigbee' onchange='this.dataset.dirty=1'>"
                   "<label><input type='checkbox' required> " S_ZB_VERIFY_MAPPING "</label>");
    else
      sender->send("<form method='post' action='/zigbee'>");
    snprintf(line, sizeof(line),
             "<button name='zbAction' value='applybp:%02X%08lX:%02X%02X%02X%02X%02X%02X%02X%02X'>" S_ZB_APPLY_SAVED "</button></form></details>",
             i, static_cast<unsigned long>(buttonProfileToken(data.get(), size)),
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0]);
    sender->send(line);
  }
}
#endif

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
    case ZigbeeInterview::State::Joined: return S_ZB_WAITING;
    case ZigbeeInterview::State::Interviewing: return S_ZB_INTERVIEWING;
    case ZigbeeInterview::State::Ready: return S_ZB_READY;
    case ZigbeeInterview::State::Partial: return S_ZB_PARTIAL;
    case ZigbeeInterview::State::Failed: return S_ZB_FAILED;
    case ZigbeeInterview::State::Left: return S_ZB_LEFT;
  }
  return S_ZB_UNKNOWN;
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
    case ZigbeeBridge::MeasurementType::Temperature: return S_TEMPERATURE;
    case ZigbeeBridge::MeasurementType::TemperatureHumidity: return S_ZB_TEMP_HUMI;
    case ZigbeeBridge::MeasurementType::Humidity: return S_HUMIDITY;
    case ZigbeeBridge::MeasurementType::VirtualBinary: return "VirtualBinary";
    case ZigbeeBridge::MeasurementType::IasTamper: return "Tamper";
    case ZigbeeBridge::MeasurementType::ActionTrigger: return S_ZB_TRIGGER;
    case ZigbeeBridge::MeasurementType::Relay: return S_ZB_RELAY_SOCKET;
    case ZigbeeBridge::MeasurementType::ElectricityMeter: return S_ZB_METER;
    case ZigbeeBridge::MeasurementType::Lighting: return "RGB + CCT";
    case ZigbeeBridge::MeasurementType::Kpop: return S_ZB_GENERAL_MEASUREMENT;
  }
  return S_ZB_UNKNOWN;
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
  const char *labels[] = {S_TEMPERATURE, S_HUMIDITY, "KPOP", "VirtualBinary"};
  const char *divisors[] = {"tempDiv", "humiDiv", "kpopDiv"};
  char line[320] = {};
  snprintf(line, sizeof(line),
           "<fieldset><legend><strong>%s</strong></legend>"
           "<label style='display:block" S_ZB_SOURCES_LABEL
           "<select style='display:block;width:100%%;margin:6px 0' name='source%u' id='source%u' onchange='zbSourcePreview(%u)'>"
           "<option value='N'>%s</option>", labels[slot], slot, slot, slot,
           slot == KpopSource ? S_ZB_NONE : S_ZB_SELECT_SOURCE_2);
  sender->send(line);
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    if (slot == BinarySource
            ? value.datatype != 0x04 || value.value < 0 || value.value > 1 ||
                  value.dp >= 0xFE
            : value.datatype != 0x02)
      continue;
    snprintf(line, sizeof(line),
             "<option value='D%u' data-raw='%ld'%s>Tuya DP %u" S_ZB_RAW_LABEL "</option>",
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
             "<option value='Z04020000' data-raw='%.0f'%s>ZCL " S_ZB_ZCL_TEMP "</option>",
             device.temperature * 100, !suggestedDp ? " selected" : "");
    sender->send(line);
  } else if (!standardCount && slot == HumiditySource && device.hasHumidity) {
    snprintf(line, sizeof(line),
             "<option value='Z04050000' data-raw='%.0f'%s>ZCL " S_ZB_ZCL_HUM "</option>",
             device.humidity * 100, !suggestedDp ? " selected" : "");
    sender->send(line);
  }
  for (uint8_t i = 0; i < device.zclValueCount; ++i) {
    const auto &value = device.zclValues[i];
    if (!supportsZclSource(slot, value)) continue;
    const char *name = slot == TemperatureSource ? S_ZB_ZCL_TEMP
                       : slot == HumiditySource ? S_ZB_ZCL_HUM
                       : slot == BinarySource
                           ? (value.cluster == 0x0500 ? S_ZB_ZCL_IAS : S_ZB_OCCUPANCY)
                       : value.cluster == 0x0400 ? S_ZB_ZCL_LIGHT
                       : "measurement";
    snprintf(line, sizeof(line),
             "<option value='Z%04X%04X' data-raw='%ld'%s>ZCL %s 0x%04X / 0x%04X" S_ZB_RAW_LABEL "</option>",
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
    Supla::sendFlash(sender, PSTR("<p><strong>" S_ZB_CONFIRM_SOURCE "</p>"));
#endif
  if (slot == KpopSource) {
    Supla::sendFlash(sender, PSTR("<div id='kpopExtras'>"));
    sendKpopUnit(sender, suggestedUnit);
  }
  if (slot != BinarySource) {
    snprintf(line, sizeof(line),
             "<label style='display:block' id='format%u" S_ZB_DIVIDER_LABEL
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
           "<p>" S_ZB_PREVIEW " <strong id='preview%u'>" S_ZB_SELECT_SOURCE "</strong></p>%s</fieldset>",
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
  const char *actions[] = {S_ZB_SINGLE, S_ZB_DOUBLE, S_ZB_HOLD};
  for (uint8_t action = 0; action < 3; ++action) {
    const auto &signature = current.signatures[action];
    const bool staged = !sameSignature(signature, saved.signatures[action]);
    char row[320] = {};
    snprintf(row, sizeof(row), "<p><strong>%s</strong>: %s%s</p>", actions[action],
             signature.enabled ? (staged ? S_ZB_STAGED : S_ZB_SAVED) : S_ZB_UNASSIGNED,
             !signature.enabled && staged ? " (Staged)" : "");
    sender->send(row);
    if (!signature.enabled) continue;
    char payload[49] = {};
    for (uint8_t i = 0; i < signature.length && i < sizeof(signature.payload); ++i)
      snprintf(payload + i * 2, 3, "%02X", signature.payload[i]);
    snprintf(row, sizeof(row), "<details><summary>" S_ZB_ADVANCED "</summary>" S_ZB_FINGERPRINT " <code>%u/%04X/%02X/%u/%s</code></details>",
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
                               ? PSTR("<details open><summary>" S_ZB_SUGGESTED_SOURCES "</summary>")
                               : PSTR("<details><summary>" S_ZB_SUGGESTED_SOURCES "</summary>"));
  Supla::sendFlash(sender, PSTR("<p>" S_ZB_DP_HINT "</p>"));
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
             value.dp, temperature ? S_ZB_POSSIBLE_TEMP :
                       humidity ? S_ZB_POSSIBLE_HUMI :
                                  S_ZB_POSSIBLE_HUMI_BAT,
             temperature ? 1 : 0, static_cast<double>(value.value) / divisor,
             temperature ? "&deg;C" : "%",
             (temperature && proposals.temperature == value.dp) || humidity
                 ? " (" S_ZB_SUGGESTED ")" : S_ZB_REQUIRES_CONFIRM,
             value.dp <= 5 ? " <strong>" S_ZB_LOW_DP "</strong>" : "");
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

#endif


void sendBinaryFunction(Supla::WebSender *sender, uint16_t selected) {
  struct FunctionOption { uint16_t function; const char *name; };
  static const FunctionOption options[] = {
      {SUPLA_CHANNELFNC_NONE, S_DISABLED},
      {SUPLA_CHANNELFNC_NOLIQUIDSENSOR, S_ZB_FN_NO_LIQUID},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_DOOR, S_ZB_FN_DOOR},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_WINDOW, S_ZB_FN_WINDOW},
      {SUPLA_CHANNELFNC_HOTELCARDSENSOR, S_ZB_FN_HOTEL},
      {SUPLA_CHANNELFNC_ALARMARMAMENTSENSOR, S_ZB_FN_ALARM},
      {SUPLA_CHANNELFNC_MAILSENSOR, S_ZB_FN_MAIL},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_ROLLERSHUTTER, S_ZB_FN_SHUTTER},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_ROOFWINDOW, S_ZB_FN_ROOF_WINDOW},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_GARAGEDOOR, S_ZB_FN_GARAGE},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_GATE, S_ZB_FN_GATE},
      {SUPLA_CHANNELFNC_OPENINGSENSOR_GATEWAY, S_ZB_FN_GATEWAY},
      {SUPLA_CHANNELFNC_CONTAINER_LEVEL_SENSOR, S_ZB_FN_LEVEL},
      {SUPLA_CHANNELFNC_FLOOD_SENSOR, S_ZB_FN_FLOOD},
      {SUPLA_CHANNELFNC_BINARY_SENSOR, S_FN_BINARY_SENSOR},
      {SUPLA_CHANNELFNC_MOTION_SENSOR, S_ZB_FN_MOTION},
  };
  Supla::BinarySensorChannel channel;
  Supla::sendFlash(sender, PSTR("<label>" S_ZB_CHANNEL_FUNCTION "<select name='binaryFunction'>"));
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
  const char *names[] = {S_ZB_NO_UNIT, "lx", "&deg;C", "%"};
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
                            ? S_ZB_LEFT
                            : device.state == ZigbeeBridge::NetworkState::Saved
                                  ? S_ZB_SAVED_BEFORE
                            : device.state == ZigbeeBridge::NetworkState::Rejoined
                                  ? S_ZB_REJOINED : S_ZB_JOINED;
    char row[180] = {};
    char nwk[8] = "unknown";
    if (device.state != ZigbeeBridge::NetworkState::Saved)
      snprintf(nwk, sizeof(nwk), "0x%04X", device.nwk);
    if (added)
      snprintf(row, sizeof(row), "<p>NWK: %s; " S_ZB_STATE_LABEL " %s</p>", nwk, state);
    else
      snprintf(row, sizeof(row),
               "<p>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X"
               "<br>NWK: %s<br>" S_ZB_STATE_LABEL " %s</p>",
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
                               ? S_ZB_GUI_PROFILE
                               : S_ZB_BUILTIN_DEF;
      snprintf(row, sizeof(row),
               "<p>" S_ZB_NETWORK_CHANNEL "%s, endpoint %u: %s</p>",
               saved.channel,
               saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary
                   ? " (VirtualBinary)" : "",
               saved.endpoint, origin);
      sender->send(row);
      if (saved.measurementType == ZigbeeBridge::MeasurementType::ElectricityMeter)
        Supla::sendFlash(sender, PSTR("<p>Standard ZCL: 0x0B04 voltage/current/power; 0x0702 energy. "
                                    S_ZB_METER_SCALES "</p>"));
#ifdef SUPLA_ZIGBEE_GENERIC
      const char *mappingSource = saved.mappingOrigin == ZigbeeBridge::MappingOrigin::StandardZcl
                                      ? "STANDARD_ZCL"
                                  : saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile
                                      ? "SAVED_PROFILE" : "KNOWN_MODEL";
      const bool hasTemperature = saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
                                  saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity;
      const bool hasHumidity = saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
                               saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity;
      const char *names[] = {S_TEMPERATURE, S_HUMIDITY, S_ZB_BATTERY};
      const bool present[] = {hasTemperature, hasHumidity, saved.batteryDp || saved.hasBattery};
      const bool verified[] = {saved.hasTemperature, saved.hasHumidity, saved.hasBattery};
      const uint8_t dps[] = {saved.temperatureSource.dp, saved.humiditySource.dp, saved.batteryDp};
      for (uint8_t capability = 0; capability < 3; ++capability) {
        if (!present[capability]) continue;
        snprintf(row, sizeof(row),
                 "<p>" S_ZB_PRESENT_SOURCE "</p>",
                 names[capability], mappingSource, dps[capability] ? "TUYA_DP" : "STANDARD_ZCL",
                 verified[capability] ? S_ZB_VALID_VALUE : S_ZB_MAPPED_WAIT);
        sender->send(row);
      }
#endif
      if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
          saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile) {
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"));
        sendBinaryFunction(sender, saved.binaryFunction);
        snprintf(row, sizeof(row),
                 "<button name='zbAction' value='function:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_SAVE_FUNCTION "</button></form>",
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
                 "<button name='zbAction' value='unit:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_SAVE_KPOP "</button></form>",
                 saved.ieee[7], saved.ieee[6], saved.ieee[5], saved.ieee[4],
                 saved.ieee[3], saved.ieee[2], saved.ieee[1], saved.ieee[0],
                 saved.endpoint);
        sender->send(row);
      }
      if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::BuiltinDefinition &&
          (saved.requiredSignature & ZigbeeInterview::kTuyaSignature))
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_MATCH_MAKER_EF00 "</p>"));
      else if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile &&
               saved.measurementType != ZigbeeBridge::MeasurementType::ActionTrigger)
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_MATCH_MAKER "</p>"));
      if (saved.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
#ifdef SUPLA_ZIGBEE_GENERIC
        if (saved.mappingOrigin != ZigbeeBridge::MappingOrigin::BuiltinDefinition) {
          snprintf(row, sizeof(row), "<form method='post' action='/zigbee'><button name='zbAction' value='editbutton:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_LEARN_ACTIONS "</button></form>",
                   saved.ieee[7], saved.ieee[6], saved.ieee[5], saved.ieee[4],
                   saved.ieee[3], saved.ieee[2], saved.ieee[1], saved.ieee[0], saved.endpoint);
          sender->send(row);
        }
#endif
        if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::BuiltinDefinition)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_BUILTIN_GESTURES "</p>"));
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
                       event == 0 ? S_ZB_SINGLE_CLICK : event == 1 ? S_ZB_DOUBLE_CLICK : S_ZB_HOLD,
                       signature.enabled ? S_ZB_LEARNED : S_ZB_NOT_LEARNED);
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
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_TEMP_LABEL " ZCL 0x0402, attribute 0x0000 / 100</p>"));
        if (saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
            saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_HUM_LABEL " ZCL 0x0405, attribute 0x0000 / 100</p>"));
        if (saved.measurementType != ZigbeeBridge::MeasurementType::Relay &&
            saved.measurementType != ZigbeeBridge::MeasurementType::ElectricityMeter &&
            saved.measurementType != ZigbeeBridge::MeasurementType::Lighting)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_BATTERY_REPORTED " ZCL 0x0001, attribute 0x0021 / 2</p>"));
      } else {
        if ((saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
             saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity) &&
            saved.temperatureSource.dp) {
          snprintf(row, sizeof(row), "<p>" S_ZB_TEMP_LABEL " DP %u / %u</p>",
                   saved.temperatureSource.dp, saved.temperatureSource.divisor);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
                   saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_TEMP_LABEL " standard ZCL 0x0402</p>"));
        if ((saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
             saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity) &&
            saved.humiditySource.dp) {
          snprintf(row, sizeof(row), "<p>" S_ZB_HUM_LABEL " DP %u / %u</p>",
                   saved.humiditySource.dp, saved.humiditySource.divisor);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
                   saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_HUM_LABEL " standard ZCL 0x0405</p>"));
        if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
            saved.binaryDp == 0xFF)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_BIN_SOURCE_OCC "</p>"));
        else if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
                 saved.binaryDp == 0xFE)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_BIN_SOURCE_IAS "</p>"));
        else if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary &&
                 saved.binaryDp) {
          snprintf(row, sizeof(row), "<p>" S_ZB_BIN_SOURCE_DP "</p>",
                   saved.binaryDp);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_BIN_SOURCE_OCC "</p>"));
        if (saved.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
            saved.kpopSource.dp) {
          snprintf(row, sizeof(row), "<p>" S_ZB_MEASUREMENT " DP %u / %u%s</p>",
                   saved.kpopSource.dp,
                   saved.kpopSource.divisor,
                   kpopUnitName(saved.kpopUnit));
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
                   saved.kpopCluster) {
          snprintf(row, sizeof(row),
                   "<p>" S_ZB_MEASUREMENT " ZCL 0x%04X / 0x%04X / %u%s</p>",
                   saved.kpopCluster, saved.kpopAttribute,
                   saved.kpopSource.divisor,
                   kpopUnitName(saved.kpopUnit));
          sender->send(row);
        }
        if (saved.batteryDp) {
          snprintf(row, sizeof(row), "<p>" S_ZB_BATTERY ": DP %u (raw %%)</p>",
                   saved.batteryDp);
          sender->send(row);
        }
      }
    }
    ZigbeeInterview::Info interview = {};
    if (ZigbeeInterview::get(device.ieee, &interview)) {
      char detail[240] = {};
      snprintf(detail, sizeof(detail),
               "<p>" S_ZB_INTERVIEW_COUNT "</p>",
               interviewState(interview.state), interview.endpointCount,
               interview.state == ZigbeeInterview::State::Partial ? S_ZB_TOTAL_UNKNOWN : "");
      sender->send(detail);
      if (interview.truncated)
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_PARTIAL_INFO "</p>"));
      else if (interview.state == ZigbeeInterview::State::Partial)
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_INTERVIEW_MISSING "</p>"));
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
                       "<p>Endpoint %u: %s; " S_ZB_CLUSTER_MAP "</p>",
                       capability.endpoint, ZigbeeCapabilities::genericName(bit));
              sender->send(detail);
            }
#endif
        const uint8_t available = capability.confirmed;
        if (capability.candidates & ZigbeeCapabilities::Temperature) {
          snprintf(detail, sizeof(detail),
                   "<p>" S_ZB_EP_TEMP "</p>", capability.endpoint,
                   capability.confirmed & ZigbeeCapabilities::Temperature
                       ? S_ZB_CONFIRMED_ZCL : S_ZB_WAIT_ZCL);
          sender->send(detail);
        }
        if (capability.candidates & ZigbeeCapabilities::Humidity) {
          snprintf(detail, sizeof(detail),
                   "<p>" S_ZB_EP_HUMI "</p>", capability.endpoint,
                   capability.confirmed & ZigbeeCapabilities::Humidity
                       ? S_ZB_CONFIRMED_ZCL : S_ZB_WAIT_ZCL);
          sender->send(detail);
        }
        if (capability.candidates & ZigbeeCapabilities::Battery) {
          snprintf(detail, sizeof(detail),
                   "<p>" S_ZB_EP_BATTERY "</p>", capability.endpoint,
                   capability.confirmed & ZigbeeCapabilities::Battery
                       ? S_ZB_CONFIRMED_ZCL
                       : S_ZB_BATTERY_WAKE);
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
            const char *labels[] = {S_TEMPERATURE, S_HUMIDITY, S_ZB_TEMP_HUMI};
            const uint8_t required[] = {ZigbeeCapabilities::Temperature,
                                        ZigbeeCapabilities::Humidity,
                                        ZigbeeCapabilities::Temperature | ZigbeeCapabilities::Humidity};
            for (uint8_t choice = 0; choice < 3; ++choice) {
              if ((confirmed & required[choice]) != required[choice]) continue;
              snprintf(action, sizeof(action),
                       "<form method='post' action='/zigbee'><button name='zbAction' value='%s%02X%02X%02X%02X%02X%02X%02X%02X:%02X'" S_ZB_ADD_LABEL "</button></form>",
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
        snprintf(detail, sizeof(detail), "<p>" S_ZB_MANUFACTURER " %s; Model: %s</p>",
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
                 ep.described ? "" : S_ZB_EP_DESCRIPTOR);
        sender->send(detail);
        if (!ep.described) continue;
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_INPUT_CLUSTERS " "));
        for (uint8_t cluster = 0; cluster < ep.inputCount; ++cluster) {
          snprintf(detail, sizeof(detail), "0x%04X ", ep.input[cluster]);
          sender->send(detail);
        }
        Supla::sendFlash(sender, PSTR("</p><p>" S_ZB_OUTPUT_CLUSTERS " "));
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
                   "value='relay:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_CONFIG_RELAY " &mdash; EP%u</button></form>",
                   device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                   device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0], ep.id, ep.id);
          sender->send(detail);
        }
        snprintf(detail, sizeof(detail),
                 "<form method='post' action='/zigbee'><button name='zbAction' "
                 "value='metering:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_METER_READ " &mdash; EP%u</button></form>",
                 device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                 device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0], ep.id, ep.id);
        sender->send(detail);
        }
        ZigbeeBridge::MeteringDiagnostic value = {};
        if (!ZigbeeBridge::getMeteringDiagnostic(device.ieee, ep.id, 0, &value)) continue;
        Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_ZCL_DIAGNOSTICS "</summary>"
            "<p>0x0B04: 0505 voltage, 0508 current, 050B signed power; 0600/0601 voltage, "
            "0602/0603 current, 0604/0605 power multiplier/divisor. "
            "0x0702: 0000 energy, 0300 unit, 0301 multiplier, 0302 divisor, 0303 formatting. "
            S_ZB_RAW_EXPLAIN
            S_ZB_RAW_STATUS "</p>"));
        for (uint8_t j = 0; ZigbeeBridge::getMeteringDiagnostic(device.ieee, ep.id, j, &value); ++j) {
          snprintf(detail, sizeof(detail),
                   "<p>EP%u / cluster 0x%04X / attribute 0x%04X / status 0x%02X / datatype 0x%02X / raw %llu (0x%llX)</p>",
                   ep.id, value.cluster, value.attribute, value.status, value.datatype,
                   static_cast<unsigned long long>(value.raw), static_cast<unsigned long long>(value.raw));
          sender->send(detail);
          snprintf(detail, sizeof(detail), "<p>" S_ZB_RAW_LENGTH, value.length);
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
                 "<form method='post' action='/zigbee'><button name='zbAction' value='retry:%02X%02X%02X%02X%02X%02X%02X%02X'>" S_ZB_INTERVIEW_RETRY "</button></form>",
                 device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                 device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0]);
        sender->send(detail);
      } else if (device.state == ZigbeeBridge::NetworkState::Saved) {
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_INTERVIEW_AFTER "</p>"));
      }
      if (!added) {
        snprintf(detail, sizeof(detail),
                 "<form method='post' action='/zigbee'><button style='background:#b71c1c;color:white' name='zbAction' value='forget:%02X%02X%02X%02X%02X%02X%02X%02X'>" S_ZB_FORGET "</button></form>",
                 device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                 device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0]);
        sender->send(detail);
      }
    }
  };
  Supla::sendPageTabs(sender, {
      {"network", PSTR(S_NETWORK)}, {"devices", PSTR(S_TAB_DEVICES)},
      {"channels", PSTR(S_ZB_SUPLA_CHANNELS)},
#ifdef SUPLA_ZIGBEE_GENERIC
      {"profiles", PSTR(S_TAB_PROFILES)},
#endif
  });
  Supla::sendFlash(sender, PSTR("<div class=\"box\" data-nx-page='network'>"));
  Supla::sendFlash(sender, PSTR("<h3>" S_ZB_NETWORK "</h3>"));
  if (!ZigbeeBridge::isReady()) {
    Supla::sendFlash(sender, PSTR("<p>" S_ZB_PAIR_HELP "</p>"));
  } else if (ZigbeeBridge::isPairingOpen()) {
    Supla::sendFlash(sender, PSTR("<p id='zbPairingWindow'>" S_ZB_PAIR_OPEN "</p>"));
  } else {
    Supla::sendFlash(sender, PSTR("<p id='zbPairingWindow'>" S_ZB_PAIR_CLOSED "</p>"));
  }

  char pairingStatus[320] = {};
  snprintf(pairingStatus, sizeof(pairingStatus),
           "<p id='zbPairingStatus' data-seconds='%u'><strong>" S_ZB_TIME_LEFT "<span id='zbPairingSeconds'>%u</span> s</strong><br>%s</p>",
           ZigbeeBridge::pairingSecondsRemaining(), ZigbeeBridge::pairingSecondsRemaining(),
           ZigbeeBridge::pairingDeviceDetected() ? S_ZB_PAIR_FOUND
               : ZigbeeBridge::isPairingOpen() ? S_ZB_PAIR_WAIT
                                             : S_ZB_PAIR_EMPTY);
  if (ZigbeeBridge::isReady()) sender->send(pairingStatus);
  if (ZigbeeBridge::isReady())
    Supla::sendFlash(sender, PSTR("<form id='zbPairingForm' method='post' action='/zigbee'>"
                                  "<button type='submit' name='zbAction' value='pair'>" S_ZB_PAIR "</button> "
                                  "<button type='submit' name='zbAction' value='unpair'>" S_ZB_STOP_PAIR "</button>"
                                  "</form>"));
  Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_PAIR_TROUBLE "</summary>"
                                "<p>" S_ZB_PAIR_TROUBLE_1
                                S_ZB_PAIR_TROUBLE_RESET
                                S_ZB_PAIR_TROUBLE_2
                                S_ZB_PAIR_TROUBLE_RETRY "</p>"
                                "</details></div>"));
  ZigbeeBridge::DiscoveredDevice discovered = {};
  bool hasDiscovered = ZigbeeBridge::getDiscoveredDevice(&discovered);
  bool keepButtonDevice = false;
#ifdef SUPLA_ZIGBEE_GENERIC
  if (hasDiscovered && discovered.addedToSupla && !discovered.recognized && !wizardStep) {
    for (uint8_t i = 0; i < 4; ++i) {
      ZigbeeBridge::LastCommand event = {};
      ZigbeeBridge::ButtonConfiguration saved = {};
      if (ZigbeeBridge::getButtonEvidenceAt(discovered.ieee, i, &event) &&
          !savedButtonConfiguration(discovered.ieee, event.endpoint, &saved)) {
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
  Supla::sendFlash(sender, PSTR("<div id='zbDiagnostics'>"));
  Supla::sendFlash(sender, hasDiscovered ? PSTR("<div class='box' data-nx-page='devices network'>")
                                        : PSTR("<div class='box' data-nx-page='devices'>"));
  Supla::sendFlash(sender, PSTR("<div data-nx-page='devices'><h3>" S_ZB_LAST_DEVICE "</h3>"
                                "<p>" S_ZB_DEVICE_DETAILS_INTRO "</p></div>"));
  if (hasDiscovered) {
    Supla::sendFlash(sender, PSTR("<h3 data-nx-page='network'>" S_TAB_DIAGNOSTICS "</h3>"));
    if (wizardStep && memcmp(wizardIeee, discovered.ieee, sizeof(wizardIeee)) != 0)
      discovered = wizardDevice;
#ifdef SUPLA_ZIGBEE_GENERIC
    const GenericSuggestions suggestions = genericSuggestions(discovered);
#endif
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
        snprintf(learningStatus, sizeof(learningStatus), S_ZB_LEARN_TIMEOUT);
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
          if (!command.endpoint || command.payloadLength != command.capturedLength ||
              command.capturedLength > sizeof(command.payload) ||
              (expectedEndpoint && expectedEndpoint != command.endpoint)) {
            snprintf(learningStatus, sizeof(learningStatus), S_ZB_LEARN_MISMATCH);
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
            const char *actions[] = {S_ZB_SINGLE_CLICK, S_ZB_DOUBLE_CLICK, S_ZB_HOLD};
            if (duplicateButton != 0xFF) {
              snprintf(learningStatus, sizeof(learningStatus),
                       S_ZB_LEARN_DUPLICATE,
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
              const uint8_t limit = learningButtonLimit(deviceInterview.activeEndpointCount, discovered);
              if (learningDiscovery && limit
#ifdef SUPLA_ZIGBEE_GENERIC
                  && !editingButton && !addingButton
#endif
              ) {
                nextButtonGesture(buttonConfigurations, limit, nextButton, learningEvent);
                if (learningEvent >= 3) nextButton = buttonCount;
              } else if (learningDiscovery && learningEvent != 0) {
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
             S_ZB_MANUFACTURER " %s<br>Model: %s</p>",
             discovered.recognized ? S_ZB_RECOGNIZED :
             (!discovered.manufacturer[0] || !discovered.model[0])
                 ? S_ZB_WAIT_INTERVIEW : S_ZB_UNKNOWN_DEVICE,
             discovered.ieee[7], discovered.ieee[6], discovered.ieee[5],
             discovered.ieee[4], discovered.ieee[3], discovered.ieee[2],
             discovered.ieee[1], discovered.ieee[0], discovered.endpoint,
             discovered.manufacturer[0] ? discovered.manufacturer : S_ZB_WAIT_RESPONSE,
             discovered.model[0] ? discovered.model : S_ZB_WAIT_RESPONSE);
    sender->send(row);
    if (discovered.hasBinary || discovered.hasKpop || discovered.hasTemperature ||
        discovered.hasHumidity || discovered.hasBattery) {
      Supla::sendFlash(sender, PSTR("<fieldset><legend><strong>" S_ZB_SOURCES_RECEIVED "</strong></legend>"));
      if (discovered.hasBinary)
        Supla::sendFlash(sender, discovered.binary ? PSTR("<div>" S_ZB_BINARY_ACTIVE "</div>")
                                                   : PSTR("<div>" S_ZB_BINARY_INACTIVE "</div>"));
      if (discovered.hasKpop) {
        snprintf(row, sizeof(row), "<div>" S_ZB_ADDITIONAL_MEASUREMENT " <strong>%.2f</strong></div>", discovered.kpop);
        sender->send(row);
      }
      if (discovered.hasTemperature) {
        snprintf(row, sizeof(row), "<div>" S_ZB_TEMP_LABEL " <strong>%.2f &deg;C</strong></div>", discovered.temperature);
        sender->send(row);
      }
      if (discovered.hasHumidity) {
        snprintf(row, sizeof(row), "<div>" S_ZB_HUM_LABEL " <strong>%.1f %%</strong></div>", discovered.humidity);
        sender->send(row);
      }
      if (discovered.hasBattery) {
        snprintf(row, sizeof(row), "<div>" S_ZB_BATTERY ": <strong>%u %%</strong></div>", discovered.batteryLevel);
        sender->send(row);
      }
      Supla::sendFlash(sender, PSTR("</fieldset>"));
    }
    bool hasSavedChannel = false;
    for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (!ZigbeeBridge::getDevice(i, &saved) ||
          memcmp(saved.ieee, discovered.ieee, 8) != 0) continue;
      if (!hasSavedChannel)
        Supla::sendFlash(sender, PSTR("<p><strong>" S_ZB_ALREADY_ADDED "</strong><br>"));
      snprintf(row, sizeof(row), S_ZB_NETWORK_CHANNEL " &mdash; %s, endpoint %u<br>",
               saved.channel, measurementName(saved.measurementType), saved.endpoint);
      sender->send(row);
      hasSavedChannel = true;
    }
    if (hasSavedChannel)
      Supla::sendFlash(sender, PSTR(S_ZB_REJOIN_CHANNEL "</p>"));
    Supla::sendFlash(sender, PSTR("<div data-nx-page='devices'>"));
    bool cancelInForm = false;
    if (!discovered.recognized || wizardStep) {
#ifdef SUPLA_ZIGBEE_GENERIC
      uint8_t buttonEndpoints[ZigbeeBridge::kMaxTuyaPresetButtons] = {};
      uint8_t endpointCount = 0;
      for (uint8_t i = 0; i < 4; ++i) {
        ZigbeeBridge::LastCommand command = {};
        if (ZigbeeBridge::getButtonEvidenceAt(discovered.ieee, i, &command))
          buttonEndpoints[endpointCount++] = command.endpoint;
      }
      for (uint8_t i = 0; i < ZigbeeBridge::deviceCount() &&
                          endpointCount < sizeof(buttonEndpoints); ++i) {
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
      const uint8_t presetButtons = tuyaButtonPresetCount(discovered.manufacturer, discovered.model);
      if (!wizardStep) sendButtonProfiles(sender, discovered);
      if (!wizardStep && presetButtons) {
        const bool conflict = tuyaPresetConflicts(discovered.ieee, presetButtons);
        char profileRow[300] = {};
        if (conflict)
          sender->send("<p>" S_ZB_PRESET_CONFLICT "</p>");
        snprintf(profileRow, sizeof(profileRow),
                 "<form method='post' action='/zigbee'><button name='zbAction' value='applyTuyaPreset:%02X%02X%02X%02X%02X%02X%02X%02X'%s>" S_ZB_APPLY_PRESET "</button></form>",
                 discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                 discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0],
                 conflict ? " disabled" : "");
        sender->send(profileRow);
      }
      const bool buttonDevice = endpointCount || editingButton || addingButton;
      const bool pendingButtons = !wizardStep &&
          measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
          memcmp(wizardIeee, discovered.ieee, sizeof(wizardIeee)) == 0 &&
          hasLearnedActions(buttonConfigurations, buttonCount);
      if (pendingButtons)
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='saveLearnedButtons'>" S_ZB_ADD_TO_SUPLA "</button></form>"));
      const bool useSharedButtonSetup = pendingButtons || presetButtons;
      const bool collapseButtonDiagnostics = !wizardStep && useSharedButtonSetup &&
                                             hasSavedChannel && endpointCount;
      if (collapseButtonDiagnostics)
        Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_ADVANCED "</summary><ul>"));
      else if (buttonDevice && !wizardStep && (!useSharedButtonSetup || hasSavedChannel))
        Supla::sendFlash(sender, PSTR("<h4>" S_ZB_OBSERVED_EVENTS "</h4>"));
      for (uint8_t i = 0; i < endpointCount && !wizardStep; ++i) {
        const uint8_t endpoint = buttonEndpoints[i];
        ZigbeeBridge::ButtonConfiguration saved = {};
        const bool added = savedButtonConfiguration(discovered.ieee, endpoint, &saved);
        if (useSharedButtonSetup && !added) continue;
        if (collapseButtonDiagnostics) {
          sendProfileButtonMapping(sender, endpoint, saved.signatures);
          continue;
        }
        char candidate[420] = {};
        snprintf(candidate, sizeof(candidate), "<p><strong>Endpoint %u</strong><br>%s<br>" S_ZB_CHANNEL_LABEL " %s</p>", endpoint,
                 added ? S_ZB_TRIGGER_CHANNEL : S_ZB_TRIGGER_CANDIDATE,
                 added ? S_ZB_TRIGGER_ADDED_SAVED : S_ZB_NOT_ADDED);
        sender->send(candidate);
        bool described = false;
        for (uint8_t j = 0; deviceInterview.hasDetails && j < deviceInterview.endpointCount; ++j)
          described |= deviceInterview.endpoints[j].id == endpoint && deviceInterview.endpoints[j].described;
        sender->send(described ? "<p>" S_ZB_DESCRIBED_ENDPOINT "</p>"
                               : "<p>" S_ZB_OBSERVED_ENDPOINT "</p>");
        sendButtonActions(sender, saved, saved);
        ZigbeeBridge::LastCommand command = {};
        if (ZigbeeBridge::getButtonEvidence(discovered.ieee, endpoint, &command)) {
          const char *assignment = S_ZB_UNASSIGNED_SHORT;
          const char *actionNames[] = {S_ZB_SINGLE, S_ZB_DOUBLE, S_ZB_HOLD};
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
          snprintf(candidate, sizeof(candidate), "<details><summary>" S_ZB_ADVANCED_PATTERN "</summary><p>%s%s<br>" S_ZB_FINGERPRINT " <code>%u/%04X/%02X/%u/%s</code></p></details>",
                   strcmp(assignment, S_ZB_UNASSIGNED_SHORT) == 0 ? "" : S_ZB_ASSIGNED_TO, assignment,
                   endpoint, command.cluster, command.command, command.capturedLength, payload);
          sender->send(candidate);
        }
        if (!added) {
          snprintf(candidate, sizeof(candidate), "<form method='post' action='/zigbee'><button name='zbAction' value='addbutton:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_ADD_TRIGGER " &mdash; EP%u</button></form>",
                   discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                   discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0],
                   endpoint, endpoint);
          sender->send(candidate);
        }
      }
      if (collapseButtonDiagnostics) Supla::sendFlash(sender, PSTR("</ul></details>"));
      if (!wizardStep) {
        uint8_t suggestedDivisor = 0;
        sendTuyaValuePatterns(sender, discovered, &suggestedDivisor, true);
        const auto proposals = tuyaProposals(discovered);
        uint8_t functions = proposals.temperature ? 1 : 0;
        if (proposals.temperature && proposals.percentCount) functions |= 2;
        char source[200] = {};
        if (discovered.valueCount || discovered.zclValueCount)
          Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_AVAILABLE_SOURCES "</summary>"));
        for (uint8_t i = 0; i < discovered.valueCount; ++i) {
          const auto &value = discovered.values[i];
          snprintf(source, sizeof(source), "<p>" S_ZB_RAW_TUYA_MATCH "</p>",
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
          Supla::sendFlash(sender, PSTR("<h4>" S_ZB_CHOOSE_FUNCTION "</h4><p>" S_ZB_CHOOSE_REVIEW "</p><form method='post' action='/zigbee'>"));
          if (functions & 1)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:1'>" S_TEMPERATURE "</button>"));
          if (functions & 2)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:3'>" S_HUMIDITY "</button>"));
          if ((functions & 3) == 3)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:2'>" S_TEMPERATURE " + " S_HUMIDITY "</button>"));
          if (functions & 4)
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='configure:4'>" S_FN_BINARY_SENSOR "</button>"));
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
#ifdef SUPLA_ZIGBEE_GENERIC
            if (presetButtons) continue;
#endif
            if (strcmp(discovered.model, "TS0044") == 0) continue;
            if (level && color) {
              snprintf(row, sizeof(row),
                       "<form method='post' action='/zigbee'><button name='zbAction' "
                       "value='light:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_ADD_LIGHT " &mdash; EP%u</button></form>",
                       discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                       discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0], endpoint.id, endpoint.id);
              sender->send(row);
              continue;
            }
            if (endpoint.deviceId != 0x0002 && endpoint.deviceId != 0x0009 &&
                endpoint.deviceId != 0x0051 && endpoint.deviceId != 0x010A &&
                endpoint.deviceId != 0x0110) continue;
            snprintf(row, sizeof(row),
                     "<form method='post' action='/zigbee'><button name='zbAction' "
                     "value='relay:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>"
                     S_ZB_ADD_RELAY " &mdash; EP%u</button></form>",
                     discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                     discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0],
                     endpoint.id, endpoint.id);
            sender->send(row);
          }
      }
      if (!wizardStep && discovered.manufacturer[0] && discovered.model[0])
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='configure'>" S_ZB_CONFIGURE "</button></form>"));
      if (wizardStep && memcmp(wizardIeee, discovered.ieee, 8) != 0)
        wizardStep = 0;
      if (!discovered.manufacturer[0] || !discovered.model[0]) {
#ifdef SUPLA_ZIGBEE_GENERIC
        if (buttonDevice)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_WAIT_ID "</p>"));
        else
#endif
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_WAIT_ID_WAKE "</p>"));
      } else if (wizardStep == 1) {
        Supla::sendFlash(sender, PSTR(
                                      "<h4>" S_ZB_STEP_FUNCTION "</h4>"
                                      "<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='type:1'>" S_TEMPERATURE "</button> "
                                      "<button name='zbAction' value='type:2'>" S_TEMPERATURE " + " S_HUMIDITY "</button> "
                                      "<button name='zbAction' value='type:3'>" S_HUMIDITY "</button> "
                                      "<button name='zbAction' value='type:4'>" S_FN_BINARY_SENSOR "</button> "
                                      "<button name='zbAction' value='type:5'>" S_ZB_BUTTON "</button> "
                                      "<button name='zbAction' value='type:6'>KPOP</button>"
                                      "<button name='zbAction' value='type:7'>" S_ZB_RELAY_SOCKET "</button>"
                                      "<button name='zbAction' value='type:9'>RGB + CCT</button>"
                                      "</form>"));
      } else if (wizardStep == 2) {
        Supla::sendFlash(sender, PSTR("<h4>" S_ZB_STEP_CONFIG "</h4>"));
        if (measurementType == ZigbeeBridge::MeasurementType::Lighting) {
          Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
            "<fieldset><legend><strong>RGB + CCT</strong></legend>"
            "<p><strong>" S_ZB_SOURCE_HEADING " " S_ZB_LIGHT_STANDARD "</p>"
            "<p>" S_ZB_LIGHT_SAME_CHANNEL "</p>"
            "<p>" S_ZB_LIGHT_RANGE "</p></fieldset>"
            "<button name='zbAction' value='save'>" S_ZB_SAVE_ADD "</button>"
            "<button name='zbAction' value='cancel'>" S_ZB_CANCEL "</button></form>"));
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
                                        "<fieldset><legend><strong>" S_ZB_RELAY_SOCKET "</strong></legend>"
                                        "<p><strong>" S_ZB_SOURCE_HEADING " Standard ZCL On/Off (0x0006 / 0x0000)</p>"
                                        "<p>" S_ZB_ACTUAL_STATE "</p></fieldset>"));
          if (meterSaved)
            Supla::sendFlash(sender, PSTR("<input type='hidden' name='zbRelayMeter' value='0'><p>" S_ZB_METER_ALREADY "</p>"));
          else if (metering) {
            if (relayMeterPreset == ZigbeeBridge::RelayMeterPreset::Conflict)
              Supla::sendFlash(sender, PSTR("<p>" S_ZB_RELAY_PRESET_CONFLICT "</p>"));
            else if (relayMeterPreset != ZigbeeBridge::RelayMeterPreset::Default)
              Supla::sendFlash(sender, PSTR("<p>" S_ZB_RELAY_PRESET_MATCH "</p>"));
            Supla::sendFlash(sender, PSTR("<details open><summary>" S_ZB_ADDITIONAL_CHANNEL "</summary>"
                     "<fieldset><legend><strong>" S_ZB_METER "</strong></legend>"
                     "<label style='display:block'" S_ZB_CHANNEL_BARE " style='display:block;width:100%;margin:6px 0' name='zbRelayMeter'>"));
            snprintf(row, sizeof(row),
                     "<option value='0'%s>" S_ZB_NONE "</option><option value='1'%s>" S_ZB_METER "</option></select></label>",
                     relayMeter ? "" : " selected", relayMeter ? " selected" : "");
            sender->send(row);
            Supla::sendFlash(sender, PSTR("<p><strong>" S_ZB_SOURCE_HEADING " Standard ZCL 0x0B04 / 0x0702</p>"
                                          "<p>" S_ZB_METER_VALUES "</p></fieldset></details>"));
          } else
            Supla::sendFlash(sender, PSTR("<input type='hidden' name='zbRelayMeter' value='0'>"));
          Supla::sendFlash(sender, PSTR("<button name='zbAction' value='save'>" S_ZB_SAVE_ADD "</button>"
                                        "<button name='zbAction' value='cancel'>" S_ZB_CANCEL "</button></form>"));
          cancelInForm = true;
        } else
        if (measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
          Supla::sendFlash(sender, PSTR("<fieldset><legend><strong>" S_ZB_LEARN_ACTIONS "</strong></legend>"));
#ifdef SUPLA_ZIGBEE_GENERIC
          if (editingButton || addingButton) {
            ZigbeeBridge::ButtonConfiguration saved = {};
            savedButtonConfiguration(wizardIeee, wizardDevice.endpoint, &saved);
            bool changed = addingButton;
            for (uint8_t action = 0; action < 3; ++action)
              changed |= !sameSignature(buttonConfigurations[0].signatures[action], saved.signatures[action]);
            char status[160] = {};
            snprintf(status, sizeof(status), "<p><strong>Endpoint %u &mdash; %s</strong><br>%s</p>",
                     wizardDevice.endpoint, addingButton ? S_ZB_PENDING_SAVE : S_ZB_TRIGGER_ADDED,
                     changed ? S_ZB_UNSAVED : S_ZB_SAVED);
            sender->send(status);
            sendButtonActions(sender, buttonConfigurations[0], saved);
            if (learningButton >= buttonCount || learningEvent >= 3)
              Supla::sendFlash(sender, PSTR("<p>" S_ZB_CHOOSE_LEARN "</p><form method='post' action='/zigbee'>"
                  "<button name='zbAction' value='learnaction:0:0'>" S_ZB_SINGLE "</button> "
                  "<button name='zbAction' value='learnaction:0:1'>" S_ZB_DOUBLE "</button> "
                  "<button name='zbAction' value='learnaction:0:2'>" S_ZB_HOLD "</button></form>"));
          }
#endif
#ifdef SUPLA_ZIGBEE_GENERIC
          const char *actions[] = {S_ZB_SINGLE, S_ZB_DOUBLE, S_ZB_HOLD};
#else
          const char *actions[] = {S_ZB_SINGLE_CLICK, S_ZB_DOUBLE_CLICK, S_ZB_HOLD};
#endif
#ifdef SUPLA_ZIGBEE_GENERIC
          const char *mappingActions[] = {S_ZB_SINGLE, S_ZB_DOUBLE, S_ZB_HOLD};
#endif
          const bool learning = learningButton < buttonCount && learningEvent < 3;
          if (learning) {
#ifdef SUPLA_ZIGBEE_GENERIC
            if (genericLearning) {
              Supla::sendFlash(sender, PSTR("<div id='zbLearningCandidates'>"));
              char line[420] = {};
              const bool oneEndpoint = editingButton || addingButton;
              snprintf(line, sizeof(line), "<p><strong>%s %u &mdash; %s</strong></p>",
                       oneEndpoint ? "Endpoint" : S_ZB_BUTTON,
                       oneEndpoint ? wizardDevice.endpoint : learningButton + 1,
                       actions[learningEvent]);
              sender->send(line);
              bool received = false;
              for (uint8_t i = 0; i < ZigbeeBridge::kObservedEvents; ++i) {
                ZigbeeBridge::ObservedEvent candidate = {};
                if (!ZigbeeBridge::getObservedEvent(wizardIeee, i, &candidate)) continue;
                received = true;
                const auto &command = candidate.fingerprint;
                char payload[49] = {};
                for (uint8_t j = 0; j < command.capturedLength; ++j)
                  snprintf(payload + j * 2, 3, "%02X", command.payload[j]);
                snprintf(line, sizeof(line), "<p><strong>&#10003; " S_ZB_COMMAND_RECEIVED " &mdash; EP%u</strong><br>" S_ZB_FINGERPRINT " <code>%u/%04X/%02X/%u/%s</code></p>",
                         command.endpoint,
                         command.endpoint, command.cluster, command.command,
                         command.capturedLength, payload);
                sender->send(line);
                for (uint8_t button = 0; button < buttonCount; ++button) {
                  for (uint8_t action = 0; action < 3; ++action) {
                    const auto &signature = buttonConfigurations[button].signatures[action];
                    if (!signature.enabled || signature.endpoint != command.endpoint ||
                        signature.cluster != command.cluster || signature.command != command.command ||
                        signature.length != command.capturedLength ||
                        memcmp(signature.payload, command.payload, signature.length) != 0) continue;
                    snprintf(line, sizeof(line), "<p>" S_ZB_ASSIGNED_TO "%s &mdash; %s %u</p>",
                             mappingActions[action], oneEndpoint ? "Endpoint" : S_ZB_BUTTON,
                             oneEndpoint ? signature.endpoint : button + 1);
                    sender->send(line);
                  }
                }
                snprintf(line, sizeof(line), "<form method='post' action='/zigbee'><button name='zbAction' value='confirmcandidate:%lu'>" S_ZB_CONFIRM_AS "</button></form>",
                         static_cast<unsigned long>(command.serial), actions[learningEvent]);
                sender->send(line);
              }
              if (!received) {
                snprintf(line, sizeof(line), "<p>" S_ZB_WAIT_PRESS "</p>", actions[learningEvent]);
                sender->send(line);
              }
              Supla::sendFlash(sender, PSTR("</div>"));
            } else
#endif
            {
              char heading[120] = {};
              snprintf(heading, sizeof(heading), "<h4>" S_ZB_LEARN_ACTIONS " &mdash; %s</h4>",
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
                         button == learningButton ? S_ZB_WAITING_COLON :
                         configured ? "&#10003;" : "&#9675;", button + 1);
#ifdef SUPLA_ZIGBEE_GENERIC
                const auto &signature = buttonConfigurations[button].signatures[learningEvent];
                if (signature.enabled) {
                  char payload[49] = {};
                  for (uint8_t j = 0; j < signature.length && j < sizeof(signature.payload); ++j)
                    snprintf(payload + j * 2, 3, "%02X", signature.payload[j]);
                  snprintf(row, sizeof(row), "<p>&#10003; Button %u &mdash; " S_ZB_FINGERPRINT " <code>%u/%04X/%02X/%u/%s</code></p>",
                           button + 1, signature.endpoint, signature.cluster,
                           signature.command, signature.length, payload);
                }
#endif
                sender->send(row);
              }
              char instruction[280] = {};
              snprintf(instruction, sizeof(instruction),
                       "<p><strong>" S_ZB_PERFORM_PRESS "</strong></p>",
                       actions[learningEvent], learningButton + 1);
#ifdef SUPLA_ZIGBEE_GENERIC
              if (!editingButton && !addingButton)
#endif
              sender->send(instruction);
            }
            if (learningStatus[0]) {
              char status[220] = {};
              snprintf(status, sizeof(status), "<p>%s</p>", learningStatus);
              sender->send(status);
            }
#ifdef SUPLA_ZIGBEE_GENERIC
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                          "<button name='zbAction' value='stoplearning'>" S_ZB_STOP_LEARNING "</button></form>"));
#else
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                          "<button name='zbAction' value='finishbutton'>" S_ZB_FINISH "</button> "
                                          "<button name='zbAction' value='stoplearning'>" S_ZB_STOP_LEARNING "</button></form>"));
#endif
          } else {
#ifdef SUPLA_ZIGBEE_GENERIC
            if (!editingButton && !addingButton) {
#endif
            Supla::sendFlash(sender, PSTR("<p>" S_ZB_BUTTON_PER_CHANNEL "</p>"));
            for (uint8_t button = 0; button < buttonCount; ++button) {
              char row[240] = {};
              snprintf(row, sizeof(row), "<p><strong>" S_ZB_BTN_LEARNED_MASK "</p>",
                       button + 1,
                       buttonConfigurations[button].signatures[0].enabled ? "&#10003;" : "-",
                       buttonConfigurations[button].signatures[1].enabled ? "&#10003;" : "-",
                       buttonConfigurations[button].signatures[2].enabled ? "&#10003;" : "-");
              sender->send(row);
            }
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                          "<button name='zbAction' value='learnbuttons'>" S_ZB_LEARN_BUTTONS "</button></form>"
                                          "<details><summary>" S_ZB_RAW_DATA "</summary>"));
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
            Supla::sendFlash(sender, PSTR("</details><form method='post' action='/zigbee'>"));
            if (hasLearnedActions(buttonConfigurations, buttonCount))
              Supla::sendFlash(sender, PSTR("<button name='zbAction' value='save'>" S_ZB_SAVE_ADD "</button>"));
            Supla::sendFlash(sender, PSTR("<button name='zbAction' value='cancel'>" S_ZB_CANCEL "</button></form>"));
            cancelInForm = true;
#ifdef SUPLA_ZIGBEE_GENERIC
            }
#endif
          }
#ifdef SUPLA_ZIGBEE_GENERIC
          if (editingButton || addingButton) {
            Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                "<button name='zbAction' value='save'>" S_ZB_SAVE_ADD "</button> "
                "<button name='zbAction' value='cancel'>" S_ZB_CANCEL "</button></form>"));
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
          Supla::sendFlash(sender, PSTR("<p><strong>" S_ZB_TEMP_SUGGEST "</strong> &mdash; " S_ZB_TEMP_PREVIEW " "
                                        S_ZB_PROFILE_ONLY_SAVE "</p>"));
        const uint8_t suggestedHumidity = suggestions.confirmed & ZigbeeCapabilities::Humidity
                                              ? 0 : suggestions.humidity
                                                        ? suggestions.humidity : tuyaProposals(discovered).humidity;
        if (!knownMapping && suggestedHumidity &&
            (measurementType == ZigbeeBridge::MeasurementType::Humidity ||
             measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity))
          Supla::sendFlash(sender, PSTR("<p><strong>" S_ZB_HUMI_SUGGEST "</strong> &mdash; " S_ZB_HUMI_PREVIEW " "
                                        S_ZB_BATTERY_ALTERNATIVE " " S_ZB_PROFILE_ONLY_SAVE "</p>"));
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
          Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_ADDITIONAL_CHANNEL "</summary>"));
        if (measurementType == ZigbeeBridge::MeasurementType::VirtualBinary) {
          sender->send("<label hidden><input id='zbManualTamper' type='checkbox' name='zbAddTamper' value='1' disabled");
          if (discovered.hasExternalTamper || discovered.profileAddsTamper)
            sender->send(" checked");
          sender->send("> " S_ZB_ADD_TAMPER_CHANNEL "<br><small>" S_ZB_TAMPER " (");
          if (discovered.hasExternalTamper)
            sender->send(discovered.externalTamper ? "ZCL FC11/2000): <strong>" S_ZB_ACTIVE "</strong>"
                                                  : "ZCL FC11/2000): <strong>" S_ZB_INACTIVE "</strong>");
          else
            sender->send("IAS Zone): <strong id='zbIasTamperValue'></strong>");
          sender->send("</small></label>");
        }
        sendSource(sender, KpopSource, discovered,
                   knownMapping ? knownMapping->kpop.dp : 0,
                   knownMapping ? knownMapping->kpop.divisor : 1,
                   knownMapping && knownMapping->kpop.dp ? 1 : 0);
        if (measurementType != ZigbeeBridge::MeasurementType::Kpop)
          Supla::sendFlash(sender, PSTR("</details>"));
        Supla::sendFlash(sender, PSTR("<fieldset><legend><strong>" S_ZB_BATTERY "</strong></legend>"
                                      "<label style='display:block" S_ZB_SOURCES_LABEL
                                      "<select style='display:block;width:100%;margin:6px 0' name='batteryDp' id='batteryDp' onchange='zbBatteryPreview()'>"
                                      "<option value='0'>" S_ZB_NONE "</option>"));
        for (uint8_t i = 0; i < discovered.valueCount; ++i) {
          const auto &value = discovered.values[i];
          if (value.datatype != 0x02 || value.value < 0 || value.value > 100)
            continue;
          char option[90] = {};
          snprintf(option, sizeof(option),
                   "<option value='%u' data-raw='%ld'%s>DP %u" S_ZB_RAW_LABEL "</option>",
                   value.dp, static_cast<long>(value.value),
                   (knownMapping ? value.dp == knownMapping->batteryDp
                                 : suggestedBattery &&
                                       suggestedBattery != suggestedMeasurement &&
                                       value.dp == suggestedBattery)
                       ? " selected" : "",
                   value.dp, static_cast<long>(value.value));
          sender->send(option);
        }
        Supla::sendFlash(sender, PSTR("</select></label><p>" S_ZB_PREVIEW " "
                                      "<strong id='batteryPreview'>" S_ZB_SELECT_SOURCE "</strong></p></fieldset>"));
        cancelInForm = true;
        Supla::sendFlash(sender, PSTR("<button type='submit' name='zbAction' value='save'>" S_ZB_SAVE_ADD "</button>"
                                      "<button type='submit' name='zbAction' value='cancel'>" S_ZB_CANCEL "</button></form>"
                                      "<script>function zbSourcePreview(i){"
                                      "var s=document.getElementById('source'+i),p=document.getElementById('preview'+i);"
                                      "if(!s||!p)return;var source=s.value,f=document.getElementById('format'+i);"
                                      "var raw=Number(s.options[s.selectedIndex].getAttribute('data-raw'));"
                                      "if(i===3){var t=document.getElementById('zbManualTamper');"
                                      "if(t){t.disabled=t.parentElement.hidden=source!=='Z05000002';"
                                      "t.checked=!t.disabled&&(t.defaultChecked||(raw&4)!==0);"
                                      "if(t.checked)t.closest('details').open=true;}}"
                                      "if(i===2){var e=document.getElementById('kpopExtras');"
                                      "if(e)e.style.display=source==='N'?'none':'';}"
                                      "if(f)f.style.display=source.charAt(0)==='Z'&&(i!==2||source==='Z04000000')?'none':'';"
                                      "if(source==='N'){p.textContent='" S_ZB_SELECT_SOURCE "';return;}"
                                      "if(i===3&&source==='Z05000002'){var t=document.getElementById('zbIasTamperValue');"
                                      "if(t)t.textContent=(raw&4)?'" S_ZB_ACTIVE "':'" S_ZB_INACTIVE "';}"
                                      "if(i===3){p.textContent=raw+' -> '+"
                                      "(source.charAt(0)==='Z'?(raw&1?'" S_ZB_ACTIVE "':'" S_ZB_INACTIVE "'):"
                                      "(raw===0?'" S_ZB_ACTIVE "':'" S_ZB_INACTIVE "'));return;}"
                                      "var d=document.getElementById('div'+i),scale=Number(d.value),v=raw/scale;"
                                      "if(source==='Z04000000'){v=raw===0?0:Math.pow(10,(raw-1)/10000);"
                                      "document.getElementById('kpopUnit').value='1';}"
                                      "else if(source.charAt(0)==='Z'&&i!==2)v=raw/100;"
                                      "p.textContent=raw+' -> '+v.toFixed(source.charAt(0)==='Z'&&i!==2?2:"
                                      "scale===1?0:scale===10?1:2)+(i===0?' '+String.fromCharCode(176)+'C':"
                                      "i===1?' %':i===2?document.getElementById('kpopUnit').value"
                                      "==='0'?'':' '+document.getElementById('kpopUnit').selectedOptions[0].textContent:'');"
                                      "}function zbBatteryPreview(){"
                                      "var s=document.getElementById('batteryDp'),p=document.getElementById('batteryPreview');"
                                      "if(!s||!p)return;"
                                      "p.textContent=s.value==='0'?'" S_ZB_SELECT_SOURCE "':"
                                      "s.options[s.selectedIndex].getAttribute('data-raw')+' %';"
                                      "}for(var i=0;i<4;i++)zbSourcePreview(i);zbBatteryPreview();</script>"));
        }
      }
      if (wizardStep && !cancelInForm)
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='cancel'>" S_ZB_CANCEL "</button></form>"));
    } else {
      if (discovered.addedToSupla) {
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_DEVICE_ADDED "</p>"));
      } else {
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_ADD_RECOGNIZED "</p>"));
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"));
        char action[150] = {};
        snprintf(action, sizeof(action),
                 "<button name='zbAction' value='add:%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>" S_ZB_ADD_TO_SUPLA "</button></form>",
                 discovered.ieee[7], discovered.ieee[6], discovered.ieee[5], discovered.ieee[4],
                 discovered.ieee[3], discovered.ieee[2], discovered.ieee[1], discovered.ieee[0],
                 discovered.endpoint);
        sender->send(action);
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'><button name='zbAction' value='configure'>" S_ZB_CONFIGURE "</button></form>"));
      }
      if (discovered.invalidBattery)
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_BATTERY_INVALID "</p>"));
    }
    Supla::sendFlash(sender, PSTR("</div><div data-nx-page='network'>"));
#ifdef SUPLA_ZIGBEE_GENERIC
    const uint8_t sourceCapabilities[] = {ZigbeeCapabilities::Temperature,
                                          ZigbeeCapabilities::Humidity,
                                          ZigbeeCapabilities::Battery};
    const uint16_t sourceClusters[] = {0x0402, 0x0405, 0x0001};
    if (suggestions.declared & (ZigbeeCapabilities::Temperature |
                                ZigbeeCapabilities::Humidity | ZigbeeCapabilities::Battery)) {
      Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_ZCL_DETAILS "</summary>"));
      for (uint8_t i = 0; i < 3; ++i) {
        if (!(suggestions.declared & sourceCapabilities[i])) continue;
        snprintf(row, sizeof(row), "<p>" S_ZB_DECLARED_CLUSTER "</p>",
                 discovered.endpoint, sourceClusters[i],
                 suggestions.confirmed & sourceCapabilities[i] ? "STANDARD_ZCL" : "UNKNOWN");
        sender->send(row);
      }
      Supla::sendFlash(sender, PSTR("</details>"));
    }
#endif
    Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_RAW_DATA "</summary>"));
    if (hasTuya) {
      Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_RAW_TUYA "</summary>"));
      if (!discovered.valueCount)
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_WAIT_VALUES "</p>"));
      for (uint8_t i = 0; i < discovered.valueCount; ++i) {
        char value[100] = {};
        snprintf(value, sizeof(value), "<p>" S_ZB_RAW_EP "</p>",
                 discovered.endpoint, discovered.values[i].dp,
                 discovered.values[i].datatype,
                 static_cast<long>(discovered.values[i].value));
        sender->send(value);
      }
      Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_LAST_TUYA "</summary>"));
      const auto &diagnostic = discovered.tuyaDiagnostic;
      if (diagnostic.result) {
        char line[240] = {};
        const uint8_t headerSize = diagnostic.capturedLength &&
                                          (diagnostic.frame[0] & 0x04) ? 5 : 3;
        snprintf(line, sizeof(line),
                 "<p>" S_ZB_TUYA_FRAME_HEADER "</p>",
                 diagnostic.sourceEndpoint, diagnostic.destinationEndpoint,
                 diagnostic.length, diagnostic.decodedCount, diagnostic.result);
        sender->send(line);
        if (diagnostic.sourceEndpoint != discovered.endpoint) {
          snprintf(line, sizeof(line),
                   "<p>" S_ZB_TUYA_FRAME_FILTER "</p>",
                   discovered.endpoint);
          sender->send(line);
        }
        if (diagnostic.capturedLength >= headerSize) {
          snprintf(line, sizeof(line), "<p>" S_ZB_ZCL_COMMAND " 0x%02X</p>",
                   diagnostic.frame[headerSize - 1]);
          sender->send(line);
        } else {
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_ZCL_COMMAND " " S_ZB_COMMAND_MISSING "</p>"));
        }
        const uint16_t payloadOffset = diagnostic.length >= headerSize ? headerSize : 0;
        snprintf(line, sizeof(line), "<p>%s length: %u bytes; HEX: <code>",
                 payloadOffset ? S_ZB_PAYLOAD : S_ZB_ZCL_INCOMPLETE,
                 diagnostic.length - payloadOffset);
        sender->send(line);
        for (uint16_t i = payloadOffset; i < diagnostic.capturedLength; ++i) {
          snprintf(line, sizeof(line), "%02X ", diagnostic.frame[i]);
          sender->send(line);
        }
        Supla::sendFlash(sender, PSTR("</code></p>"));
        if (diagnostic.capturedLength != diagnostic.length)
          Supla::sendFlash(sender, PSTR("<p>" S_ZB_RAW_TRUNCATED "</p>"));
      } else {
        Supla::sendFlash(sender, PSTR("<p>" S_ZB_NO_EF00 "</p>"));
      }
      Supla::sendFlash(sender, PSTR("</details></details>"));
    }
    ZigbeeBridge::LastCommand command = {};
    if (ZigbeeBridge::getDeviceLastCommand(discovered.ieee, &command)) {
      Supla::sendFlash(sender, PSTR("<h4>" S_ZB_LAST_COMMAND "</h4>"));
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
               "<p>" S_ZB_DATA_LENGTH "</p>", command.payloadLength,
               command.payloadLength > command.capturedLength ? ", first 24 B shown" : "",
               command.capturedLength ? payload : "empty");
      sender->send(row);
    }
    Supla::sendFlash(sender, PSTR("</details>"));
    if (ZigbeeBridge::getLastCommand(&command)) {
      char networkCommand[240] = {};
      snprintf(networkCommand, sizeof(networkCommand), "<details><summary>" S_ZB_NET_LAST_CMD "</summary><p>IEEE: %02X%02X%02X%02X%02X%02X%02X%02X; EP %u; cluster 0x%04X; command 0x%02X</p></details>",
               command.ieee[7], command.ieee[6], command.ieee[5], command.ieee[4],
               command.ieee[3], command.ieee[2], command.ieee[1], command.ieee[0],
               command.endpoint, command.cluster, command.command);
      sender->send(networkCommand);
    }
    for (uint8_t i = 0; i < ZigbeeBridge::networkDeviceCount(); ++i) {
      ZigbeeBridge::NetworkDevice network = {};
      if (ZigbeeBridge::getNetworkDevice(i, &network) &&
          memcmp(network.ieee, discovered.ieee, sizeof(discovered.ieee)) == 0) {
        Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_NETWORK_INTERVIEW "</summary>"));
        sendNetworkDetails(network, discovered.addedToSupla,
                           discovered.endpoint);
        Supla::sendFlash(sender, PSTR("</details>"));
        break;
      }
    }
    Supla::sendFlash(sender, PSTR("</div>"));
  } else {
    Supla::sendFlash(sender, PSTR("<p>" S_ZB_NO_NEW_DEVICE "</p>"));
  }
  Supla::sendFlash(sender, PSTR("</div></div>"));
#ifdef SUPLA_ZIGBEE_GENERIC
  Supla::sendFlash(sender, PSTR("<button data-nx-page='network' type='button' onclick='zbCopyDiagnostics(this)'>" S_ZB_COPY_DIAGNOSTICS "</button>"
                                "<script>function zbCopyDiagnostics(button,root){"
                                "root=root||document.getElementById('zbDiagnostics');var buttons=[];root.querySelectorAll('button').forEach(function(b){"
                                "if(b.getClientRects().length&&getComputedStyle(b).visibility!=='hidden')buttons.push(b.textContent.trim());});"
                                "var copy=root.cloneNode(true);"
                                "var fields=[];root.querySelectorAll('select[name],input[name]').forEach(function(e){"
                                "if(!/^(source[0-3]|tempDiv|humiDiv|batteryDp|kpopDiv|kpopUnit|binaryFunction)$/.test(e.name))return;"
                                "var label=e.tagName==='SELECT'&&e.selectedIndex>=0?e.options[e.selectedIndex].textContent.trim():e.value;"
                                "fields.push(e.name+': '+label+' (value='+e.value+')');});"
                                "if(fields.length){var heading=document.createElement('h3');heading.textContent='" S_ZB_FORM_UNSAVED "';copy.appendChild(heading);"
                                "fields.forEach(function(value){var line=document.createElement('p');line.textContent=value;copy.appendChild(line);});}"
                                "if(root.id==='zbDiagnostics'){var saved=document.createElement('h3');saved.textContent='" S_ZB_SAVED_CHANNELS "';copy.appendChild(saved);document.querySelectorAll('.zigbee-channel').forEach(function(c){copy.appendChild(c.cloneNode(true));});}"
                                "copy.removeAttribute('id');"
                                "copy.querySelectorAll('[data-nx-page]').forEach(function(e){e.hidden=false;});"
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
                                "text+='\\n\\n[ " S_ZB_DISPLAYED_BUTTONS " ]\\n\\n'+(buttons.length?'- '+buttons.join('\\n- '):'" S_ZB_NONE "');"
                                "function done(){button.textContent='" S_ZB_COPIED "';}"
                                "function fallback(){var area=document.createElement('textarea');"
                                "area.value=text;area.style.cssText='position:fixed;left:-10000px;top:0';"
                                "document.body.appendChild(area);area.focus();area.select();"
                                "try{if(document.execCommand('copy'))done();"
                                "else button.textContent='" S_ZB_COPY_FAILED "';}"
                                "catch(e){button.textContent='" S_ZB_COPY_FAILED "';}area.remove();button.focus();}"
                                "if(navigator.clipboard&&window.isSecureContext)"
                                "navigator.clipboard.writeText(text).then(done,fallback);else fallback();"
                                "}</script>"));
#endif
  if (ZigbeeBridge::isReady())
    Supla::sendFlash(sender, PSTR(
        "<p id='zbRefreshStatus' data-nx-page='network devices'>" S_ZB_REFRESH_WAIT "</p><script>(function(){\n"
        "var stopped=false,timer,ticker,controller,posting=false;\n"
        "var context=document.getElementById('zbViewContext');\n"
        "var step=context?context.getAttribute('data-step'):'0';\n"
        "var learn=context?context.getAttribute('data-learn'):'';\n"
        "var ieee=context?context.getAttribute('data-ieee'):'';\n"
        "var deadline=Date.now(),status=document.getElementById('zbPairingStatus');\n"
        "if(status)deadline+=Number(status.getAttribute('data-seconds'))*1000;\n"
        "function stop(){stopped=true;clearTimeout(timer);clearInterval(ticker);if(controller)controller.abort();}\n"
        "var scrollKey='zigbeeScrollY';\n"
        "window.addEventListener('load',function(){\n"
        "try{var y=sessionStorage.getItem(scrollKey);sessionStorage.removeItem(scrollKey);"
        "if(y!==null)window.scrollTo({top:Number(y),behavior:'instant'});}catch(e){}\n"
        "});\n"
        "window.addEventListener('pagehide',function(){\n"
        "try{sessionStorage.setItem(scrollKey,String(window.scrollY));}catch(e){}stop();\n"
        "});\n"
        "document.addEventListener('submit',function(e){if(e.target.id!=='zbPairingForm')stop();});\n"
        "ticker=setInterval(function(){var e=document.getElementById('zbPairingSeconds');if(e)e.textContent=Math.max(0,Math.ceil((deadline-Date.now())/1000));},1000);\n"
        "function swap(current,next,sameDevice){\n"
        "if(current.contains(document.activeElement)||current.querySelector('[data-dirty]'))return false;\n"
        "nxSyncPanels(next,document.getElementById('nx-tabs').dataset.active);\n"
        "function key(d,i){var s=d.querySelector('summary'),c=d.querySelector('code');return (s?s.textContent:'')+'/'+(c?c.textContent:i);}\n"
        "var open=[];if(sameDevice)current.querySelectorAll('details').forEach(function(d,i){if(d.open)open.push(key(d,i));});\n"
        "if(current.innerHTML===next.innerHTML)return true;\n"
        "var y=window.scrollY;\n"
        "current.innerHTML=next.innerHTML;\n"
        "current.querySelectorAll('details').forEach(function(d,i){if(open.indexOf(key(d,i))>=0)d.open=true;});\n"
        "window.scrollTo({top:y,behavior:'instant'});return true;\n"
        "}\n"
        "var pairing=document.getElementById('zbPairingForm');"
        "if(pairing)pairing.addEventListener('submit',function(e){"
        "if(!e.submitter)return;e.preventDefault();if(posting)return;posting=true;"
        "clearTimeout(timer);if(controller)controller.abort();"
        "var body=new URLSearchParams(new FormData(pairing));body.set('zbAction',e.submitter.value);"
        "fetch(pairing.action,{method:'POST',body:body}).then(function(r){"
        "if(!r.ok)throw Error('pairing');"
        "}).catch(function(){document.getElementById('zbPairingWindow').textContent='" S_ZB_PAIR_REQUEST_FAILED "';})"
        ".then(function(){posting=false;clearTimeout(timer);poll();});});\n"
        "function poll(){\n"
        "if(stopped||posting)return;\n"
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
        "var error=document.getElementById('zbRefreshStatus');error.hidden=false;error.textContent='" S_ZB_REFRESH_STATUS "'+new Date().toLocaleTimeString()+'" S_ZB_LOCALE_EVERY_3 "';\n"
        "}).catch(function(){if(!stopped){var error=document.getElementById('zbRefreshStatus');error.hidden=false;error.textContent='" S_ZB_REFRESH_FAILED "';}}).then(function(){clearTimeout(timeout);controller=null;if(!stopped&&!posting)timer=setTimeout(poll,3000);});\n"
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
      Supla::sendFlash(sender, PSTR("<div class=\"box\" data-nx-page='devices'><details><summary>" S_ZB_UNADDED_DEVICES "</summary>"));
    hasUnassigned = true;
    sendNetworkDetails(network, false, 0);
  }
  if (hasUnassigned) Supla::sendFlash(sender, PSTR("</details></div>"));
  Supla::sendFlash(sender, PSTR("<div class='box' data-nx-page='channels'><h3>" S_ZB_SUPLA_CHANNELS "</h3>"));
  if (!ZigbeeBridge::deviceCount()) {
    Supla::sendFlash(sender, PSTR("<p>" S_ZB_NO_CHANNELS "</p>"));
  }

  Supla::sendFlash(sender, PSTR(
      "<script>async function zbRefreshReading(button){"
      "if(button.disabled)return;button.disabled=true;"
      "var device=button.closest('.zigbee-device'),status=device.querySelector('.zigbee-refresh-status');"
      "status.textContent='" S_ZB_REFRESH_WAIT "';"
      "try{var response=await fetch('/zigbee',{cache:'no-store',signal:AbortSignal.timeout(5000)});"
      "if(!response.ok)throw Error();"
      "var page=new DOMParser().parseFromString(await response.text(),'text/html');"
      "var updated=page.getElementById(device.id);if(!updated)throw Error();"
      "var readings=new Map(Array.from(updated.querySelectorAll('[data-saved-reading]')).map(function(value){"
      "return [value.id,value];}));"
      "device.querySelectorAll('[data-saved-reading]').forEach(function(value){"
      "var fresh=readings.get(value.id);if(fresh){value.textContent=fresh.textContent;value.hidden=fresh.hidden;}});"
      "status.textContent='" S_ZB_READING_REFRESHED "';"
      "}catch(error){status.textContent='" S_ZB_READING_REFRESH_ERROR "';}"
      "finally{button.disabled=false;}"
      "}</script>"));
  Supla::sendFlash(sender, PSTR("<style>#zbDiagnostics fieldset,.zigbee-device,.zigbee-form-section{min-width:0;border:1px solid #ccc;border-radius:8px;padding:12px}"
                                "#zbDiagnostics fieldset{margin:12px 0}"
                                ".zigbee-device{margin-top:12px}"
                                ".zigbee-device>summary{cursor:pointer;overflow-wrap:anywhere}"
                                ".zigbee-device>summary>.zigbee-ieee{display:block;font-size:.9em;margin:4px 0 0 16px}"
                                ".zigbee-channel{padding:10px 0}"
                                ".zigbee-channel+.zigbee-channel{border-top:1px solid #ddd}"
                                ".zigbee-channel:has(+details){padding-bottom:0}"
                                ".zigbee-channel>details+details,.zigbee-channel+details{margin-top:4px}"
                                ".zigbee-channel-head{display:flex;align-items:center;justify-content:space-between;gap:8px}"
                                ".zigbee-channel form{display:inline;margin:0;flex:0 0 auto}"
                                ".zigbee-device button.zigbee-remove,.zigbee-channel button.zigbee-remove{display:inline-flex;align-items:center;justify-content:center;"
                                "width:28px!important;min-width:28px!important;height:28px;padding:0!important;margin:0;line-height:1}"
                                ".zigbee-channel-reading{margin:4px 0}"
                                ".zigbee-device .zigbee-refresh-reading{"
                                "display:inline-block;width:auto;min-height:0;margin:8px 0 4px;"
                                "padding:4px 8px;font:inherit;text-transform:none}"
                                ".zigbee-refresh-status:not(:empty){display:block}"
                                ".zigbee-local-control{margin-top:8px}"
                                ".zigbee-local-control summary{cursor:pointer}"
                                ".zigbee-channel form.zigbee-local-form{display:grid;gap:12px;margin-top:12px}"
                                ".zigbee-form-section{margin:0}"
                                "#zbDiagnostics legend,.zigbee-form-section legend{padding:0 4px;font-weight:bold}"
                                ".zigbee-form-fields{display:grid;gap:8px;grid-template-columns:repeat(auto-fit,minmax(min(100%,160px),1fr))}"
                                ".zigbee-form-fields select{width:100%;min-width:0;box-sizing:border-box}"
                                ".zigbee-local-form .zigbee-form-fields:has(select[name^=zbCommand] option[value=\"0\"]:checked) .zigbee-local-target{display:none}"
                                ".zigbee-ieee{overflow-wrap:anywhere}</style>"));
  auto sendChannelCard = [&](const ZigbeeBridge::DeviceInfo &device) {
    char lastValue[160] = {};
    if (device.hasTemperature && device.hasHumidity)
      snprintf(lastValue, sizeof(lastValue), "%.2f &deg;C / %.1f %%",
               device.temperature, device.humidity);
    else if (device.hasTemperature)
      snprintf(lastValue, sizeof(lastValue), "%.2f &deg;C", device.temperature);
    else if (device.hasHumidity)
      snprintf(lastValue, sizeof(lastValue), "%.1f %%", device.humidity);
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Relay && device.hasBinary)
      snprintf(lastValue, sizeof(lastValue), "%s", device.binary ? S_ON : S_OFF);
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Lighting)
      snprintf(lastValue, sizeof(lastValue), S_ZB_LIGHT_CONTROL);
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
    else if ((device.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary ||
              device.measurementType == ZigbeeBridge::MeasurementType::IasTamper) &&
             device.hasBinary)
      snprintf(lastValue, sizeof(lastValue), "%s",
               device.binary ? S_ZB_ACTIVE : S_ZB_INACTIVE);
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
             device.hasKpop)
      snprintf(lastValue, sizeof(lastValue), "%.2f%s", device.kpop,
               kpopUnitName(device.kpopUnit));
    else if (device.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger)
      snprintf(lastValue, sizeof(lastValue), S_ZB_PRESS_TO_SEND);
    else
      snprintf(lastValue, sizeof(lastValue), S_ZB_WAIT_REPORT);
    char row[512] = {};
    snprintf(row, sizeof(row),
             "<div class='zigbee-channel'><div class='zigbee-channel-head'>"
             "<strong>" S_ZB_CHANNEL "</strong></div>", device.channel);
    sender->send(row);
    snprintf(row, sizeof(row),
             "<div>%s &middot; endpoint %u</div>"
             "<div>" S_VALUE ": <strong id='zbSavedReading%u' data-saved-reading>%s</strong></div>",
             measurementName(device.measurementType), device.endpoint, device.channel, lastValue);
    sender->send(row);
    snprintf(row, sizeof(row), "<div id='zbSavedBattery%u' data-saved-reading%s>" S_ZB_BATTERY ": %u %%</div>",
             device.channel, device.hasBattery ? "" : " hidden", device.batteryLevel);
    sender->send(row);
    if (device.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger ||
        device.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary) {
      const bool binarySource =
          device.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary;
      snprintf(row, sizeof(row),
               "<details class='zigbee-local-control'><summary>" S_ZB_LOCAL_CONTROL "</summary>"
               "<form class='zigbee-local-form' method='post' action='/zigbee'>"
               "<input type='hidden' name='zbAction' "
               "value='local:%02X%02X%02X%02X%02X%02X%02X%02X:%02X:%u'>",
               device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
               device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
               device.endpoint, binarySource ? 0 : 1);
      sender->send(row);
      const char *buttonEvents[] = {S_ZB_SINGLE_PRESS, S_ZB_DOUBLE_PRESS, S_ZB_HOLD};
      const char *binaryEvents[] = {S_ZB_LOCAL_BINARY_ON, S_ZB_LOCAL_BINARY_OFF};
      const char *commands[] = {S_ZB_LOCAL_NONE, S_ZB_TURN_ON, S_ZB_TURN_OFF, S_ZB_TOGGLE};
      for (uint8_t event = 0; event < (binarySource ? 2 : 3); ++event) {
        snprintf(row, sizeof(row),
                 "<fieldset class='zigbee-form-section'><legend>%s</legend><div class='zigbee-form-fields'>"
                 "<label>" S_ZB_LOCAL_ACTION " <select name='zbCommand%u'>",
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
                 "</select></label><label class='zigbee-local-target'>" S_ZB_LOCAL_TARGET " <select name='zbTarget%u'>"
                 "<option value='255'>" S_ZB_SELECT_TARGET "</option>", event);
        sender->send(row);
        for (uint16_t target = 0; target < SUPLA_CHANNELMAXCOUNT; ++target) {
          char targetLabel[64];
          if (!cm.formatLocalActionTarget(target, targetLabel, sizeof(targetLabel))) continue;
          sender->selectOption(target, targetLabel,
              device.localBindings[event].targetChannel == target &&
              device.localBindings[event].command != ZigbeeBridge::LocalCommand::None);
        }
        Supla::sendFlash(sender, PSTR("</select></label></div></fieldset>"));
      }
      Supla::sendFlash(sender, PSTR("<button type='submit'>" S_ZB_SAVE_LOCAL "</button>"
                                    "</form></details>"));
    }
#ifdef SUPLA_ZIGBEE_GENERIC
    Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_MAPPING_DIAGNOSTICS "</summary>"));
    snprintf(row, sizeof(row),
             "<p>" S_ZB_MAP_ORIGIN "</p>"
             "<p>" S_ZB_MAP_TEMP_HUMI "</p>"
             "<p>" S_ZB_MAP_BAT_BIN "</p>",
             static_cast<unsigned>(device.mappingOrigin), static_cast<unsigned>(device.measurementType),
             device.requiredSignature, device.temperatureSource.dp, device.temperatureSource.divisor,
             device.humiditySource.dp, device.humiditySource.divisor,
             device.batteryDp, device.binaryDp, device.binaryFunction);
    sender->send(row);
    snprintf(row, sizeof(row),
             "<p>" S_ZB_MAP_EXTRA "</p>",
             device.kpopSource.dp, device.kpopSource.divisor, device.kpopCluster,
             device.kpopAttribute, device.kpopUnit);
    sender->send(row);
    Supla::sendFlash(sender, PSTR("</details>"));
#endif
    sender->send("</div>");
  };

  const uint8_t count = ZigbeeBridge::deviceCount();
  bool rendered[SUPLA_CHANNELMAXCOUNT] = {};
  for (uint8_t i = 0; i < count; ++i) {
    ZigbeeBridge::DeviceInfo first = {};
    if (rendered[i] || !ZigbeeBridge::getDevice(i, &first)) continue;

    ZigbeeInterview::Info info = {};
    const bool hasIdentity = ZigbeeInterview::get(first.ieee, &info) &&
                             (info.model[0] || info.manufacturer[0]);
    char ieeeLabel[100];
    snprintf(ieeeLabel, sizeof(ieeeLabel),
             "<details class='zigbee-device' id='zbSavedDevice%02X%02X%02X%02X%02X%02X%02X%02X'><summary>",
             first.ieee[7], first.ieee[6], first.ieee[5], first.ieee[4],
             first.ieee[3], first.ieee[2], first.ieee[1], first.ieee[0]);
    sender->send(ieeeLabel);
    if (hasIdentity) {
      sender->send("<strong>");
      sendProfileName(sender, info.model);
      if (info.model[0] && info.manufacturer[0]) sender->send(" &middot; ");
      sendProfileName(sender, info.manufacturer);
      sender->send("</strong>");
    }
    snprintf(ieeeLabel, sizeof(ieeeLabel),
             "<span class='zigbee-ieee'>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X</span>",
             first.ieee[7], first.ieee[6], first.ieee[5], first.ieee[4],
             first.ieee[3], first.ieee[2], first.ieee[1], first.ieee[0]);
    sender->send(ieeeLabel);
    snprintf(ieeeLabel, sizeof(ieeeLabel), "<span class='zigbee-ieee'>" S_ZB_SUPLA_CHANNELS ": %u", first.channel);
    sender->send(ieeeLabel);
    for (uint8_t j = i + 1; j < count; ++j) {
      ZigbeeBridge::DeviceInfo channel = {};
      if (rendered[j] || !ZigbeeBridge::getDevice(j, &channel) ||
          memcmp(channel.ieee, first.ieee, sizeof(first.ieee)) != 0) continue;
      snprintf(ieeeLabel, sizeof(ieeeLabel), ", %u", channel.channel);
      sender->send(ieeeLabel);
    }
    char removeForm[512];
    snprintf(removeForm, sizeof(removeForm),
             "</span></summary><form class='zigbee-remove-form' method='post' action='/zigbee'>"
             "<button class='zigbee-remove' type='submit' name='zbAction' "
             "value='remove:%02X%02X%02X%02X%02X%02X%02X%02X:%02X' "
             "title='" S_ZB_REMOVE_DEVICE "' aria-label='" S_ZB_REMOVE_DEVICE "' "
             "onclick=\"return confirm('" S_ZB_REMOVE_CONFIRM "')\">&times;</button>"
             "</form>",
             first.ieee[7], first.ieee[6], first.ieee[5], first.ieee[4],
             first.ieee[3], first.ieee[2], first.ieee[1], first.ieee[0],
             first.endpoint);
    sender->send(removeForm);
    Supla::sendFlash(sender, PSTR("<button class='zigbee-refresh-reading' type='button' onclick='zbRefreshReading(this)'>"
                                  S_ZB_REFRESH_READING "</button><small class='zigbee-refresh-status' role='status'></small>"));

    ZigbeeBridge::NetworkDevice network = {};
    bool hasNetwork = false;
    for (uint8_t n = 0; n < ZigbeeBridge::networkDeviceCount(); ++n)
      if (ZigbeeBridge::getNetworkDevice(n, &network) &&
          memcmp(network.ieee, first.ieee, sizeof(first.ieee)) == 0) {
        hasNetwork = true;
        break;
      }
    for (uint8_t j = i; j < count; ++j) {
      ZigbeeBridge::DeviceInfo channel = {};
      if (!rendered[j] && ZigbeeBridge::getDevice(j, &channel) &&
          memcmp(channel.ieee, first.ieee, sizeof(first.ieee)) == 0) {
        rendered[j] = true;
        sendChannelCard(channel);
      }
    }
    if (hasNetwork) {
      Supla::sendFlash(sender, PSTR("<details><summary>" S_ZB_DETAILS "</summary>"));
      sendNetworkDetails(network, true, 0);
      Supla::sendFlash(sender, PSTR("</details>"));
    }
    sender->send("</details>");
  }
  if (!ZigbeeBridge::restartRequired())
    Supla::sendFlash(sender, PSTR("<p>" S_ZB_REMOVED_REUSE "</p>"));
  Supla::sendFlash(sender, PSTR("</div>"));
#ifdef SUPLA_ZIGBEE_GENERIC
  Supla::sendFlash(sender, PSTR(
      "<div class='box' data-nx-page='profiles'><details open>"
      "<summary style='cursor:pointer'><h3 style='display:inline'>" S_ZB_PORTABLE_TITLE "</h3></summary>"
      "<p>" S_ZB_PORTABLE_HELP "</p>"
      "<form method='post' action='/zigbee'>"
      "<button name='zbAction' value='previewProfiles'>" S_ZB_PORTABLE_PREVIEW "</button>"
      "<button name='zbAction' value='exportProfiles'>" S_ZB_PORTABLE_EXPORT "</button></form>"));
  if (portableExportRequested || portablePreviewRequested) {
    Supla::sendFlash(sender, PSTR("<script>document.getElementById('nx-tabs').dataset.initial='profiles'</script>"));
    const bool preview = portablePreviewRequested;
    portableExportRequested = portablePreviewRequested = false;
    std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[ZigbeeBridge::kMaxPortableProfileBytes]);
    const auto buildCatalog = preview ? ZigbeeBridge::previewPortableProfiles
                                      : ZigbeeBridge::exportPortableProfiles;
    const size_t size = data ? buildCatalog(data.get(), ZigbeeBridge::kMaxPortableProfileBytes) : 0;
    if (size > 1 && preview) {
      sender->send("<details open><summary>" S_ZB_PORTABLE_AVAILABLE "</summary>"
                   "<table style='width:100%;text-align:left;overflow-wrap:anywhere'>"
                   "<thead><tr><th scope='col'>" S_ZB_PORTABLE_DEVICE "</th>"
                   "<th scope='col'>" S_ZB_PORTABLE_MAPPING "</th></tr></thead><tbody>");
      const bool shown = ZigbeeBridge::visitPortableProfiles(data.get(), size,
          [](const ZigbeeBridge::PortableProfileView &profile, void *context) {
            auto *out = static_cast<Supla::WebSender *>(context);
            char line[160];
            out->send("<tr><td><strong>");
            sendProfileName(out, profile.model);
            out->send("</strong><br>");
            sendProfileName(out, profile.manufacturer);
            out->send("</td><td>");
            out->send(measurementName(profile.type));

            if (profile.buttons) {
              const char *gestures[] = {S_ZB_CLICK, S_ZB_DOUBLE_CLICK, S_ZB_HOLD};
              out->send("<ul style='margin:4px 0;padding-left:20px'>");
              for (uint8_t i = 0; i < profile.buttons->buttonCount; ++i) {
                const auto &signatures = profile.buttons->buttons[i].signatures;
                uint8_t endpoint = 0;
                for (uint8_t action = 0; action < 3; ++action) {
                  if (!signatures[action].enabled) continue;
                  if (!endpoint) {
                    endpoint = signatures[action].endpoint;
                    snprintf(line, sizeof(line), "<li>EP%u: ", endpoint);
                    out->send(line);
                  } else {
                    out->send(", ");
                  }
                  out->send(gestures[action]);
                }
                if (endpoint) out->send("</li>");
              }
              out->send("</ul>");
            } else if (profile.type == ZigbeeBridge::MeasurementType::Relay) {
              snprintf(line, sizeof(line), "<br>EP%u &middot; %s", profile.endpoint,
                       profile.meter == ZigbeeBridge::RelayMeterPreset::Enabled ? S_ZB_PORTABLE_METER_ON :
                       profile.meter == ZigbeeBridge::RelayMeterPreset::Disabled ? S_ZB_PORTABLE_METER_OFF :
                                                                                  S_ZB_PORTABLE_METER_CONFLICT);
              out->send(line);
            } else {
              const auto source = [&](const char *label, ZigbeeBridge::Source value) {
                if (value.dp)
                  snprintf(line, sizeof(line), "<br>%s: DP %u / %u", label, value.dp, value.divisor);
                else
                  snprintf(line, sizeof(line), "<br>%s: ZCL", label);
                out->send(line);
              };
              using Type = ZigbeeBridge::MeasurementType;
              if (profile.type == Type::Temperature || profile.type == Type::TemperatureHumidity)
                source(S_TEMPERATURE, profile.temperature);
              if (profile.type == Type::Humidity || profile.type == Type::TemperatureHumidity)
                source(S_HUMIDITY, profile.humidity);
              if (profile.binaryDp) {
                if (profile.binaryDp >= 0xFE)
                  snprintf(line, sizeof(line), "<br>%s (0x%04X)", S_FN_BINARY_SENSOR,
                           profile.binaryDp == 0xFE ? 0x0500 : 0x0406);
                else
                  snprintf(line, sizeof(line), "<br>%s: DP %u", S_FN_BINARY_SENSOR, profile.binaryDp);
                out->send(line);
              }
              if (profile.batteryDp) source(S_ZB_BATTERY, {profile.batteryDp, 1});
              if (profile.kpop.dp) source("KPOP", profile.kpop);
              if (profile.kpopCluster) {
                snprintf(line, sizeof(line), "<br>KPOP: ZCL 0x%04X / 0x%04X",
                         profile.kpopCluster, profile.kpopAttribute);
                out->send(line);
              }
            }
            out->send("</td></tr>");
          }, sender);
      sender->send("</tbody></table>");
      if (!shown) sender->send("<p>" S_ZB_PORTABLE_INVALID "</p>");
      sender->send("</details>");
    } else if (size > 1) {
      sender->send("<p><a id='zbProfileDownload' download='zigbee-profiles.json' "
                   "href='data:application/json;charset=utf-8,");
      const bool ready = sendJsonProfiles(sender, data.get(), size);
      sender->send("'>" S_ZB_PORTABLE_DOWNLOAD "</a></p>");
      if (ready)
        sender->send("<script>document.getElementById('zbProfileDownload').click();</script>");
      else
        sender->send("<script>document.getElementById('zbProfileDownload').remove();</script>"
                     "<p>" S_ZB_PORTABLE_INVALID "</p>");
    } else {
      sender->send("<p>" S_ZB_PORTABLE_EMPTY "</p>");
    }
  }
  Supla::sendFlash(sender, PSTR("<hr style='margin:16px 0;border:0;border-top:1px solid #ddd'>"));
  char importForm[112];
  snprintf(importForm, sizeof(importForm),
           "<form method='post' action='/zigbee' data-max-bytes='%u' onsubmit='return zbImportProfileFile(this)'>",
           static_cast<unsigned>(ZigbeeBridge::kMaxPortableProfileJsonBytes));
  sender->send(importForm);
  Supla::sendFlash(sender, PSTR(
      "<p><label>" S_ZB_PORTABLE_IMPORT " "
      "<input type='file' id='zbProfileFile' accept='.json,application/json' required "
      "onchange='this.setCustomValidity(&quot;&quot;)'></label></p>"
      "<input type='hidden' name='importPortableProfiles'>"
      "<button>" S_ZB_IMPORT "</button></form>"
      "<script>function zbImportProfileFile(form){"
      "var input=form.querySelector('input[type=file]'),file=input.files[0];"
      "var button=form.querySelector('button');"
      "if(button.disabled)return false;"
      "function invalid(){button.disabled=false;"
      "input.setCustomValidity('" S_ZB_PORTABLE_FILE_INVALID "');input.reportValidity();}"
      "if(!file||file.size>Number(form.dataset.maxBytes)){invalid();return false;}"
      "button.disabled=true;"
      "var reader=new FileReader();"
      "reader.onerror=invalid;reader.onload=function(){"
      "if(input.files[0]!==file){button.disabled=false;return;}"
      "var text=reader.result.trim();"
      "try{text=JSON.stringify(JSON.parse(text));}catch(e){invalid();return;}"
      "form.elements.importPortableProfiles.value=text;form.submit();};"
      "reader.readAsText(file);return false;}</script></details></div>"));
#endif
  if (wizardStep)
    Supla::sendFlash(sender, PSTR("<script>document.getElementById('nx-tabs').dataset.initial='devices'</script>"));
}

bool ZigbeeParameter::handleResponse(const char *key, const char *value) {
  if (!key || !value) return false;
  if (strcmp(key, "zbAddTamper") == 0) {
    addTamperRequested = strcmp(value, "1") == 0;
    return true;
  }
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
#ifdef SUPLA_ZIGBEE_GENERIC
  if (strcmp(key, "importPortableProfiles") == 0) {
    if (ZigbeeBridge::importPortableProfilesJson(value)) {
      WebMessage::requireRestart();
      WebMessage::success(S_ZB_PORTABLE_IMPORTED);
    } else {
      WebMessage::error(S_ZB_PORTABLE_INVALID);
    }
    return true;
  }
#endif
  if (strcmp(key, "zbAction") != 0) return false;
#ifdef SUPLA_ZIGBEE_GENERIC
  if (strcmp(value, "previewProfiles") == 0) {
    portablePreviewRequested = true;
    return true;
  }
  if (strcmp(value, "exportProfiles") == 0) {
    portableExportRequested = true;
    return true;
  }
  uint8_t profileIeee[8] = {};
  if (strncmp(value, "applybp:", 8) == 0 && strlen(value) == 35 && value[18] == ':') {
    uint32_t token = 0;
    for (uint8_t i = 10; i < 18; ++i) {
      const int digit = hexDigit(value[i]);
      if (digit < 0) return false;
      token = (token << 4) | digit;
    }
    const int high = hexDigit(value[8]), low = hexDigit(value[9]);
    ZigbeeBridge::DiscoveredDevice device = {};
    std::unique_ptr<ZigbeeBridge::ButtonProfile> profile(new (std::nothrow) ZigbeeBridge::ButtonProfile);
    std::unique_ptr<uint8_t[]> bytes(new (std::nothrow) uint8_t[ZigbeeBridge::kMaxButtonProfileBytes]);
    if (high >= 0 && low >= 0 && parseNetworkAction(value + 19, "", profileIeee) &&
        ZigbeeBridge::getDiscoveredDevice(&device) && memcmp(device.ieee, profileIeee, 8) == 0 &&
        profile && bytes &&
        ((high == 15 && low == 15)
             ? ZigbeeBridge::suggestButtonProfile(device, profile.get())
             : ZigbeeBridge::getButtonProfile((high << 4) | low, profile.get()))) {
      const size_t size = ZigbeeBridge::encodeButtonProfile(*profile, bytes.get(),
                                                           ZigbeeBridge::kMaxButtonProfileBytes);
      uint8_t endpoint = 0;
      for (const auto &signature : profile->buttons[0].signatures)
        if (signature.enabled) endpoint = signature.endpoint;
      if (size && buttonProfileToken(bytes.get(), size) == token &&
          ZigbeeBridge::configureButtons(profileIeee, endpoint, profile->buttons, profile->buttonCount)) {
        if (ZigbeeBridge::restartRequired()) WebMessage::requireRestart();
        if (saveConfiguredButtonProfile(profileIeee))
          WebMessage::success(S_ZB_PROFILE_APPLIED);
        else
          WebMessage::error(S_ZB_MODEL_PROFILE_FAILED);
        return true;
      }
    }
    WebMessage::error(S_ZB_PROFILE_APPLY_FAILED);
    return true;
  }
  if (parseNetworkAction(value, "applyTuyaPreset:", tuyaPresetIeee)) {
    tuyaPresetApply = true;
    return true;
  }
#endif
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
      WebMessage::error(S_ZB_CANDIDATE_EXPIRED);
      return false;
    }
    return true;
  }
#endif
  if (strcmp(value, "restart") == 0) {
    if (ZigbeeBridge::restartGateway())
      WebMessage::success(S_ZB_RESTARTING, true, "/zigbee");
    else
      WebMessage::error(S_ZB_NO_RESTART);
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
      WebMessage::success(S_ZB_ATTRIBUTE_QUEUED);
    else
      WebMessage::error(S_ZB_HA_UNAVAILABLE);
    return true;
  }
  if (parseDevice(value, "metering:", relayIeee, &relayEndpoint)) {
    if (ZigbeeBridge::requestMeteringDiagnostics(relayIeee, relayEndpoint))
      WebMessage::success(S_ZB_METER_QUEUED);
    else
      WebMessage::error(S_ZB_METER_UNAVAILABLE);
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
    relayMeterPreset = configureLight ? ZigbeeBridge::RelayMeterPreset::Default
                                     : ZigbeeBridge::suggestRelayMeter(relayIeee, relayEndpoint);
    relayMeter = relayMeterPreset != ZigbeeBridge::RelayMeterPreset::Disabled;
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
    if (ZigbeeBridge::getDiscoveredDevice(&device) && !device.addedToSupla &&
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
    relayMeterPreset = measurementType == ZigbeeBridge::MeasurementType::Relay
        ? ZigbeeBridge::suggestRelayMeter(wizardDevice.ieee, wizardDevice.endpoint)
        : ZigbeeBridge::RelayMeterPreset::Default;
    relayMeter = relayMeterPreset != ZigbeeBridge::RelayMeterPreset::Disabled;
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
    ZigbeeInterview::Info interview = {};
    ZigbeeInterview::get(wizardIeee, &interview);
    const uint8_t limit = learningButtonLimit(interview.activeEndpointCount, wizardDevice);
    if (limit
#ifdef SUPLA_ZIGBEE_GENERIC
        && !editingButton && !addingButton
#endif
    ) {
      button = event = 0;
      nextButtonGesture(buttonConfigurations, limit, button, event);
      if (event >= 3) return false;
      if (button >= buttonCount) buttonCount = button + 1;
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
      WebMessage::error(S_ZB_FINISH_LEARN);
      return false;
    }
    saveRequested = true;
    return true;
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if (strcmp(value, "saveLearnedButtons") == 0) {
    ZigbeeBridge::DiscoveredDevice device = {};
    if (wizardStep || measurementType != ZigbeeBridge::MeasurementType::ActionTrigger ||
        editingButton || addingButton ||
        !hasLearnedActions(buttonConfigurations, buttonCount) ||
        !ZigbeeBridge::getDiscoveredDevice(&device) ||
        memcmp(wizardIeee, device.ieee, sizeof(wizardIeee)) != 0) return false;
    wizardStep = 2;
    saveRequested = true;
    return true;
  }
#endif
  if (strcmp(value, "cancel") == 0) {
#ifdef SUPLA_ZIGBEE_GENERIC
    if (editingButton || addingButton) {
      memset(buttonConfigurations, 0, sizeof(buttonConfigurations));
      buttonCount = 1;
    }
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
  if (strcmp(value, "unpair") == 0) {
    if (!ZigbeeBridge::closePairing())
      WebMessage::error(S_ZB_PAIR_UNAVAILABLE);
    return true;
  }
  if (strcmp(value, "pair") == 0) {
    if (ZigbeeBridge::openPairing())
      WebMessage::success(S_ZB_PAIR_STARTED);
    else
      WebMessage::error(S_ZB_PAIR_UNAVAILABLE);
    return true;
  }
  uint8_t ieee[8] = {};
  uint8_t endpoint = 0;
  if (parseNetworkAction(value, "retry:", ieee)) {
    if (ZigbeeInterview::retry(ieee))
      WebMessage::success(S_ZB_INTERVIEW_QUEUED);
    else
      WebMessage::error(S_ZB_INTERVIEW_FAILED);
    return true;
  }
  if (parseNetworkAction(value, "forget:", ieee)) {
    if (ZigbeeBridge::forgetNetworkDevice(ieee))
      WebMessage::success(S_ZB_DEVICE_FORGOTTEN);
    else
      WebMessage::error(S_ZB_DEVICE_FORGET_FAILED);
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
      WebMessage::success(S_ZB_CHANNEL_ADDED);
    else
      WebMessage::error(S_ZB_CHANNEL_ADD_FAILED);
    return true;
  }
  if (parseDevice(value, "remove:", ieee, &endpoint) &&
      ZigbeeBridge::removeDevice(ieee, endpoint))
    WebMessage::success(S_ZB_CHANNEL_REMOVED);
  else
    WebMessage::error(S_ZB_CHANNEL_REMOVE_FAILED);
  return true;
}

void ZigbeeParameter::onProcessingEnd() {
  const bool tamper = addTamperRequested;
  addTamperRequested = false;
#ifdef SUPLA_ZIGBEE_GENERIC
  if (tuyaPresetApply) {
    tuyaPresetApply = false;
    ZigbeeBridge::DiscoveredDevice device = {};
    const bool current = ZigbeeBridge::getDiscoveredDevice(&device) &&
                         memcmp(device.ieee, tuyaPresetIeee, sizeof(tuyaPresetIeee)) == 0;
    const uint8_t count = current ? tuyaButtonPresetCount(device.manufacturer, device.model) : 0;
    bool valid = count && count <= ZigbeeBridge::kMaxTuyaPresetButtons &&
                 !tuyaPresetConflicts(tuyaPresetIeee, count);
    if (valid) {
      ZigbeeBridge::ButtonConfiguration buttons[ZigbeeBridge::kMaxTuyaPresetButtons] = {};
      for (uint8_t ep = 1; ep <= count; ++ep)
        for (uint8_t action = 0; action < 3; ++action) {
          auto &signature = buttons[ep - 1].signatures[action];
          signature.endpoint = ep;
          signature.cluster = 0x0006;
          signature.command = 0xFD;
          signature.length = 1;
          signature.payload[0] = action;
          signature.enabled = true;
        }
      valid = ZigbeeBridge::configureButtons(tuyaPresetIeee, 1, buttons, count);
      if (valid && ZigbeeBridge::restartRequired()) WebMessage::requireRestart();
    }
    if (!valid) {
      WebMessage::error(S_ZB_PROFILE_INVALID);
    } else {
      if (saveConfiguredButtonProfile(tuyaPresetIeee))
        WebMessage::success(S_ZB_PROFILE_APPLIED);
      else
        WebMessage::error(S_ZB_MODEL_PROFILE_FAILED);
    }
    return;
  }
#endif
  if (unitSaveRequested) {
    unitSaveRequested = false;
    if (ZigbeeBridge::setKpopUnit(unitIeee, unitEndpoint, kpopUnit))
      WebMessage::success(S_ZB_KPOP_SAVED);
    else
      WebMessage::error(S_ZB_KPOP_FAILED);
    return;
  }
  if (functionSaveRequested) {
    functionSaveRequested = false;
    if (ZigbeeBridge::setBinaryFunction(functionIeee, functionEndpoint,
                                       binaryFunction))
      WebMessage::success(S_ZB_BINARY_FUNCTION_SAVED);
    else
      WebMessage::error(S_ZB_BINARY_FUNCTION_FAILED);
    return;
  }
  if (localSaveRequested) {
    localSaveRequested = false;
    if (localFieldsSeen == (localButton == 0 ? 0x1B : 0x3F) &&
        ZigbeeBridge::setLocalBindings(localIeee, localEndpoint, localButton,
                                       localBindings))
      WebMessage::success(S_ZB_LOCAL_SAVED);
    else
      WebMessage::error(S_ZB_LOCAL_FAILED);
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
      WebMessage::error(S_ZB_VALID_SOURCE);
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
                                               kpopUnit, binaryFunction,
                                               measurementType == ZigbeeBridge::MeasurementType::VirtualBinary && tamper))) {
    wizardStep = 0;
    learningButton = 0xFF;
#ifdef SUPLA_ZIGBEE_GENERIC
    if (measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
      memset(buttonConfigurations, 0, sizeof(buttonConfigurations));
      buttonCount = 1;
    }
    ZigbeeBridge::endButtonLearning();
    genericLearning = false;
#endif
    learningEvent = 0xFF;
    learningDiscovery = false;
#ifdef SUPLA_ZIGBEE_GENERIC
    const bool profileSaved = measurementType != ZigbeeBridge::MeasurementType::ActionTrigger ||
                              saveConfiguredButtonProfile(device.ieee);
    if (editingButton || addingButton) {
      editingButton = addingButton = false;
      if (profileSaved) WebMessage::success(S_ZB_ACTION_TRIGGER_SAVED);
    } else if (profileSaved) {
      WebMessage::success(S_ZB_PROFILE_CHANNEL_SAVED);
    }
    if (!profileSaved) WebMessage::error(S_ZB_MODEL_PROFILE_FAILED);
#else
    WebMessage::success(S_ZB_PROFILE_CHANNEL_SAVED);
#endif
  } else {
    WebMessage::error(S_ZB_MAPPING_SAVE_FAILED);
  }
}

}  // namespace Html
}  // namespace Supla

#endif
