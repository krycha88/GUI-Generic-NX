#include "zigbee_parameter.h"

#ifdef SUPLA_ZIGBEE

#include "zigbee_bridge.h"
#include "../html/web_message.h"
#include "../network/flash_web.h"

#include <cstring>
#include <cstdio>
#include <cstdlib>

namespace {
int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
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
  }
  return "Unknown";
}

void sendSource(Supla::WebSender *sender, const char *label,
                const char *id, const ZigbeeBridge::DiscoveredDevice &device) {
  char line[320] = {};
  snprintf(line, sizeof(line),
           "<p>%s<br>Source: <select name='%sDp' id='%sDp' onchange='zbPreview(\"%s\")'>"
           "<option value='0'>Select DP</option>", label, id, id, id);
  sender->send(line);
  for (uint8_t i = 0; i < device.valueCount; ++i) {
    const auto &value = device.values[i];
    snprintf(line, sizeof(line),
             "<option value='%u' data-raw='%ld'>DP %u</option>",
             value.dp, static_cast<long>(value.value), value.dp);
    sender->send(line);
  }
  snprintf(line, sizeof(line),
           "</select> Format: <select name='%sDiv' id='%sDiv' onchange='zbPreview(\"%s\")'>"
           "<option value='1'>1 %s</option><option value='10'>0.1 %s</option>"
           "<option value='100'>0.01 %s</option></select><br>"
           "Preview: <span id='%sPreview'>Select a source</span></p>",
           id, id, id, label[0] == 'T' ? "&deg;C" : "%",
           label[0] == 'T' ? "&deg;C" : "%",
           label[0] == 'T' ? "&deg;C" : "%", id);
  sender->send(line);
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
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
  Supla::sendFlash(sender, PSTR("<h3>Zigbee devices</h3>"));
  if (!ZigbeeBridge::isReady()) {
    Supla::sendFlash(sender, PSTR("<p>Coordinator unavailable. Connect Wi-Fi and SUPLA first.</p>"));
  } else if (ZigbeeBridge::isPairingOpen()) {
    Supla::sendFlash(sender, PSTR("<p>Pairing is open for up to 180 seconds.</p>"));
  }

  Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                "<button type='submit' name='zbAction' value='pair'>Pair new device (180 s)</button>"
                                "</form>"));
  Supla::sendFlash(sender, PSTR("<h4>Devices on Zigbee network</h4>"));
  if (!ZigbeeBridge::networkDeviceCount())
    Supla::sendFlash(sender, PSTR("<p>No devices announced since gateway start.</p>"));
  for (uint8_t i = 0; i < ZigbeeBridge::networkDeviceCount(); ++i) {
    ZigbeeBridge::NetworkDevice device = {};
    if (!ZigbeeBridge::getNetworkDevice(i, &device)) continue;
    bool added = false;
    for (uint8_t j = 0; j < ZigbeeBridge::deviceCount(); ++j) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (!ZigbeeBridge::getDevice(j, &saved) ||
          memcmp(saved.ieee, device.ieee, sizeof(device.ieee)) != 0)
        continue;
      added = true;
    }
    const char *state = device.state == ZigbeeBridge::NetworkState::Left
                            ? "Left"
                            : device.state == ZigbeeBridge::NetworkState::Rejoined
                                  ? "Rejoined" : "Joined";
    char row[180] = {};
    snprintf(row, sizeof(row),
             "<p>%s<br>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X"
             "<br>NWK: 0x%04X<br>State: %s</p>",
             added ? "Added to SUPLA" : "Zigbee device without SUPLA channel",
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
             device.nwk, state);
    sender->send(row);
    for (uint8_t j = 0; j < ZigbeeBridge::deviceCount(); ++j) {
      ZigbeeBridge::DeviceInfo saved = {};
      if (!ZigbeeBridge::getDevice(j, &saved) ||
          memcmp(saved.ieee, device.ieee, sizeof(device.ieee)) != 0)
        continue;
      char reading[130] = {};
      snprintf(reading, sizeof(reading), "<p>Endpoint %u, SUPLA channel %u (%s)</p>",
               saved.endpoint, saved.channel, measurementName(saved.measurementType));
      sender->send(reading);
      if (saved.hasTemperature) {
        snprintf(reading, sizeof(reading), "<p>Temperature: %.2f &deg;C</p>", saved.temperature);
        sender->send(reading);
      }
      if (saved.hasHumidity) {
        snprintf(reading, sizeof(reading), "<p>Humidity: %.1f %%</p>", saved.humidity);
        sender->send(reading);
      }
      if (!saved.hasTemperature && !saved.hasHumidity)
        Supla::sendFlash(sender, PSTR("<p>Waiting for a measurement since gateway start.</p>"));
    }
  }
  ZigbeeBridge::DiscoveredDevice discovered = {};
  if (ZigbeeBridge::getDiscoveredDevice(&discovered)) {
    char row[320] = {};
    snprintf(row, sizeof(row),
             "<h4>Last detected: %s Zigbee device</h4>"
             "<p>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X; endpoint: %u<br>"
             "Manufacturer: %s<br>Model: %s</p>",
             discovered.recognized ? "Recognized" : "Unknown",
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
      if (!wizardStep) {
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='configure'>Configure</button></form>"));
      } else if (wizardStep == 1) {
        Supla::sendFlash(sender, PSTR("<h4>Step 1: Measurement</h4>"
                                      "<form method='post' action='/zigbee'>"
                                      "<button name='zbAction' value='type:1'>Temperature</button> "
                                      "<button name='zbAction' value='type:2'>Temperature + humidity</button> "
                                      "<button name='zbAction' value='type:3'>Humidity</button></form>"));
      } else {
        Supla::sendFlash(sender, PSTR("<h4>Step 2: Sources and formats</h4>"));
        sender->send(measurementName(measurementType));
        Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                      "<input type='hidden' name='zbAction' value='save'>"));
        if (measurementType != ZigbeeBridge::MeasurementType::Humidity)
          sendSource(sender, "Temperature", "temp", discovered);
        if (measurementType != ZigbeeBridge::MeasurementType::Temperature)
          sendSource(sender, "Humidity", "humi", discovered);
        Supla::sendFlash(sender, PSTR("<button type='submit'>Save profile and add to SUPLA</button></form>"
                                      "<script>function zbPreview(id){"
                                      "var s=document.getElementById(id+'Dp'),d=document.getElementById(id+'Div'),p=document.getElementById(id+'Preview');"
                                      "if(!s||!d||!p)return;"
                                      "if(s.value==='0'){p.textContent='Select a source';return;}"
                                      "var raw=Number(s.options[s.selectedIndex].getAttribute('data-raw'));"
                                      "var v=raw/Number(d.value);"
                                      "p.textContent=raw+' -> '+v.toFixed(d.value==='1'?0:d.value==='10'?1:2)+(id==='temp'?' '+String.fromCharCode(176)+'C':' %');"
                                      "}</script>"));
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
    Supla::sendFlash(sender, PSTR("</details>"));
  } else {
    Supla::sendFlash(sender, PSTR("<p>No Zigbee device detected since gateway start. Open pairing and reset the sensor, then refresh this page.</p>"));
  }
  if (!ZigbeeBridge::deviceCount()) {
    Supla::sendFlash(sender, PSTR("<p>No saved Zigbee devices.</p>"));
    Supla::sendFlash(sender, PSTR("</div>"));
    return;
  }

  Supla::sendFlash(sender, PSTR("<style>.zigbee-saved{width:100%;border-collapse:collapse}"
                                ".zigbee-saved th,.zigbee-saved td{border-bottom:1px solid #fff;padding:8px 6px;text-align:left}</style>"
                                "<table class='zigbee-saved'><tr><th>IEEE</th><th>Endpoint</th><th>Measurement</th><th>SUPLA channel</th><th></th></tr>"));
  for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
    ZigbeeBridge::DeviceInfo device = {};
    if (!ZigbeeBridge::getDevice(i, &device)) continue;
    char row[320] = {};
    snprintf(row, sizeof(row),
             "<tr><td>%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X</td>"
             "<td>%u</td><td>%s</td><td>%u</td><td>"
             "<form method='post' action='/zigbee'>"
             "<button type='submit' name='zbAction' "
             "value='remove:%02X%02X%02X%02X%02X%02X%02X%02X:%02X' "
             "onclick=\"return confirm('Remove this device?')\">Remove</button>"
             "</form></td></tr>",
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
             device.endpoint, measurementName(device.measurementType), device.channel,
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
             device.endpoint);
    sender->send(row);
  }
  Supla::sendFlash(sender, PSTR("</table><p>The gateway restarts after adding a new SUPLA channel or removing a device. Removed channels remain available for reuse.</p>"));
  Supla::sendFlash(sender, PSTR("</div>"));
}

