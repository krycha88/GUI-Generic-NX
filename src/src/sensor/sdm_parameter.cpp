// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_SDM
#include "sdm.h"
#include "../device/device_config.h"
#include "../html/web_message.h"
#include "../language/language.h"
#include "../network/custom_html_element.h"
#include "../network/flash_web.h"
#include <supla/network/esp_web_server.h>

namespace Sdm {

Settings settings;

uint8_t Settings::count() const {
  for (uint8_t i = 0; i < maxMeters; ++i)
    if (meters[i].model == Disabled) return i;
  return maxMeters;
}

uint8_t Settings::channels() const {
  uint8_t width = 0;
  for (const auto &meter : meters) {
    if (meter.model == Disabled) break;
    width += meter.width();
  }
  return width;
}

uint8_t channelSpan() {
  const uint8_t width = settings.channels();
  return width ? width : 1;
}

namespace {
constexpr char key[] = "sdm";
constexpr uint8_t headerSize = offsetof(Settings, meters);
static_assert(sizeof(Settings) == 4 + 2 * maxMeters, "SDM settings layout");
const char *const formats[] = {"8N1", "8N2", "8E1", "8O1"};
const char *const models[] = {
    S_DISABLED, "SDM120 (1F)", "SDM230 (1F)", "SDM630 V2 (3F)",
    "SDM72D-M V2 (3F)", "SDM630MCT V2 (3F)", "SDM72D-M V1 (W + 2 x kWh)",
    "SDM220-Modbus (1F)", "DDM18SD (1F)", "SDM220-Standard (1F)",
    "SDM72D-M V1 (3F, " S_SDM_HISTORY ")"};
static_assert(sizeof(models) / sizeof(models[0]) == ModelCount, "SDM model labels");

bool valid(const Settings &data) {
  if (data.version != 1 || data.baud >= baudCount || data.format >= 4 ||
      data.interval < 1 || data.interval > 60) return false;
  for (uint8_t i = 0; i < maxMeters; ++i) {
    const auto &meter = data.meters[i];
    if (meter.model == Disabled) continue;
    if (meter.model >= ModelCount || !meter.address || meter.address > 247) return false;
    for (uint8_t j = 0; j < i; ++j) {
      if (!data.meters[j].model || data.meters[j].address == meter.address) return false;
    }
  }
  return true;
}

bool preservesChannels(const Settings &next) {
  uint8_t oldOffset = 0;
  for (const auto &old : settings.meters) {
    if (!old.model) break;
    uint8_t newOffset = 0;
    for (const auto &meter : next.meters) {
      if (!meter.model) break;
      if (meter.address == old.address && newOffset != oldOffset) return false;
      newOffset += meter.width();
    }
    oldOffset += old.width();
  }
  return true;
}

uint8_t parseByte(const char *text) {
  if (!text || !*text) return 255;
  unsigned value = 0;
  for (; *text; ++text) {
    if (*text < '0' || *text > '9') return 255;
    value = value * 10 + (*text - '0');
    if (value > 255) return 255;
  }
  return value;
}

void save(ESPWebServer *request) {
  Settings next;
  next.baud = parseByte(request->arg("baud").c_str());
  next.format = parseByte(request->arg("format").c_str());
  next.interval = parseByte(request->arg("interval").c_str());
  bool channelsChanged = false;
  for (uint8_t i = 0; i < maxMeters; ++i) {
    char name[12];
    snprintf(name, sizeof(name), "model%u", i);
    auto &meter = next.meters[i];
    meter.model = parseByte(request->arg(name).c_str());
    if (!meter.model) continue;
    snprintf(name, sizeof(name), "id%u", i);
    meter.address = parseByte(request->arg(name).c_str());
    const auto &old = settings.meters[i];
    if (old.model && (old.phases() != meter.phases() || old.width() != meter.width() ||
                      old.powerChannel() != meter.powerChannel() ||
                      (old.model == SDM220Standard) != (meter.model == SDM220Standard)))
      channelsChanged = true;
  }
  if (!valid(next) || !preservesChannels(next)) {
    WebMessage::error(PSTR(S_SDM_INVALID));
    return;
  }
  if (channelsChanged && request->arg("confirmChannels") != "1") {
    WebMessage::error(PSTR(S_SDM_CONFIRM_REQUIRED));
    return;
  }
  if (!next.count()) next = Settings{};
  if (memcmp(&next, &settings, sizeof(next)) == 0) return;

  if (next.count()) {
    int8_t tx;
    const auto *rx = pins(tx);
    if (!rx) {
      WebMessage::error(PSTR(S_SDM_GPIO));
      return;
    }
    const uint8_t reserved = channelSpan();
    const uint8_t width = next.channels();
    const uint16_t first = rx->suplaChannelNumber;
    if (first + width > SUPLA_CHANNELMAXCOUNT ||
        (width > reserved && !isSuplaChannelRangeAvailable(first + reserved, width - reserved, rx))) {
      WebMessage::error(PSTR(S_ERR_NO_FREE_CHANNEL));
      return;
    }
  }

  auto *cfg = Supla::Storage::ConfigInstance();
  const size_t size = headerSize + next.count() * sizeof(MeterConfig);
  const bool saved = cfg && (next.count() == 0 ? cfg->eraseKey(key) :
      cfg->setBlob(key, reinterpret_cast<const char *>(&next), size));
  if (!saved) {
    WebMessage::error(PSTR(S_SAVE_FAILED));
    return;
  }
  settings = next;
  cfg->saveWithDelay(500);
  WebMessage::success(PSTR(S_SETTINGS_SAVED));
  WebMessage::requireRestart();
}

void numberField(Supla::WebSender *sender, const char *name, const char *label,
                 uint8_t value, uint8_t maximum) {
  Supla::labeledFieldP(sender, name, label, [&]() {
    sender->voidTag("input").attr("type", "number").attr("name", name).attr("id", name)
        .attr("min", 1).attr("max", maximum).attr("value", value).attr("required", "required").finish();
  });
}

void sendDiagnostics(Supla::WebSender *sender) {
  if (!diagnostics(0)) {
    sender->tag("p").body(S_SDM_PORT);
    return;
  }
  char line[100];
  for (uint8_t i = 0; i < maxMeters; ++i) {
    const auto *entry = diagnostics(i);
    if (!entry) break;
    const auto &status = *entry;
    snprintf(line, sizeof(line), "%s · ID %u · " S_CHANNEL_FMT,
             models[status.meter.model], status.meter.address, status.channel);
    sender->tag("h4").body(line);
    if (status.requested) Supla::sendFlash(sender, PSTR("<div class='sdm-pending'>" S_LOADING "</div>"));
    if (status.samples) {
      snprintf(line, sizeof(line), S_SDM_AGE " = %lu",
               static_cast<unsigned long>((millis() - status.lastSample) / 1000));
      sender->tag("div").body(line);
    }
    if (status.failedRegister || !status.samples)
      sender->tag("div").body(S_READINGS_UNAVAILABLE);
    snprintf(line, sizeof(line), "OK %lu · " S_SDM_ERRORS " %lu · CRC %lu · Timeout %lu",
             static_cast<unsigned long>(status.samples), static_cast<unsigned long>(status.errors),
             static_cast<unsigned long>(status.crcErrors), static_cast<unsigned long>(status.timeouts));
    sender->tag("div").body(line);
    if (status.failedRegister) {
      if (status.exception)
        snprintf(line, sizeof(line), "FC04 · Reg %u · Modbus 0x%02X",
                 status.failedRegister, status.exception);
      else
        snprintf(line, sizeof(line), "FC04 · Reg %u", status.failedRegister);
      sender->tag("div").body(line);
    }
  }
}

class Page : public Supla::CustomHtmlElement {
 public:
  Page() : CustomHtmlElement("/sdm", Supla::HTML_SECTION_BUTTON_AFTER) {}
  MenuGroup getMenuGroup() const override { return MenuGroup::Hardware; }

