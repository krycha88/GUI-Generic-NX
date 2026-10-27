// SPDX-FileCopyrightText: 2026 Goral64
// SPDX-License-Identifier: GPL-3.0-or-later

#include "suplan_links.h"
#include "../language/language.h"
#ifdef SUPLA_SUPLAN
#include "../network/custom_html_element.h"
#include "../network/flash_web.h"
#include "../html/web_message.h"
#include "../device/channel_manager.h"
#ifdef SUPLA_VIRTUAL_RELAY
#include "../device/virtual_relays.h"
#endif
#include <supla/channels/remote_channel.h>
#include <supla/channels/server_remote_channel.h>
#include <supla/condition.h>
#include <supla/control/relay.h>
#include <supla/element.h>
#include <supla/events.h>
#include <supla/actions.h>
#include <supla/log_wrapper.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

extern ChannelManager cm;

namespace SupLanLinks {

#ifdef ARDUINO_ARCH_ESP8266
constexpr uint8_t SlotCount = 4;
#else
constexpr uint8_t SlotCount = 8;
#endif
constexpr char Key[] = "sl";
constexpr uint8_t NoChannel = 0xFF;

enum Mode : uint8_t { Off, TempToRelay, ActionToRelay, RelayToRemote, ServerTempToRelay };

// ServerTempToRelay reads the channel through the server connection (Server Stream)
static bool isTemp(uint8_t mode) { return mode == TempToRelay || mode == ServerTempToRelay; }

// Stored as a variable-length blob, only configured links
struct __attribute__((packed)) Link {
  uint32_t id;
  uint8_t mode;
  uint8_t channel;
  int16_t on;   // 0.1 °C
  int16_t off;  // 0.1 °C
};
static_assert(sizeof(Link) == 10, "SupLAN link record size changed");

// Commands are best effort, so the remote relay is also compared with the
// local one periodically and corrected when they differ
class RemoteRelayCommand : public Supla::ActionHandler, public Supla::Element {
 public:
  RemoteRelayCommand(Supla::ChannelHandle *remote, Supla::Control::Relay *relay)
      : remote(remote), relay(relay) {}
  void handleAction(int event, int action) override {
    (void)event;
    lastCheck = millis();
    send(action == Supla::TURN_ON);
  }
  void iterateAlways() override {
    if (millis() - lastCheck < SyncInterval) return;
    lastCheck = millis();
    bool remoteOn = false;
    if (!remote->state().getValueBool(&remoteOn)) return;
    const bool localOn = relay->isOn();
    if (remoteOn == localOn) return;
    SUPLA_LOG_INFO("SupLAN: remote relay %lu out of sync, sending %d",
                   static_cast<unsigned long>(remote->channelId()), localOn);
    send(localOn);
  }