bool ZigbeeParameter::handleResponse(const char *key, const char *value) {
  if (!key || !value) return false;
  if (strcmp(key, "tempDp") == 0) { temperature.dp = parseByte(value); return true; }
  if (strcmp(key, "tempDiv") == 0) { temperature.divisor = parseByte(value); return true; }
  if (strcmp(key, "humiDp") == 0) { humidity.dp = parseByte(value); return true; }
  if (strcmp(key, "humiDiv") == 0) { humidity.divisor = parseByte(value); return true; }
  if (strcmp(key, "zbAction") != 0) return false;
  if (strcmp(value, "configure") == 0) {
    ZigbeeBridge::DiscoveredDevice device = {};
    if (ZigbeeBridge::getDiscoveredDevice(&device) && !device.recognized) {
      memcpy(wizardIeee, device.ieee, sizeof(wizardIeee));
      wizardStep = 1;
      temperature = {};
      humidity = {};
    }
    return true;
  }
  if (strncmp(value, "type:", 5) == 0 && value[5] >= '1' &&
      value[5] <= '3' && !value[6] && wizardStep == 1) {
    measurementType = static_cast<ZigbeeBridge::MeasurementType>(value[5] - '0');
    wizardStep = 2;
    temperature = {};
    humidity = {};
    return true;
  }
  if (strcmp(value, "save") == 0 && wizardStep == 2) {
    saveRequested = true;
    return true;
  }
  if (strcmp(value, "cancel") == 0) { wizardStep = 0; return true; }
  if (strcmp(value, "pair") == 0) {
    if (ZigbeeBridge::openPairing())
      WebMessage::success("Zigbee pairing open for 180 seconds");
    else
      WebMessage::error("Coordinator unavailable");
    return true;
  }
  uint8_t ieee[8] = {};
  uint8_t endpoint = 0;
  if (parseDevice(value, "add:", ieee, &endpoint)) {
    if (ZigbeeBridge::addDiscovered(ieee, endpoint))
      WebMessage::success("Zigbee device added. Restarting.", true, "/zigbee");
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
  if (!saveRequested) return;
  saveRequested = false;
  ZigbeeBridge::DiscoveredDevice device = {};
  if (ZigbeeBridge::getDiscoveredDevice(&device) &&
      memcmp(wizardIeee, device.ieee, sizeof(wizardIeee)) == 0 &&
      ZigbeeBridge::configureDiscovered(measurementType, temperature, humidity)) {
    wizardStep = 0;
    WebMessage::success("Zigbee profile saved; device may restart");
  } else {
    WebMessage::error("Invalid mapping or no free SUPLA channel");
  }
}

}  // namespace Html
}  // namespace Supla

#endif