  void send(Supla::WebSender *sender) override {
    sender->tag("a").attr("href", getUrl()).attr("class", "wide-link").body("SDM Modbus 1F / 3F");
  }

  void sendCustom(Supla::WebSender *sender) override {
    Supla::sendPageTabs(sender, {
        {"bus", PSTR("RS-485")}, {"meters", PSTR(S_SDM_METERS)},
        {"diagnostics", PSTR(S_SDM_DIAGNOSTICS)}});
    auto form = sender->tag("form");
    form.attr("method", "POST").attr("action", getUrl()).close();
    sender->sendCsrfField();
    Supla::sendFlash(sender, PSTR("<div class='box' data-nx-page='bus'>"));
    int8_t tx;
    const auto *rx = pins(tx);
    if (rx) {
      char line[48];
      snprintf(line, sizeof(line), "SDM RX: GPIO %d · SDM TX: GPIO %d", rx->gpio, tx);
      sender->tag("p").body(line);
    } else {
      sender->tag("p").body(S_SDM_GPIO);
    }
    Supla::labeledFieldP(sender, "baud", PSTR("Baud"), [&]() {
      sender->selectInput("baud", "baud", [&]() {
        for (uint8_t i = 0; i < baudCount; ++i) {
          char rate[8];
          snprintf(rate, sizeof(rate), "%u", baudRates[i]);
          sender->tag("option").attr("value", i).attrIf("selected", i == settings.baud).body(rate);
        }
      });
    });
    Supla::labeledFieldP(sender, "format", PSTR("UART"), [&]() {
      sender->selectInput("format", "format", [&]() {
        for (uint8_t i = 0; i < 4; ++i)
          sender->tag("option").attr("value", i).attrIf("selected", i == settings.format).body(formats[i]);
      });
    });
    numberField(sender, "interval", PSTR(S_READ_INTERVAL), settings.interval, 60);
    Supla::sendFlash(sender, PSTR("</div><div class='box' data-nx-page='meters'><p>" S_SDM_HINT "</p>"));
    for (uint8_t i = 0; i < maxMeters; ++i) {
      const auto &meter = settings.meters[i];
      char name[12];
      snprintf(name, sizeof(name), "model%u", i);
      Supla::labeledFieldP(sender, name, PSTR("SDM"), [&]() {
        sender->selectInput(name, name, [&]() {
          for (uint8_t m = Disabled; m < ModelCount; ++m)
            sender->tag("option").attr("value", m).attrIf("selected", m == meter.model).body(models[m]);
        });
      });
      snprintf(name, sizeof(name), "id%u", i);
      numberField(sender, name, PSTR("Modbus ID"), meter.model ? meter.address : i + 1, 247);
    }
    if (settings.count()) {
      Supla::labeledFieldP(sender, "confirmChannels", PSTR(S_SDM_CONFIRM), [&]() {
        sender->checkboxInput("confirmChannels", "confirmChannels", false, "1");
      });
    }
    Supla::sendFlash(sender, PSTR("</div>"));
    sender->tag("button").attr("type", "submit").attr("data-nx-page", "bus meters").body(S_SAVE);
    form.end();

    Supla::sendFlash(sender, PSTR("<div class='box' data-nx-page='diagnostics'>"));
    sendDiagnostics(sender);
    if (diagnostics(0)) {
      auto test = sender->tag("form");
      test.attr("method", "POST").attr("action", getUrl()).close();
      sender->sendCsrfField();
      sender->tag("button").attr("name", "test").attr("value", "1").body(S_SDM_TEST);
    }
    Supla::sendFlash(sender, PSTR("</div><script>"
        "if(location.search==='?test'){"
        "const tabs=document.getElementById('nx-tabs');tabs.dataset.initial='diagnostics';"
        "if(document.querySelector('.sdm-pending'))setTimeout(()=>{"
        "if(tabs.dataset.active==='diagnostics')location.reload()},1500);"
        "else history.replaceState(null,'','/sdm')}"
        "</script>"));
  }

  bool handlePost(Supla::EspWebServer *server) override {
    auto *request = server->getServerPtr();
    if (!server->isCsrfTokenValid(request->arg("csrf").c_str())) {
      request->send(403);
      return true;
    }
    const bool test = request->arg("test") == "1";
    if (test) requestRead();
    else save(request);
    request->sendHeader("Location", test ? "/sdm?test" : getUrl());
    request->send(303);
    return true;
  }
};
}  // namespace

void load() {
  static Page page;
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  const int size = cfg->getBlobSize(key);
  if (size <= headerSize || size > static_cast<int>(sizeof(Settings))) return;
  Settings data;
  if (cfg->getBlob(key, reinterpret_cast<char *>(&data), size) &&
      valid(data) && size == static_cast<int>(headerSize + data.count() * sizeof(MeterConfig)))
    settings = data;
}

}  // namespace Sdm
#endif
