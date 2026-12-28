// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-FileCopyrightText: 2026 Goral64
// SPDX-License-Identifier: GPL-2.0-or-later

#include "device_info.h"
#include "../language/language.h"
#include "../network/flash_web.h"

#include <SuplaDevice.h>
#include <supla/device/register_device.h>
#include <supla/network/network.h>
#include <supla/network/web_sender.h>
#include <supla/tools.h>
#include <string.h>

namespace Supla {
namespace Html {

void CustomDeviceInfo::send(Supla::WebSender *sender) {
  const bool configMode = SuplaDevice.getCurrentStatus() == STATUS_CONFIG_MODE;
  sender->tag("h1").body(Supla::RegisterDevice::getName());

  auto span = sender->tag("span");
  span.close();
  const bool hasLog = sdc && sdc->prepareLastStateLog();
  if (hasLog || configMode) {
    Supla::sendFlash(sender, configMode ? PSTR("LAST STATE: ") : PSTR(S_LAST_STATE ": "));

    bool firstElement = true;
    while (char *lastState = hasLog ? sdc->getLastStateLog() : nullptr) {
      if (!firstElement) {
        sender->send(", ");
      }
      firstElement = false;

      sender->sendSafe(lastState);
    }
    if (configMode && firstElement) Supla::sendFlash(sender, PSTR("Config mode"));
  }

  sender->voidTag("br").finish();
  Supla::sendFlash(sender, configMode ? PSTR("Firmware: ") : PSTR(S_FIRMWARE ": "));
  sender->send(Supla::RegisterDevice::getSoftVer());
  sender->voidTag("br").finish();
  sender->send("GUID: ");

  char buf[512] = {};
  generateHexString(Supla::RegisterDevice::getGUID(), buf, SUPLA_GUID_SIZE);
  sender->send(buf);
  uint8_t mac[6] = {};
  if (Supla::Network::GetMainMacAddr(mac)) {
    sender->voidTag("br").finish();
    sender->send("MAC: ");
    generateHexString(mac, buf, 6, ':');
    sender->send(buf);
  }

  span.end();

  auto span2 = sender->tag("span");
  span2.close();
  if (Supla::Network::GetNetIntfCount() > 1) {
    for (auto net = Supla::Network::FirstInstance(); net;
         net = net->NextInstance(net)) {
      uint8_t curMac[6] = {};
      if (net->getMacAddr(curMac) && memcmp(curMac, mac, 6) != 0) {
        generateHexString(curMac, buf, 6, ':');
        sender->voidTag("br").finish();
        sender->sendSafe(net->getIntfName());
        sender->send(" MAC: ");
        sender->send(buf);
      }
    }
  }
  sender->voidTag("br").finish();
  Supla::sendFlash(sender, PSTR(S_UPTIME ": "));
  sender->send(sdc->uptime.getUptime());
  sender->send(" s");
  span2.end();
}

}  // namespace Html
}  // namespace Supla
