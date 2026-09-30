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

#include <cstring>
#include <cstdio>
#include <cstdlib>

extern ChannelManager cm;

namespace {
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

const char *measurementName(ZigbeeBridge::MeasurementType type) {
  switch (type) {
    case ZigbeeBridge::MeasurementType::Temperature: return "Temperature";
    case ZigbeeBridge::MeasurementType::TemperatureHumidity: return "Temperature + humidity";
    case ZigbeeBridge::MeasurementType::Humidity: return "Humidity";
    case ZigbeeBridge::MeasurementType::Motion: return "Motion";
    case ZigbeeBridge::MeasurementType::ActionTrigger: return "Button (ActionTrigger)";
    case ZigbeeBridge::MeasurementType::Kpop: return "General-purpose measurement (KPOP)";
  }
  return "Unknown";
}

void sendSource(Supla::WebSender *sender, const char *label,
                const char *id, const ZigbeeBridge::DiscoveredDevice &device,
                uint8_t suggestedDp = 0, uint8_t suggestedDivisor = 1) {
  char line[320] = {};
  const bool standard = strcmp(id, "temp") == 0
                            ? device.hasTemperature
                        : strcmp(id, "humi") == 0
                            ? device.hasHumidity : false;
  const double standardValue = strcmp(id, "temp") == 0
                                   ? device.temperature : device.humidity;
  snprintf(line, sizeof(line),
           "<p>%s<br>Source: <select name='%sDp' id='%sDp' onchange='%s'>"
           "<option value='0' data-physical='%.2f'>%s</option>", label, id, id,
           strcmp(id, "kpop") == 0 ? "zbKpopDpChanged()" : "zbPreview(this.id.slice(0,-2))",
           standard ? standardValue : 0.0,
           strcmp(id, "kpop") == 0 ? "None" :
           standard ? "Standard ZCL" : "Select DP");
  sender->send(line);
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    if (value.datatype != 0x02) continue;
    snprintf(line, sizeof(line),
             "<option value='%u' data-raw='%ld'%s>DP %u (raw %ld)</option>",
             value.dp, static_cast<long>(value.value),
             suggestedDp && value.dp == suggestedDp ? " selected" : "",
             value.dp, static_cast<long>(value.value));
    sender->send(line);
  }
  snprintf(line, sizeof(line),
           "</select> Format: <select name='%sDiv' id='%sDiv' onchange='zbPreview(\"%s\")'>"
           "<option value='1'%s>1 %s</option><option value='10'%s>0.1 %s</option>"
           "<option value='100'%s>0.01 %s</option></select><br>"
           "Preview: <span id='%sPreview'>Select a source</span></p>",
           id, id, id, suggestedDivisor == 1 ? " selected" : "",
           label[0] == 'T' ? "&deg;C" : strcmp(id, "kpop") == 0 ? "" : "%",
           suggestedDivisor == 10 ? " selected" : "",
           label[0] == 'T' ? "&deg;C" : strcmp(id, "kpop") == 0 ? "" : "%",
           suggestedDivisor == 100 ? " selected" : "",
           label[0] == 'T' ? "&deg;C" : strcmp(id, "kpop") == 0 ? "" : "%", id);
  sender->send(line);
}

