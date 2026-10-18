// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lan_rmii.h"

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_RMII)
#include <supla/storage/storage.h>
#include <driver/gpio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "../device/device_config.h"
#include "../html/web_message.h"
#include "flash_web.h"

namespace Supla {
namespace Lan {
namespace {
constexpr char kKey[] = "lan_rmii";
Settings active;
Settings planned;
const eth_clock_mode_t clocks[] = {
    ETH_CLOCK_GPIO0_IN, ETH_CLOCK_GPIO0_OUT,
    ETH_CLOCK_GPIO16_OUT, ETH_CLOCK_GPIO17_OUT};
bool outputPin(int gpio) {
  return gpio >= 0 && gpio <= 33 && GPIO_IS_VALID_OUTPUT_GPIO(gpio) &&
         !(gpio >= 6 && gpio <= 11);
}
}

bool valid(const Settings &s) {
  if (s.version != 1 || s.address < 0 || s.address > 31 || s.clock > 3 ||
      !outputPin(s.mdc) || !outputPin(s.mdio) || s.mdc == s.mdio ||
      (s.power != -1 && !outputPin(s.power))) return false;
  const int clockPin = s.clock == 2 ? 16 : s.clock == 3 ? 17 : 0;
  const int fixed[] = {19, 21, 22, 25, 26, 27, clockPin};
  for (int pin : fixed) {
    if (s.mdc == pin || s.mdio == pin || s.power == pin) return false;
  }
  return s.power == -1 || (s.power != s.mdc && s.power != s.mdio);
}

Settings load() {
  Settings settings;
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg && cfg->getBlobSize(kKey) == sizeof(settings)) {
    Settings stored;
    if (cfg->getBlob(kKey, reinterpret_cast<char *>(&stored), sizeof(stored)) &&
        valid(stored)) settings = stored;
  }
  return settings;
}

bool save(const Settings &settings) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !valid(settings)) return false;
  const Settings defaults;
  bool result = true;
  if (memcmp(&settings, &defaults, sizeof(settings)) == 0) {
    if (cfg->getBlobSize(kKey) >= 0) result = cfg->eraseKey(kKey);
  } else {
    result = cfg->setBlob(kKey, reinterpret_cast<const char *>(&settings), sizeof(settings));
  }
  if (result) {
    planned = settings;
    cfg->saveWithDelay(1000);
  }
  return result;
}

void loadRuntime() {
  active = load();
  planned = active;
}

const char *pinFunction(int gpio, const Settings &s) {
  if (gpio < 0) return nullptr;
  if (gpio == s.mdc) return "LAN RMII MDC";
  if (gpio == s.mdio) return "LAN RMII MDIO";
  if (gpio == s.power) return "LAN RMII POWER";
  const int clockPin = s.clock == 2 ? 16 : s.clock == 3 ? 17 : 0;
  if (gpio == clockPin) return "LAN RMII REF_CLK";
  switch (gpio) {
    case 19: return "LAN RMII TXD0";
    case 22: return "LAN RMII TXD1";
    case 21: return "LAN RMII TX_EN";
    case 25: return "LAN RMII RXD0";
    case 26: return "LAN RMII RXD1";
    case 27: return "LAN RMII CRS_DV";
  }
  return nullptr;
}

const char *pinFunction(int gpio) {
  const char *function = pinFunction(gpio, active);
  return function ? function : pinFunction(gpio, planned);
}

bool parseTemplate(const char *json, Settings *settings, bool *present) {
  const char *start = nullptr;
  for (const char *key = json; (key = strstr(key, "\"LAN\"")); key += 5) {
    const char *colon = key + 5;
    colon += strspn(colon, " \t\r\n");
    if (*colon != ':') continue;
    if (start) return false;
    start = colon + 1;
  }
  *present = start != nullptr;
  if (!start) return true;
  start += strspn(start, " \t\r\n");
  if (*start++ != '[') return false;
  long values[6];
  for (size_t i = 0; i < 6; ++i) {
    errno = 0;
    char *end = nullptr;
    values[i] = strtol(start, &end, 10);
    if (errno || end == start || values[i] < -1 || values[i] > 33) return false;
    start = end + strspn(end, " \t\r\n");
    if (*start++ != (i == 5 ? ']' : ',')) return false;
  }
  start += strspn(start, " \t\r\n");
  if (*start != ',' && *start != '}') return false;
  settings->version = values[0];
  settings->address = values[1];
  settings->power = values[2];
  settings->mdc = values[3];
  settings->mdio = values[4];
  settings->clock = values[5];
  return valid(*settings);
}

void sendTemplate(Supla::WebSender *sender) {
  const auto s = load();
  char json[64];
  snprintf(json, sizeof(json), ",\"LAN\":[1,%d,%d,%d,%d,%u]",
           s.address, s.power, s.mdc, s.mdio, s.clock);
  sender->send(json);
}