 private:
  static constexpr uint32_t SyncInterval = 3000;
  void send(bool on) {
    uint8_t value[8] = {};
    value[0] = on ? 1 : 0;
    if (!remote->setValue(value))
      SUPLA_LOG_WARNING("SupLAN: remote relay %lu command rejected",
                        static_cast<unsigned long>(remote->channelId()));
  }
  Supla::ChannelHandle *remote;
  Supla::Control::Relay *relay;
  uint32_t lastCheck = 0;
};

static Link links[SlotCount];
static uint8_t linkCount = 0;
static Supla::ChannelHandle *handles[SlotCount] = {};
static bool restartRequired = false;

static bool validLink(const Link &l) {
  return l.id && l.mode >= TempToRelay && l.mode <= ServerTempToRelay &&
         (isTemp(l.mode) || l.channel != NoChannel) &&
         (!isTemp(l.mode) || l.on <= l.off);
}

static void load() {
  linkCount = 0;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  const int size = cfg->getBlobSize(Key);
  if (size <= 0 || size % sizeof(Link) || size > static_cast<int>(sizeof(links))) return;
  if (!cfg->getBlob(Key, reinterpret_cast<char *>(links), size)) return;
  const uint8_t count = size / sizeof(Link);
  for (uint8_t i = 0; i < count; i++)
    if (!validLink(links[i])) return;
  linkCount = count;
}

static Supla::Control::Relay *findRelay(uint8_t channel) {
#ifdef SUPLA_RELAY
  auto relay = cm.relays.find(channel);
  if (relay != cm.relays.end() && relay->second.ptr) return relay->second.ptr;
#endif
#ifdef SUPLA_VIRTUAL_RELAY
  if (VirtualRelays::isChannelUsed(channel))
    return static_cast<Supla::Control::Relay *>(Supla::Element::getElementByChannelNumber(channel));
#endif
  (void)channel;
  return nullptr;
}

// Temperatures are entered with at most one decimal place
static bool parseTenths(const char *value, int16_t &out) {
  bool negative = *value == '-';
  if (negative) value++;
  if (!*value) return false;
  long whole = 0;
  int tenths = 0;
  for (; *value && *value != '.' && *value != ','; value++) {
    if (*value < '0' || *value > '9') return false;
    whole = whole * 10 + (*value - '0');
    if (whole > 1000) return false;
  }
  if (*value) {
    value++;
    if (*value < '0' || *value > '9' || value[1]) return false;
    tenths = *value - '0';
  }
  long result = whole * 10 + tenths;
  out = static_cast<int16_t>(negative ? -result : result);
  return true;
}

class Page : public Supla::CustomHtmlElement {
 public:
  Page() : CustomHtmlElement("/suplan", Supla::HTML_SECTION_BUTTON_AFTER) {}
  MenuGroup getMenuGroup() const override { return MenuGroup::Integrations; }
  void send(Supla::WebSender *sender) override {
    sender->tag("a").attr("href", getUrl()).attr("class", "wide-link").body(flashText(sender, PSTR(S_SUPLAN)));
  }
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  void sendRelayOptions(Supla::WebSender *sender, uint8_t selected, bool allowNone);
  void sendStatus(Supla::WebSender *sender, uint8_t slot);
  Link pending[SlotCount] = {};
  bool editing = false;
  bool invalid = false;
};

void Page::sendRelayOptions(Supla::WebSender *sender, uint8_t selected, bool allowNone) {
  if (allowNone) selectOptionP(sender, NoChannel, PSTR("-"), selected == NoChannel);
  for (uint16_t ch = 0; ch < SUPLA_CHANNELMAXCOUNT; ch++)
    if (findRelay(ch)) sender->selectOption(ch, ch, ch == selected);
}

void Page::sendStatus(Supla::WebSender *sender, uint8_t slot) {
  Supla::sendFlash(sender, PSTR("<p>" S_STATUS ": "));
  if (restartRequired || slot >= linkCount || !handles[slot]) {
    sender->send(restartRequired ? S_RESTART_REQUIRED_SHORT : "-");
  } else {
    sender->send(Supla::channelAccessStatusName(handles[slot]->accessStatus()));
    if (isTemp(links[slot].mode)) {
      auto state = handles[slot]->state();
      if (state.available()) {
        char text[24];
        snprintf(text, sizeof(text), " / %.1f °C", state.temperature());
        sender->send(text);
      }
    }
  }
  Supla::sendFlash(sender, PSTR("</p>"));
}

void Page::sendCustom(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<div class='box'><h3>" S_SUPLAN "</h3><p>" S_SL_HINT "</p></div>"));
  WebMessage::sendRestartButton(sender);
  Link stored[SlotCount] = {};
  memcpy(stored, links, sizeof(Link) * linkCount);
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/suplan").close();
  for (uint8_t i = 0; i < SlotCount; i++) {
    const Link &l = stored[i];
    const bool used = i < linkCount;
    char key[12], label[40];
    Supla::sendFlash(sender, PSTR("<div class='box'>"));
    SUPLA_WEB_SNPRINTF(label, sizeof(label), S_SL_LINK_FMT, i + 1);
    sender->tag("h3").body(label);
    snprintf(key, sizeof(key), "sl%u_mode", i);
    labeledFieldP(sender, key, PSTR(S_SL_MODE), [&]() {
      sender->selectInput(key, key, [&]() {
        selectOptionP(sender, Off, PSTR(S_SL_MODE_OFF), !used);
        selectOptionP(sender, TempToRelay, PSTR(S_SL_MODE_TEMP), used && l.mode == TempToRelay);
        selectOptionP(sender, ActionToRelay, PSTR(S_SL_MODE_ACTION), used && l.mode == ActionToRelay);
        selectOptionP(sender, RelayToRemote, PSTR(S_SL_MODE_RELAY), used && l.mode == RelayToRemote);
        selectOptionP(sender, ServerTempToRelay, PSTR(S_SL_MODE_SERVER_TEMP), used && l.mode == ServerTempToRelay);
      });
    });
    snprintf(key, sizeof(key), "sl%u_id", i);
    labeledFieldP(sender, key, PSTR(S_SL_CHANNEL_ID), [&]() {
      sender->numberInput(key, key, {0, 99999999, used ? static_cast<int>(l.id) : 0, 1});
    });
    snprintf(key, sizeof(key), "sl%u_ch", i);
    labeledFieldP(sender, key, PSTR(S_SL_LOCAL_RELAY), [&]() {
      sender->selectInput(key, key, [&]() { sendRelayOptions(sender, used ? l.channel : NoChannel, true); });
    });
    snprintf(key, sizeof(key), "sl%u_on", i);
    labeledFieldP(sender, key, PSTR(S_SL_ON_BELOW), [&]() {
      sender->numberInput(key, key, {Supla::fixed(-1000, 0), Supla::fixed(1000, 0),
                                     Supla::fixed(used ? l.on : 200, 1), Supla::fixed(1, 1)});
    });
    snprintf(key, sizeof(key), "sl%u_off", i);
    labeledFieldP(sender, key, PSTR(S_SL_OFF_ABOVE), [&]() {
      sender->numberInput(key, key, {Supla::fixed(-1000, 0), Supla::fixed(1000, 0),
                                     Supla::fixed(used ? l.off : 220, 1), Supla::fixed(1, 1)});
    });
    if (used) sendStatus(sender, i);
    Supla::sendFlash(sender, PSTR("</div>"));
  }
  sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
  form.end();
}

bool Page::handleResponse(const char *key, const char *value) {
  if (strncmp(key, "sl", 2) || key[2] < '0' || key[2] >= '0' + SlotCount || key[3] != '_') return false;
  if (!editing) {
    editing = true;
    invalid = false;
    memset(pending, 0, sizeof(pending));
  }
  Link &l = pending[key[2] - '0'];
  const char *field = key + 4;
  if (!strcmp(field, "on") || !strcmp(field, "off")) {
    int16_t tenths = 0;
    if (!parseTenths(value, tenths)) invalid = true;
    else if (field[1] == 'n') l.on = tenths;
    else l.off = tenths;
    return true;
  }
  char *end = nullptr;
  unsigned long n = strtoul(value, &end, 10);
  if (!*value || *end) { invalid = true; return true; }
  if (!strcmp(field, "mode")) {
    if (n > ServerTempToRelay) invalid = true;
    else l.mode = n;
  } else if (!strcmp(field, "id")) {
    if (n > 99999999UL) invalid = true;
    else l.id = n;
  } else if (!strcmp(field, "ch")) {
    if (n != NoChannel && !findRelay(n)) invalid = true;
    else l.channel = n;
  } else {
    invalid = true;
  }
  return true;
}

void Page::onProcessingEnd() {
  if (!editing) return;
  editing = false;
  Link next[SlotCount] = {};
  uint8_t count = 0;
  for (uint8_t i = 0; i < SlotCount && !invalid; i++) {
    if (pending[i].mode == Off) continue;
    if (!validLink(pending[i])) invalid = true;
    else next[count++] = pending[i];
  }
  if (invalid) {
    WebMessage::error(PSTR(S_SL_INVALID));
    return;
  }
  if (count == linkCount && !memcmp(next, links, count * sizeof(Link))) {
    WebMessage::success(PSTR(S_SL_SAVED));
    return;
  }
  auto cfg = Supla::Storage::ConfigInstance();
  bool saved = cfg && (count ? cfg->setBlob(Key, reinterpret_cast<const char *>(next), count * sizeof(Link))
                             : (cfg->getBlobSize(Key) < 0 || cfg->eraseKey(Key)));
  if (!saved) {
    WebMessage::error(PSTR(S_SL_SAVE_FAILED));
    return;
  }
  cfg->saveWithDelay(1000);
  memcpy(links, next, sizeof(links));
  linkCount = count;
  restartRequired = true;
  WebMessage::requireRestart();
  WebMessage::success(PSTR(S_SL_SAVED));
}

}  // namespace SupLanLinks

