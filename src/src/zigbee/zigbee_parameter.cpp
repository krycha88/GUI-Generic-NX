#include "zigbee_parameter.h"

#ifdef SUPLA_ZIGBEE

#include "zigbee_bridge.h"
#include "../html/web_message.h"
#include "../network/flash_web.h"

#include <cstring>
#include <cstdio>

namespace {
int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

bool parseDevice(const char *value, uint8_t ieee[8], uint8_t *endpoint) {
  if (!value || strncmp(value, "remove:", 7) != 0 || strlen(value) != 26 ||
      value[23] != ':')
    return false;
  for (uint8_t i = 0; i < 8; ++i) {
    const int high = hexDigit(value[7 + 2 * i]);
    const int low = hexDigit(value[8 + 2 * i]);
    if (high < 0 || low < 0) return false;
    ieee[7 - i] = (high << 4) | low;
  }
  const int high = hexDigit(value[24]);
  const int low = hexDigit(value[25]);
  if (high < 0 || low < 0) return false;
  *endpoint = (high << 4) | low;
  return *endpoint != 0;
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
  Supla::sendFlash(sender, PSTR("<h3>Zigbee devices</h3>"));
  if (!ZigbeeBridge::isReady()) {
    Supla::sendFlash(sender, PSTR("<p>Coordinator unavailable. Connect Wi-Fi and SUPLA first.</p>"));
  } else if (ZigbeeBridge::isPairingOpen()) {
    Supla::sendFlash(sender, PSTR("<p>Pairing is open for up to 180 seconds.</p>"));
  }

  Supla::sendFlash(sender, PSTR("<form method='post' action='/zigbee'>"
                                "<button type='submit' name='zbAction' value='pair'>Pair new device (180 s)</button>"
                                "</form>"));
  ZigbeeBridge::DiscoveredDevice discovered = {};
  if (ZigbeeBridge::getDiscoveredDevice(&discovered)) {
    char row[270] = {};
    snprintf(row, sizeof(row),
             "<h4>Last detected Zigbee device</h4>"
             "<p>IEEE: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X; endpoint: %u<br>"
             "Manufacturer: %s<br>Model: %s</p>",
             discovered.ieee[7], discovered.ieee[6], discovered.ieee[5],
             discovered.ieee[4], discovered.ieee[3], discovered.ieee[2],
             discovered.ieee[1], discovered.ieee[0], discovered.endpoint,
             discovered.manufacturer[0] ? discovered.manufacturer : "waiting for response",
             discovered.model[0] ? discovered.model : "waiting for response");
    sender->send(row);
  } else {
    Supla::sendFlash(sender, PSTR("<p>No Zigbee device detected since gateway start. Open pairing and reset the sensor, then refresh this page.</p>"));
  }
  if (!ZigbeeBridge::deviceCount()) {
    Supla::sendFlash(sender, PSTR("<p>No saved Zigbee devices.</p>"));
    return;
  }

  Supla::sendFlash(sender, PSTR("<table><tr><th>IEEE</th><th>Endpoint</th><th>SUPLA channel</th><th></th></tr>"));
  for (uint8_t i = 0; i < ZigbeeBridge::deviceCount(); ++i) {
    ZigbeeBridge::DeviceInfo device = {};
    if (!ZigbeeBridge::getDevice(i, &device)) continue;
    char row[320] = {};
    snprintf(row, sizeof(row),
             "<tr><td>%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X</td>"
             "<td>%u</td><td>%u</td><td>"
             "<form method='post' action='/zigbee'>"
             "<button type='submit' name='zbAction' "
             "value='remove:%02X%02X%02X%02X%02X%02X%02X%02X:%02X' "
             "onclick=\"return confirm('Remove this device?')\">Remove</button>"
             "</form></td></tr>",
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
             device.endpoint, device.channel,
             device.ieee[7], device.ieee[6], device.ieee[5], device.ieee[4],
             device.ieee[3], device.ieee[2], device.ieee[1], device.ieee[0],
             device.endpoint);
    sender->send(row);
  }
  Supla::sendFlash(sender, PSTR("</table><p>The gateway restarts after adding a new SUPLA channel or removing a device. Removed channels remain available for reuse.</p>"));
}

bool ZigbeeParameter::handleResponse(const char *key, const char *value) {
  if (!key || strcmp(key, "zbAction") != 0 || !value) return false;
  if (strcmp(value, "pair") == 0) {
    if (ZigbeeBridge::openPairing())
      WebMessage::success("Zigbee pairing open for 180 seconds");
    else
      WebMessage::error("Coordinator unavailable or no free channel");
    return true;
  }
  uint8_t ieee[8] = {};
  uint8_t endpoint = 0;
  if (parseDevice(value, ieee, &endpoint) &&
      ZigbeeBridge::removeDevice(ieee, endpoint))
    WebMessage::success("Zigbee device removed. Restarting.", true, "/zigbee");
  else
    WebMessage::error("Could not remove Zigbee device");
  return true;
}

}  // namespace Html
}  // namespace Supla

#endif