void sendKpopZclSources(Supla::WebSender *sender,
                        const ZigbeeBridge::DiscoveredDevice &device) {
  Supla::sendFlash(sender, PSTR("<p>Or standard ZCL source: <select name='kpopZcl' id='kpopZcl' onchange='zbKpopZclChanged()'>"
                                "<option value='0'>None</option>"));
  for (uint8_t i = 0; i < device.zclValueCount; ++i) {
    const auto &value = device.zclValues[i];
    if (value.cluster == 0x0000 || value.cluster == 0x0001 ||
        value.cluster == 0x0006 ||
        value.cluster == 0x0400 ||
        value.cluster == 0x0402 || value.cluster == 0x0403 ||
        value.cluster == 0x0405 || value.cluster == 0x0406 ||
        value.cluster == 0x0500 || value.cluster == 0x0702 ||
        value.cluster == 0x0B04) continue;
    char line[160] = {};
    snprintf(line, sizeof(line),
             "<option value='%04X%04X' data-raw='%ld'>Cluster 0x%04X, attribute 0x%04X (raw %ld)</option>",
             value.cluster, value.attribute, static_cast<long>(value.value),
             value.cluster, value.attribute, static_cast<long>(value.value));
    sender->send(line);
  }
  Supla::sendFlash(sender, PSTR("</select></p>"));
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

void sendMotionSource(Supla::WebSender *sender,
                      const ZigbeeBridge::DiscoveredDevice &device,
                      uint8_t suggestedDp) {
  Supla::sendFlash(sender, PSTR("<p>Motion<br>Source: <select name='motionDp' id='motionDp' onchange='zbMotionPreview()'>"
                                "<option value='0'>Select DP</option>"));
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    if (value.datatype != 0x04 || value.value < 0 || value.value > 1)
      continue;
    char option[105] = {};
    snprintf(option, sizeof(option),
             "<option value='%u' data-raw='%ld'%s>DP %u (raw %ld)</option>",
             value.dp, static_cast<long>(value.value),
             suggestedDp && value.dp == suggestedDp ? " selected" : "",
             value.dp, static_cast<long>(value.value));
    sender->send(option);
  }
  Supla::sendFlash(sender, PSTR("</select><br>Format: 0 = detected, 1 = clear<br>"
                                "Preview: <span id='motionPreview'>Select a source</span></p>"));
}
}  // namespace

