// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "output_startup.h"

#include "device_config.h"
#include "storage.h"
#include "../io_expander/io_expander.h"
#include "../html/web_message.h"
#include "../language/language.h"
#include "../network/flash_web.h"
#include <supla-common/proto.h>
#include <stdlib.h>
#include <string.h>

static_assert(((BUTTON_TYPE_MASK | BUTTON_FUNCTION_MASK | BUTTON_CONFIG_DISABLED) &
               0x40) == 0, "Startup marker overlaps legacy button settings");

namespace OutputStartup {
namespace {
uint8_t *settings(uint8_t channel) {
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    auto &c = config.channels[i];
    if (c.gpio < 0 || c.suplaChannelNumber != channel) continue;
    const auto type = channelBase(c.type);
    if (type == CHANNEL_RELAY ||
        (type >= CHANNEL_RGB_R && type <= CHANNEL_RGB_B) ||
        type == CHANNEL_CCT_WARM || type == CHANNEL_CCT_COLD)
      return &c.buttonType;
  }
#ifdef SUPLA_IO_EXPANDER
  return Supla::IoExpander::getOutputFlags(channel);
#else
  return nullptr;
#endif
}
}  // namespace

Mode get(uint8_t channel) {
  const auto *flags = settings(channel);
  if (!flags || !(*flags & 0x40)) return Restore;
  return (*flags & 0x80) ? On : Off;
}

bool hasOutputs() {
  for (uint8_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel)
    if (settings(channel)) return true;
  return false;
}

void send(Supla::WebSender *sender, uint8_t channel) {
  char name[16];
  snprintf(name, sizeof(name), "startup%u", channel);
  const Mode mode = get(channel);
  labeledFieldP(sender, name, PSTR(S_STARTUP_STATE), [&]() {
    sender->selectInput(name, name, [&]() {
      sender->selectOption(Off, "OFF", mode == Off);
      sender->selectOption(On, "ON", mode == On);
      selectOptionP(sender, Restore, PSTR(S_RESTORE), mode == Restore);
    });
  }, "form-field");
}

void send(Supla::WebSender *sender) {
  for (uint8_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    if (!settings(channel)) continue;
#ifdef SUPLA_IO_EXPANDER
    if (Supla::IoExpander::getOutputFlags(channel)) continue;
#endif
    bool localRelay = false;
    for (uint8_t i = 0; i < config.channelCount; ++i)
      if (config.channels[i].suplaChannelNumber == channel &&
          channelBase(config.channels[i].type) == CHANNEL_RELAY) localRelay = true;
    if (localRelay) continue;
    char title[32];
    SUPLA_WEB_SNPRINTF(title, sizeof(title), S_CHANNEL_NUM_FMT, channel);
    sender->tag("h4").body(title);
    send(sender, channel);
  }
}

bool handle(const char *key, const char *value) {
  if (strncmp(key, "startup", 7) != 0) return false;
  char *end = nullptr;
  const long channel = strtol(key + 7, &end, 10);
  if (end == key + 7 || *end || channel < 0 || channel >= SUPLA_CHANNELMAXCOUNT ||
      !settings(channel)) {
    WebMessage::error(PSTR(S_ERR_STARTUP_CHANNEL));
    return true;
  }
  const long mode = strtol(value, &end, 10);
  if (end == value || *end || mode < Restore || mode > On) {
    WebMessage::error(PSTR(S_ERR_STARTUP_MODE));
    return true;
  }
  auto *flags = settings(channel);
  const uint8_t encoded = mode == On ? CHANNEL_STARTUP_MASK : mode == Off ? 0x40 : 0;
  const uint8_t updated = (*flags & ~CHANNEL_STARTUP_MASK) | encoded;
  if (*flags == updated) return true;
#ifdef SUPLA_IO_EXPANDER
  const uint8_t previous = *flags;
#endif
  *flags = updated;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    if (flags != &config.channels[i].buttonType) continue;
    saveChannels();
    return true;
  }
#ifdef SUPLA_IO_EXPANDER
  if (!Supla::IoExpander::saveOutputParameters()) {
    *flags = previous;
    WebMessage::error(PSTR(S_ERR_STARTUP_SAVE));
  }
#endif
  return true;
}
}  // namespace OutputStartup