void setupSupLanLinks() {
  using namespace SupLanLinks;
  new Page;
  load();
  for (uint8_t i = 0; i < linkCount; i++) {
    const Link &l = links[i];
    Supla::Control::Relay *relay = l.channel == NoChannel ? nullptr : findRelay(l.channel);
    if (l.channel != NoChannel && !relay) {
      SUPLA_LOG_WARNING("SupLAN[%u]: no relay at channel %u", i + 1, l.channel);
      continue;
    }
    switch (l.mode) {
      case TempToRelay:
      case ServerTempToRelay: {
        Supla::ChannelHandle *handle = nullptr;
        if (l.mode == TempToRelay) handle = new Supla::RemoteChannel(l.id, Supla::READ);
        else handle = new Supla::ServerRemoteChannel(l.id);
        handles[i] = handle;
        if (relay) {
          handle->addAction(Supla::TURN_ON, relay, Supla::ON_CHANGE, OnLess(l.on / 10.0));
          handle->addAction(Supla::TURN_OFF, relay, Supla::ON_CHANGE, OnGreater(l.off / 10.0));
        }
        break;
      }
      case ActionToRelay: {
        auto handle = new Supla::ChannelHandle(l.id, Supla::ACTION_TRIGGER);
        handles[i] = handle;
        handle->addAction(Supla::TOGGLE, relay, Supla::ON_CLICK_1);
        break;
      }
      case RelayToRemote: {
        auto handle = new Supla::ChannelHandle(l.id, Supla::CONTROL);
        handles[i] = handle;
        auto command = new RemoteRelayCommand(handle, relay);
        relay->addAction(Supla::TURN_ON, command, Supla::ON_TURN_ON);
        relay->addAction(Supla::TURN_OFF, command, Supla::ON_TURN_OFF);
        break;
      }
    }
    SUPLA_LOG_INFO("SupLAN[%u]: ChannelId=%lu mode=%u local=%u", i + 1,
                   static_cast<unsigned long>(l.id), l.mode, l.channel);
  }
}
#endif