namespace Supla {
namespace Html {

ZigbeeParameter::ZigbeeParameter()
    : Supla::CustomHtmlElement("/zigbee", HTML_SECTION_BUTTON_AFTER) {}

void ZigbeeParameter::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type='button' onclick=\"location.href='/zigbee'\">ZIGBEE</button>"));
}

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
               saved.measurementType == ZigbeeBridge::MeasurementType::Motion
                   ? " (motion)" : "",
               saved.endpoint, origin);
      sender->send(row);
      if (saved.secondaryChannel) {
        snprintf(row, sizeof(row), "<p>Additional measurement: SUPLA channel %u</p>",
                 saved.secondaryChannel);
        sender->send(row);
      }
      if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::BuiltinDefinition &&
          (saved.requiredSignature & ZigbeeInterview::kTuyaSignature))
        Supla::sendFlash(sender, PSTR("<p>Matched by manufacturer, model and EF00 cluster.</p>"));
      else if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::UserProfile &&
               saved.measurementType != ZigbeeBridge::MeasurementType::ActionTrigger)
        Supla::sendFlash(sender, PSTR("<p>Matched by manufacturer and model.</p>"));
      if (saved.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
        if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::BuiltinDefinition)
          Supla::sendFlash(sender, PSTR("<p>Actions: cluster 0x0006, Tuya command 0xFD; 0 = single, 1 = double, 2 = hold.</p>"));
        else {
          ZigbeeBridge::ButtonSignature signatures[3] = {};
          if (ZigbeeBridge::getButtonSignatures(saved.ieee, saved.endpoint, signatures))
            for (uint8_t event = 0; event < 3; ++event) {
              if (!signatures[event].enabled) continue;
              snprintf(row, sizeof(row),
                       "<p>%s: cluster 0x%04X, command 0x%02X, payload %u B</p>",
                       event == 0 ? "Single click" : event == 1 ? "Double click" : "Hold",
                       signatures[event].cluster, signatures[event].command,
                       signatures[event].length);
              sender->send(row);
            }
        }
      } else if (saved.mappingOrigin == ZigbeeBridge::MappingOrigin::StandardZcl) {
        if (saved.measurementType != ZigbeeBridge::MeasurementType::Humidity)
          Supla::sendFlash(sender, PSTR("<p>Temperature: ZCL 0x0402, attribute 0x0000 / 100</p>"));
        if (saved.measurementType != ZigbeeBridge::MeasurementType::Temperature)
          Supla::sendFlash(sender, PSTR("<p>Humidity: ZCL 0x0405, attribute 0x0000 / 100</p>"));
        Supla::sendFlash(sender, PSTR("<p>Battery, if reported: ZCL 0x0001, attribute 0x0021 / 2</p>"));
      } else {
        if (saved.temperatureSource.dp) {
          snprintf(row, sizeof(row), "<p>Temperature: DP %u / %u</p>",
                   saved.temperatureSource.dp, saved.temperatureSource.divisor);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
                   saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>Temperature: standard ZCL 0x0402</p>"));
        if (saved.humiditySource.dp) {
          snprintf(row, sizeof(row), "<p>Humidity: DP %u / %u</p>",
                   saved.humiditySource.dp, saved.humiditySource.divisor);
          sender->send(row);
        } else if (saved.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
                   saved.measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          Supla::sendFlash(sender, PSTR("<p>Humidity: standard ZCL 0x0405</p>"));
        if (saved.motionDp) {
          snprintf(row, sizeof(row), "<p>Motion: DP %u (0 = detected, 1 = clear)</p>",
                   saved.motionDp);
          sender->send(row);
        }
        if (saved.kpopSource.dp) {
          snprintf(row, sizeof(row), "<p>%s: DP %u / %u%s</p>",
                   saved.measurementType == ZigbeeBridge::MeasurementType::Kpop
                       ? "KPOP measurement" : "Illuminance",
                   saved.kpopSource.dp,
                   saved.kpopSource.divisor,
                   saved.kpopIsIlluminance ? " lx" : "");
          sender->send(row);
        } else if (saved.kpopCluster) {
          snprintf(row, sizeof(row),
                   "<p>%s: ZCL 0x%04X / 0x%04X / %u</p>",
                   saved.measurementType == ZigbeeBridge::MeasurementType::Kpop
                       ? "KPOP measurement" : "Illuminance",
                   saved.kpopCluster, saved.kpopAttribute,
                   saved.kpopSource.divisor);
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
      char detail[190] = {};
      snprintf(detail, sizeof(detail),
               "<p>Interview: %s; endpoints: %u%s</p>",
               interviewState(interview.state), interview.endpointCount,
               interview.truncated ? " (limited)" : "");
      sender->send(detail);
      if (!added) {
        snprintf(detail, sizeof(detail),
                 "<form method='post' action='/zigbee'><button name='zbAction' value='forget:%02X%02X%02X%02X%02X%02X%02X%02X'>Forget from list</button></form>",
                 device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
                 device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0]);
        sender->send(detail);
      }
      for (uint8_t capabilityIndex = 0;
           capabilityIndex < interview.capabilityCount; ++capabilityIndex) {
        const auto &capability = interview.capabilities[capabilityIndex];
        if (added && capability.endpoint != endpointFilter) continue;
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
        if (capability.confirmed && device.state != ZigbeeBridge::NetworkState::Saved) {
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
            const uint8_t confirmed = capability.confirmed;
            const char *prefixes[] = {"addt:", "addh:", "add:"};
            const char *labels[] = {"temperature", "humidity", "temperature + humidity"};
            const uint8_t required[] = {ZigbeeCapabilities::Temperature,
                                        ZigbeeCapabilities::Humidity,
                                        ZigbeeCapabilities::Temperature | ZigbeeCapabilities::Humidity};
            for (uint8_t choice = 0; choice < 3; ++choice) {
              if ((confirmed & required[choice]) != required[choice]) continue;
              snprintf(action, sizeof(action),
                       "<form method='post' action='/zigbee'><button name='zbAction' value='%s%02X%02X%02X%02X%02X%02X%02X%02X:%02X'>Add %s (endpoint %u)</button></form>",
                       prefixes[choice], device.ieee[7], device.ieee[6],
                       device.ieee[5], device.ieee[4], device.ieee[3],
                       device.ieee[2], device.ieee[1], device.ieee[0],
                       capability.endpoint, labels[choice], capability.endpoint);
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
    }
  };
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>Zigbee network and pairing</h3>"));
  if (!ZigbeeBridge::isReady()) {
    Supla::sendFlash(sender, PSTR("<p>Pairing unavailable: Zigbee coordinator is not running. Connect Wi-Fi in normal mode and refresh this page. If the problem persists, check the device log for the coordinator startup error.</p>"));
  } else if (ZigbeeBridge::isPairingOpen()) {
    Supla::sendFlash(sender, PSTR("<p>Pairing is open for up to 180 seconds.</p>"));
  } else {
    Supla::sendFlash(sender, PSTR("<p>Pairing is closed.</p>"));
  }

  if (ZigbeeBridge::isReady())
    Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                  "<button type='submit' name='zbAction' value='pair'>Pair new device (180 s)</button>"
                                  "</form>"));
  Supla::sendFlash(sender, PSTR("<details><summary>Device does not pair?</summary>"
                                "<p>Open pairing, then put the sensor into pairing mode within 180 seconds. "
                                "If it was joined to another Zigbee network, reset it according to its instructions. "
                                "Wake battery sensors and refresh this page to check the device list. "
                                "If the device appears there but has no SUPLA channel, open its details or retry the interview.</p>"
                                "</details>"));
  Supla::sendFlash(sender, PSTR("</div><div class=\"box\"><h3>Last discovered device</h3>"
                                "<p>Details and profile setup for one device.</p>"));
  ZigbeeBridge::DiscoveredDevice discovered = {};
  const bool hasDiscovered = ZigbeeBridge::getDiscoveredDevice(&discovered);
  if (hasDiscovered) {
    if (wizardStep == 2 && measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
        learningEvent < 3 && memcmp(wizardIeee, discovered.ieee, 8) == 0) {
      ZigbeeBridge::LastCommand command = {};
      if (ZigbeeBridge::getLastCommand(&command) &&
          command.serial != learningAfter &&
          memcmp(command.ieee, wizardIeee, 8) == 0 &&
          command.endpoint == discovered.endpoint &&
          command.payloadLength == command.capturedLength) {
        auto &signature = buttonSignatures[learningEvent];
        signature = {};
        signature.cluster = command.cluster;
        signature.command = command.command;
        signature.length = command.capturedLength;
        memcpy(signature.payload, command.payload, signature.length);
        signature.enabled = true;
        learningEvent = 0xFF;
      }
    }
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
    if (!discovered.recognized) {
      Supla::sendFlash(sender, PSTR("<h4>Received values</h4>"));
      if (!discovered.valueCount)
        Supla::sendFlash(sender, PSTR("<p>Waiting for Zigbee values. Wake the sensor and refresh this page.</p>"));
      for (uint8_t i = 0; i < discovered.valueCount; ++i) {
        char value[80] = {};
        snprintf(value, sizeof(value), "<p>DP %u &nbsp; %ld</p>",
                 discovered.values[i].dp,
                 static_cast<long>(discovered.values[i].value));
        sender->send(value);
      }
      if (wizardStep && memcmp(wizardIeee, discovered.ieee, 8) != 0)
        wizardStep = 0;
      if (!discovered.manufacturer[0] || !discovered.model[0]) {
        Supla::sendFlash(sender, PSTR("<p>Waiting for manufacturer and model. Wake the sensor, retry interview and refresh this page.</p>"));
      } else if (!wizardStep) {
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='configure'>Configure</button></form>"));
      } else if (wizardStep == 1) {
        Supla::sendFlash(sender, PSTR("<h4>Step 1: Measurement</h4>"
                                      "<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='type:1'>Temperature</button> "
                                      "<button name='zbAction' value='type:2'>Temperature + humidity</button> "
                                      "<button name='zbAction' value='type:3'>Humidity</button> "
                                      "<button name='zbAction' value='type:4'>Motion</button> "
                                      "<button name='zbAction' value='type:5'>Button</button> "
                                      "<button name='zbAction' value='type:6'>KPOP</button></form>"));
      } else {
        Supla::sendFlash(sender, PSTR("<h4>Step 2: Sources and formats</h4>"));
        sender->send(measurementName(measurementType));
        if (measurementType == ZigbeeBridge::MeasurementType::ActionTrigger) {
          Supla::sendFlash(sender, PSTR("<p>One ActionTrigger channel. Learn only the actions this button sends.</p>"));
          const char *actions[] = {"Single click", "Double click", "Hold"};
          for (uint8_t event = 0; event < 3; ++event) {
            char row[240] = {};
            const auto &signature = buttonSignatures[event];
            snprintf(row, sizeof(row),
                     "<p>%s: %s%s</p>"
                     "<form method='post' action='/zigbee'>"
                     "<button name='zbAction' value='learn:%u' onclick=\"sessionStorage.setItem('zigbeeLearnPolls','0')\">Learn</button></form>",
                     actions[event], signature.enabled ? "cluster/command captured" : "not configured",
                     learningEvent == event ? " - waiting for a press" : "", event);
            sender->send(row);
            if (signature.enabled) {
              snprintf(row, sizeof(row),
                       "<p>Endpoint %u, cluster 0x%04X, command 0x%02X, payload %u B</p>",
                       discovered.endpoint, signature.cluster, signature.command,
                       signature.length);
              sender->send(row);
              snprintf(row, sizeof(row),
                       "<form method='post' action='/zigbee'>"
                       "<button name='zbAction' value='clear:%u'>Clear</button></form>", event);
              sender->send(row);
            }
          }
          if (learningEvent < 3)
            Supla::sendFlash(sender, PSTR("<p>Press the selected button action. Checking for up to 30 seconds.</p>"
                                          "<p id='zigbeeLearnStatus'></p>"
                                          "<script>var n=+(sessionStorage.getItem('zigbeeLearnPolls')||0);"
                                          "if(n<15){sessionStorage.setItem('zigbeeLearnPolls',n+1);"
                                          "setTimeout(function(){location.href='/zigbee'},2000)}"
                                          "else document.getElementById('zigbeeLearnStatus').textContent="
                                          "'No command captured. Press Learn to try again.';</script>"));
          else
            Supla::sendFlash(sender, PSTR("<script>sessionStorage.removeItem('zigbeeLearnPolls')</script>"));
          Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                        "<button name='zbAction' value='save'>Save Button and add to SUPLA</button></form>"));
        } else {
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<input type='hidden' name='zbAction' value='save'>"));
        const uint8_t onlyNumeric = soleCandidate(
            discovered, 0x02,
            measurementType == ZigbeeBridge::MeasurementType::Temperature
                ? -10000 : 0, 1000000);
        const uint8_t suggestedBattery = soleCandidate(discovered, 0x02, 0, 100);
        const uint8_t suggestedMeasurement =
            measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity
                ? 0 : onlyNumeric;
        const auto *knownMapping = ZigbeeDefinitions::suggestedMapping(
            discovered.manufacturer, discovered.model);
        if (knownMapping && knownMapping->measurementType != measurementType)
          knownMapping = nullptr;
        if (measurementType == ZigbeeBridge::MeasurementType::Motion) {
          Supla::sendFlash(sender, PSTR("<p>Verify the motion source.</p>"));
          sendMotionSource(sender, discovered,
                           knownMapping ? knownMapping->motionDp
                                        : soleCandidate(discovered, 0x04, 0, 1));
        } else if (measurementType != ZigbeeBridge::MeasurementType::Humidity &&
                   measurementType != ZigbeeBridge::MeasurementType::Kpop)
          sendSource(sender, "Temperature", "temp", discovered,
                     knownMapping ? knownMapping->temperature.dp
                                  : suggestedMeasurement,
                     knownMapping ? knownMapping->temperature.divisor : 10);
        if (measurementType == ZigbeeBridge::MeasurementType::Humidity ||
            measurementType == ZigbeeBridge::MeasurementType::TemperatureHumidity)
          sendSource(sender, "Humidity", "humi", discovered,
                     knownMapping ? knownMapping->humidity.dp
                                  : suggestedMeasurement,
                     knownMapping ? knownMapping->humidity.divisor : 1);
        if (measurementType == ZigbeeBridge::MeasurementType::Motion ||
            measurementType == ZigbeeBridge::MeasurementType::Kpop) {
          Supla::sendFlash(sender, measurementType == ZigbeeBridge::MeasurementType::Motion
              ? PSTR("<p>Optional additional illuminance channel (lux).</p>")
              : PSTR("<p>Independent general-purpose measurement channel.</p>"));
          sendSource(sender,
                     measurementType == ZigbeeBridge::MeasurementType::Motion
                         ? "Illuminance (optional)" : "KPOP measurement",
                     "kpop", discovered,
                     knownMapping ? knownMapping->illuminance.dp : 0,
                     knownMapping ? knownMapping->illuminance.divisor : 1);
          sendKpopZclSources(sender, discovered);
        }
        Supla::sendFlash(sender, PSTR("<p>Battery (optional)<br>Source: <select name='batteryDp' id='batteryDp' onchange='zbBatteryPreview()'>"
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
        Supla::sendFlash(sender, PSTR("</select><br>Preview: <span id='batteryPreview'>Select a source</span></p>"));
        Supla::sendFlash(sender, PSTR("<button type='submit'>Save profile and add to SUPLA</button></form>"
                                      "<script>function zbPreview(id){"
                                      "var s=document.getElementById(id+'Dp'),d=document.getElementById(id+'Div'),p=document.getElementById(id+'Preview');"
                                      "if(!s||!d||!p)return;"
                                      "if(id==='kpop'&&document.getElementById('kpopZcl').value!=='0')s=document.getElementById('kpopZcl');"
                                      "if(s.value==='0'){var z=s.options[0].getAttribute('data-physical');"
                                      "p.textContent=id!=='kpop'&&s.options[0].textContent==='Standard ZCL'?"
                                      "'Standard ZCL -> '+z+(id==='temp'?' '+String.fromCharCode(176)+'C':' %'):"
                                      "'Select a source';return;}"
                                      "var raw=Number(s.options[s.selectedIndex].getAttribute('data-raw'));"
                                      "var v=raw/Number(d.value);"
                                      "p.textContent=raw+' -> '+v.toFixed(d.value==='1'?0:d.value==='10'?1:2)+(id==='temp'?' '+String.fromCharCode(176)+'C':id==='kpop'?'':' %');"
                                      "}function zbKpopDpChanged(){document.getElementById('kpopZcl').value='0';zbPreview('kpop')}"
                                      "function zbKpopZclChanged(){if(document.getElementById('kpopZcl').value!=='0')"
                                      "document.getElementById('kpopDp').value='0';zbPreview('kpop')}"
                                      "function zbMotionPreview(){"
                                      "var s=document.getElementById('motionDp'),p=document.getElementById('motionPreview');"
                                      "if(!s||!p)return;"
                                      "p.textContent=s.value==='0'?'Select a source':"
                                      "s.options[s.selectedIndex].getAttribute('data-raw')+' -> '+"
                                      "(s.options[s.selectedIndex].getAttribute('data-raw')==='0'?'detected':'clear');"
                                      "}function zbBatteryPreview(){"
                                      "var s=document.getElementById('batteryDp'),p=document.getElementById('batteryPreview');"
                                      "if(!s||!p)return;"
                                      "p.textContent=s.value==='0'?'Select a source':"
                                      "s.options[s.selectedIndex].getAttribute('data-raw')+' %';"
                                      "}zbPreview('temp');zbPreview('humi');zbPreview('kpop');"
                                      "zbMotionPreview();zbBatteryPreview();</script>"));
        }
      }
      if (wizardStep)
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
      if (discovered.hasMotion)
        Supla::sendFlash(sender, discovered.motion
                                     ? PSTR("<p>Motion: detected</p>")
                                     : PSTR("<p>Motion: clear</p>"));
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
    if (ZigbeeBridge::getLastCommand(&command)) {
      Supla::sendFlash(sender, PSTR("<h4>Last Zigbee command</h4>"));
      Supla::sendFlash(sender, PSTR("<p>Latest command from any Zigbee device; refresh after pressing the button.</p>"));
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
    for (uint8_t i = 0; i < ZigbeeBridge::networkDeviceCount(); ++i) {
      ZigbeeBridge::NetworkDevice network = {};
      if (ZigbeeBridge::getNetworkDevice(i, &network) &&
          memcmp(network.ieee, discovered.ieee, sizeof(discovered.ieee)) == 0) {
        Supla::sendFlash(sender, PSTR("<h4>Network and interview</h4>"));
        sendNetworkDetails(network, discovered.addedToSupla,
                           discovered.endpoint);
        break;
      }
    }
    Supla::sendFlash(sender, PSTR("</details>"));
  } else {
    Supla::sendFlash(sender, PSTR("<p>No Zigbee device detected since gateway start. Open pairing and reset the sensor, then refresh this page.</p>"));
  }
  Supla::sendFlash(sender, PSTR("</div>"));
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
    char lastValue[80] = {};
    if (device.hasTemperature && device.hasHumidity)
      snprintf(lastValue, sizeof(lastValue), "%.2f &deg;C / %.1f %%",
               device.temperature, device.humidity);
    else if (device.hasTemperature)
      snprintf(lastValue, sizeof(lastValue), "%.2f &deg;C", device.temperature);
    else if (device.hasHumidity)
      snprintf(lastValue, sizeof(lastValue), "%.1f %%", device.humidity);
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Motion &&
             device.hasMotion)
      snprintf(lastValue, sizeof(lastValue), "%s",
               device.motion ? "Motion" : "Clear");
    else if (device.measurementType == ZigbeeBridge::MeasurementType::Kpop &&
             device.hasKpop)
      snprintf(lastValue, sizeof(lastValue), "%.2f", device.kpop);
    else if (device.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger)
      snprintf(lastValue, sizeof(lastValue), "Press the button to send an action");
    else
      snprintf(lastValue, sizeof(lastValue), "Waiting for report");
    char row[380] = {};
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
    if (device.secondaryChannel) {
      if (device.hasKpop)
        snprintf(row, sizeof(row),
                 "<div>Additional measurement [%u]: %.2f%s</div>",
                 device.secondaryChannel, device.kpop,
                 device.kpopIsIlluminance ? " lx" : "");
      else
        snprintf(row, sizeof(row),
                 "<div>Additional measurement [%u]: Waiting for report</div>",
                 device.secondaryChannel);
      sender->send(row);
    }
    if (device.measurementType == ZigbeeBridge::MeasurementType::ActionTrigger ||
        device.measurementType == ZigbeeBridge::MeasurementType::Motion) {
      const bool motionSource =
          device.measurementType == ZigbeeBridge::MeasurementType::Motion;
      snprintf(row, sizeof(row),
               "<details><summary>Local control</summary>"
               "<form method='post' action='/zigbee'>"
               "<input type='hidden' name='zbAction' "
               "value='local:%02X%02X%02X%02X%02X%02X%02X%02X:%02X:%u'>",
               device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
               device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
               device.endpoint, motionSource ? 0 : 1);
      sender->send(row);
      const char *buttonEvents[] = {"Single press", "Double press", "Hold"};
      const char *motionEvents[] = {"Motion detected", "No motion"};
      const char *commands[] = {"No local action", "Turn on", "Turn off", "Toggle"};
      for (uint8_t event = 0; event < (motionSource ? 2 : 3); ++event) {
        snprintf(row, sizeof(row), "<p>%s<br>Action: <select name='zbCommand%u'>",
                 motionSource ? motionEvents[event] : buttonEvents[event], event);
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
    sender->send("</div>");
  }
  if (ZigbeeBridge::restartRequired())
    Supla::sendFlash(sender, PSTR("<p>New Zigbee channels will become active after restart.</p>"
                                  "<form method='post' action='/zigbee'><button name='zbAction' value='restart'>Restart gateway</button></form>"));
  else
    Supla::sendFlash(sender, PSTR("<p>Removed channels remain available for reuse.</p>"));
  Supla::sendFlash(sender, PSTR("</div>"));
}

bool ZigbeeParameter::handleResponse(const char *key, const char *value) {
  if (!key || !value) return false;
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
  if (strcmp(key, "tempDp") == 0) { temperature.dp = parseByte(value); return true; }
  if (strcmp(key, "tempDiv") == 0) { temperature.divisor = parseByte(value); return true; }
  if (strcmp(key, "humiDp") == 0) { humidity.dp = parseByte(value); return true; }
  if (strcmp(key, "humiDiv") == 0) { humidity.divisor = parseByte(value); return true; }
  if (strcmp(key, "motionDp") == 0) { motionDp = parseByte(value); return true; }
  if (strcmp(key, "kpopDp") == 0) { kpop.dp = parseByte(value); return true; }
  if (strcmp(key, "kpopDiv") == 0) { kpop.divisor = parseByte(value); return true; }
  if (strcmp(key, "kpopZcl") == 0) {
    kpopCluster = kpopAttribute = 0;
    if (value && strlen(value) == 8) {
      uint32_t selected = 0;
      for (uint8_t i = 0; i < 8; ++i) {
        const int digit = hexDigit(value[i]);
        if (digit < 0) return true;
        selected = (selected << 4) | digit;
      }
      kpopCluster = selected >> 16;
      kpopAttribute = selected;
    }
    return true;
  }
  if (strcmp(key, "batteryDp") == 0) { batteryDp = parseByte(value); return true; }
  if (strcmp(key, "zbAction") != 0) return false;
  if (strcmp(value, "restart") == 0) {
    if (ZigbeeBridge::restartGateway())
      WebMessage::success("Zigbee gateway restarting.", true, "/zigbee");
    else
      WebMessage::error("No Zigbee restart is pending");
    return true;
  }
  if (parseLocalAction(value, localIeee, &localEndpoint, &localButton)) {
    localSaveRequested = true;
    return true;
  }
  if (strcmp(value, "configure") == 0) {
    ZigbeeBridge::DiscoveredDevice device = {};
    if (ZigbeeBridge::getDiscoveredDevice(&device) && !device.recognized &&
        device.manufacturer[0] && device.model[0]) {
      memcpy(wizardIeee, device.ieee, sizeof(wizardIeee));
      wizardStep = 1;
      temperature = {};
      humidity = {};
      kpop = {};
      kpopCluster = kpopAttribute = 0;
      batteryDp = 0;
      motionDp = 0;
      memset(buttonSignatures, 0, sizeof(buttonSignatures));
      learningEvent = 0xFF;
    }
    return true;
  }
  if (strncmp(value, "type:", 5) == 0 && value[5] >= '1' &&
      value[5] <= '6' && !value[6] && wizardStep == 1) {
    measurementType = static_cast<ZigbeeBridge::MeasurementType>(value[5] - '0');
    wizardStep = 2;
    temperature = {};
    humidity = {};
    kpop = {};
    kpopCluster = kpopAttribute = 0;
    batteryDp = 0;
    motionDp = 0;
    memset(buttonSignatures, 0, sizeof(buttonSignatures));
    learningEvent = 0xFF;
    return true;
  }
  if (wizardStep == 2 && measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
      strlen(value) == 7 && value[6] >= '0' && value[6] <= '2' &&
      (strncmp(value, "learn:", 6) == 0 || strncmp(value, "clear:", 6) == 0)) {
    const uint8_t event = value[6] - '0';
    if (value[0] == 'c') {
      buttonSignatures[event] = {};
      learningEvent = 0xFF;
    } else {
      ZigbeeBridge::LastCommand command = {};
      learningAfter = ZigbeeBridge::getLastCommand(&command) ? command.serial : 0;
      learningEvent = event;
    }
    return true;
  }
  if (strcmp(value, "save") == 0 && wizardStep == 2) {
    saveRequested = true;
    return true;
  }
  if (strcmp(value, "cancel") == 0) {
    wizardStep = 0;
    learningEvent = 0xFF;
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
    WebMessage::success("Zigbee device removed. Restarting.", true, "/zigbee");
  else
    WebMessage::error("Could not remove Zigbee device");
  return true;
}

void ZigbeeParameter::onProcessingEnd() {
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
  ZigbeeBridge::DiscoveredDevice device = {};
  if (ZigbeeBridge::getDiscoveredDevice(&device) &&
      memcmp(wizardIeee, device.ieee, sizeof(wizardIeee)) == 0 &&
      (measurementType == ZigbeeBridge::MeasurementType::ActionTrigger
           ? ZigbeeBridge::configureButton(device.ieee, device.endpoint,
                                           buttonSignatures)
           : ZigbeeBridge::configureDiscovered(measurementType, temperature,
                                               humidity, batteryDp, motionDp,
                                               kpop, kpopCluster,
                                               kpopAttribute))) {
    wizardStep = 0;
    learningEvent = 0xFF;
    WebMessage::success("Zigbee profile saved. Add more devices or restart the gateway.");
  } else {
    WebMessage::error("Invalid mapping or no free SUPLA channel");
  }
}

}  // namespace Html
}  // namespace Supla

#endif