void Ethernet::setup() {
  if (!initDone) {
    const auto &s = active;
    ethAddress = s.address;
    powerPin = s.power;
    mdcPin = s.mdc;
    mdioPin = s.mdio;
    clkMode = clocks[s.clock];
  }
  ESPETH::setup();
}
}

namespace Html {
void LanEthernetParameters::sendHardware(Supla::WebSender *sender) {
  const auto s = Supla::Lan::load();
  sender->tag("h3").body("Ethernet hardware");
  sender->tag("p").body("Select a board preset or adjust its settings. Save and restart to apply.");
  sender->labeledField("lan_preset", "Board preset", [&]() {
    sender->selectTag(nullptr, "lan_preset").attr("onchange",
        "var p=[[0,-1,23,18,0],[1,16,23,18,0],[0,5,23,18,0]][this.value];"
        "if(p){['lan_addr','lan_power','lan_mdc','lan_mdio','lan_clock'].forEach("
        "function(k,i){document.getElementById(k).value=p[i];});}").body([&]() {
      sender->selectOption("custom", "Current / Custom", true);
      sender->selectOption(0, "LAN8720");
      sender->selectOption(1, "WT32-ETH01");
      sender->selectOption(2, "LAN8710A");
    });
  });
  const char *names[] = {"lan_addr", "lan_power", "lan_mdc", "lan_mdio"};
  const char *labels[] = {"PHY address", "POWER GPIO (-1: disabled)", "MDC GPIO", "MDIO GPIO"};
  const int values[] = {s.address, s.power, s.mdc, s.mdio};
  for (size_t i = 0; i < 4; ++i) {
    sender->labeledField(names[i], labels[i], [&]() {
      sender->voidTag("input").attr("type", "number")
          .attr("name", names[i]).attr("id", names[i])
          .attr("min", i == 1 ? -1 : 0).attr("max", i == 0 ? 31 : 33)
          .attr("value", values[i]).attrIf("required", true).finish();
    });
  }
  sender->labeledField("lan_clock", "Clock (50 MHz)", [&]() {
    sender->selectInput("lan_clock", "lan_clock", [&]() {
      sender->selectOption(0, "GPIO0 - external input", s.clock == 0);
      sender->selectOption(1, "GPIO0 - output", s.clock == 1);
      sender->selectOption(2, "GPIO16 - output", s.clock == 2);
      sender->selectOption(3, "GPIO17 - output", s.clock == 3);
    });
  });
  sender->tag("p").body("For ESP32-PoE with PHY_PWR on GPIO12, set POWER to 12. "
                        "Use the PHY address and clock specified by the board.");
  sender->tag("p").body("POWER controls PHY power; separate reset and polarity are not configurable. "
                        "LAN8710A requires hardware verification.");
}

void LanEthernetParameters::send(Supla::WebSender *sender) {
  sendHardware(sender);
  sender->tag("h3").body("Ethernet network");
  EthernetParameters::send(sender);
}

bool LanEthernetParameters::handleResponse(const char *key, const char *value) {
  const char *names[] = {"lan_addr", "lan_power", "lan_mdc", "lan_mdio", "lan_clock"};
  for (size_t i = 0; i < 5; ++i) {
    if (strcmp(key, names[i]) != 0) continue;
    errno = 0;
    char *end = nullptr;
    const long number = strtol(value, &end, 10);
    if (errno || end == value || *end || number < -1 || number > 33 ||
        (fields & (1u << i))) invalid = true;
    else {
      switch (i) {
        case 0: pending.address = number; break;
        case 1: pending.power = number; break;
        case 2: pending.mdc = number; break;
        case 3: pending.mdio = number; break;
        case 4: pending.clock = number; break;
      }
    }
    fields |= 1u << i;
    return true;
  }
  return EthernetParameters::handleResponse(key, value);
}

void LanEthernetParameters::onProcessingEnd() {
  if (fields) {
    if (fields != 31 || invalid || !Supla::Lan::valid(pending)) {
      WebMessage::error("Invalid or conflicting Ethernet hardware settings");
    } else {
      bool conflict = false;
      for (uint8_t i = 0; i < config.channelCount; ++i) {
        if (Supla::Lan::pinFunction(config.channels[i].gpio, pending)) conflict = true;
      }
      if (conflict) WebMessage::error("Ethernet GPIO is already assigned to a channel");
      else if (!Supla::Lan::save(pending)) WebMessage::error("Could not save Ethernet settings");
      else WebMessage::success("Ethernet settings saved. Restart to apply");
    }
  }
  fields = 0;
  invalid = false;
  EthernetParameters::onProcessingEnd();
}
}
}
#endif
