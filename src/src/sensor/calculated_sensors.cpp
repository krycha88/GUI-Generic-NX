// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "calculated_sensors.h"

#ifdef SUPLA_CALCULATED_SENSORS
#include "calculated_sensor_math.h"
#include "../device/device_config.h"
#include "../html/web_message.h"
#include "../language/language.h"
#include "../network/flash_web.h"
#include <supla/channels/channel.h>
#include <supla/sensor/thermometer.h>
#include <supla/network/esp_web_server.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>
#include <new>
#include <stdlib.h>
#include <string.h>

namespace {
constexpr char kKey[] = "calcSens1";
constexpr uint8_t kNone = 255;
constexpr uint8_t kMaxSets = 8;
struct __attribute__((packed)) Settings {
  uint8_t temperature, humidity, dew, heat;
};
static_assert(sizeof(Settings) == 4, "Unexpected calculated sensor settings size");
struct __attribute__((packed)) SettingsBlob {
  uint8_t version;
  Settings sets[kMaxSets];
};
static_assert(sizeof(SettingsBlob) == 1 + kMaxSets * sizeof(Settings), "Unexpected calculated sensor blob size");
enum PendingField : uint8_t {
  TemperatureField = 1, HumidityField = 2, DewField = 4, HeatField = 8,
  DewEnabled = 16, HeatEnabled = 32,
  AllFields = TemperatureField | HumidityField | DewField | HeatField,
  AnyEnabled = DewEnabled | HeatEnabled
};
Settings *saved = nullptr;
Settings *active = nullptr;
uint8_t savedCount = 0;
uint8_t activeCount = 0;
struct Pending { Settings settings; uint8_t fields; };
Pending *pending = nullptr;
uint8_t pendingCount = 0;
bool storageError = false;

bool used(const Settings &settings, uint8_t number) {
  return number != kNone && (settings.dew == number || settings.heat == number);
}

bool sourceType(Supla::Channel *channel, bool temperature) {
  if (!channel || CalculatedSensors::isChannelUsed(channel->getChannelNumber())) return false;
  const auto type = channel->getChannelType();
  return type == SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR ||
         (temperature ? type == SUPLA_CHANNELTYPE_THERMOMETER :
                        type == SUPLA_CHANNELTYPE_HUMIDITYSENSOR);
}

class CalculatedThermometer : public Supla::Sensor::Thermometer {
 public:
  CalculatedThermometer(bool isDew, const Settings &settings)
      : isDew(isDew), temperature(settings.temperature), humidity(settings.humidity) {
    char caption[64];
    snprintf(caption, sizeof(caption), "%s [%u/%u]", isDew ? S_CALC_DEW : S_CALC_HEAT,
             settings.temperature, settings.humidity);
    setInitialCaption(caption);
    setRefreshIntervalMs(1000);
    channel.setNewValue(TEMPERATURE_NOT_AVAILABLE);
    channel.setStateOffline();
  }
  double getValue() override {
    auto *t = Supla::Channel::GetByChannelNumber(temperature);
    auto *h = Supla::Channel::GetByChannelNumber(humidity);
    double value = 0;
    const bool available = sourceType(t, true) && sourceType(h, false) &&
        t->isStateOnline() && h->isStateOnline() &&
        !t->isStateOnlineAndNotAvailable() && !h->isStateOnlineAndNotAvailable() &&
        (isDew ? CalculatedSensorMath::dewPoint(t->getLastTemperature(), h->getValueDoubleSecond(), value)
               : CalculatedSensorMath::heatIndex(t->getLastTemperature(), h->getValueDoubleSecond(), value));
    if (available) {
      channel.setStateOnline();
      return value;
    } else {
      channel.setStateOffline();
      return TEMPERATURE_NOT_AVAILABLE;
    }
  }
 private:
  bool isDew;
  uint8_t temperature;
  uint8_t humidity;
};

void sendSources(Supla::WebSender *sender, const char *name, bool temp, uint8_t selected) {
  sender->selectInput(name, name, [&]() {
    selectOptionP(sender, kNone, PSTR(S_NOT_SET), selected == kNone);
    for (auto *ch = Supla::Channel::Begin(); ch; ch = ch->next()) {
      if (!sourceType(ch, temp)) continue;
      char label[96];
      const char *caption = ch->getInitialCaption();
      snprintf(label, sizeof(label), "%s [%d]", caption && *caption ? caption :
               (temp ? S_CALC_TEMPERATURE : S_CALC_HUMIDITY), ch->getChannelNumber());
      sender->selectOption(ch->getChannelNumber(), label, selected == ch->getChannelNumber());
    }
  });
}
}

bool CalculatedSensors::isChannelUsed(uint8_t number) {
  for (uint8_t i = 0; i < savedCount; ++i) if (used(saved[i], number)) return true;
  if (active != saved)
    for (uint8_t i = 0; i < activeCount; ++i) if (used(active[i], number)) return true;
  for (uint8_t i = 0; i < pendingCount; ++i) if (used(pending[i].settings, number)) return true;
  return false;
}

void CalculatedSensors::load() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) { storageError = true; return; }
  const int size = cfg->getBlobSize(kKey);
  if (size < 0) return;
  bool valid = size > 1 && size <= 1 + kMaxSets * sizeof(Settings) &&
               (size - 1) % sizeof(Settings) == 0;
  auto *read = valid ? static_cast<Settings *>(malloc(size)) : nullptr;
  valid = read && cfg->getBlob(kKey, reinterpret_cast<char *>(read), size) &&
          reinterpret_cast<uint8_t *>(read)[0] == 1;
  const uint8_t count = valid ? (size - 1) / sizeof(Settings) : 0;
  if (valid) memmove(read, reinterpret_cast<uint8_t *>(read) + 1, size - 1);
  for (uint8_t i = 0; valid && i < count; ++i) {
    const auto &s = read[i];
    valid = (s.dew != kNone || s.heat != kNone) &&
        s.temperature < SUPLA_CHANNELMAXCOUNT && s.humidity < SUPLA_CHANNELMAXCOUNT &&
        (s.dew == kNone || (s.dew < SUPLA_CHANNELMAXCOUNT && isSuplaChannelRangeAvailable(s.dew, 1))) &&
        (s.heat == kNone || (s.heat < SUPLA_CHANNELMAXCOUNT && isSuplaChannelRangeAvailable(s.heat, 1))) &&
        (s.dew == kNone || s.dew != s.heat);
    for (uint8_t j = 0; valid && j < count; ++j) {
      valid = !used(read[j], s.temperature) && !used(read[j], s.humidity) &&
          (i == j || ((!used(read[j], s.dew)) && (!used(read[j], s.heat))));
    }
  }
  if (!valid) {
    free(read);
    storageError = true;
    SUPLA_LOG_ERROR("Invalid calculated sensor configuration");
    return;
  }
  active = saved = read;
  activeCount = savedCount = count;
}

namespace {
void initialize() {
  if (storageError) return;
  for (uint8_t set = 0; set < activeCount; ++set) {
    const uint8_t channels[] = {active[set].dew, active[set].heat};
    for (uint8_t i = 0; i < 2; ++i) {
      if (channels[i] == kNone) continue;
      if (Supla::Channel::GetByChannelNumber(channels[i])) {
        SUPLA_LOG_ERROR("Calculated sensor channel %u is occupied", channels[i]);
        continue;
      }
      auto *sensor = new (std::nothrow) CalculatedThermometer(i == 0, active[set]);
      if (!sensor) {
        SUPLA_LOG_ERROR("Not enough RAM for calculated sensor");
        continue;
      }
      if (!sensor->getChannel()->setChannelNumber(channels[i])) {
        delete sensor;
        SUPLA_LOG_ERROR("Cannot assign calculated sensor channel %u", channels[i]);
      }
    }
  }
}
}

Supla::Html::CalculatedSensorsParameter::CalculatedSensorsParameter()
    : CustomHtmlElement("/calculated-sensors", HTML_SECTION_BUTTON_AFTER) {}

void Supla::Html::CalculatedSensorsParameter::onLoadConfig(SuplaDeviceClass *device) {
  (void)device;
  initialize();
}

void Supla::Html::CalculatedSensorsParameter::send(Supla::WebSender *sender) {
  sender->tag("button").attr("type", "button").attr("onclick", "location.href='/calculated-sensors'")
      .body(flashText(sender, PSTR(S_CALC_MENU)));
}

void Supla::Html::CalculatedSensorsParameter::sendCustom(Supla::WebSender *sender) {
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/calculated-sensors").close();
  sender->sendCsrfField();
  auto box = sender->tag("div");
  box.attr("class", "box").close();
  sender->tag("h3").body(flashText(sender, PSTR(S_CALC_TITLE)));
  sender->tag("p").body(flashText(sender, PSTR(S_CALC_DESCRIPTION)));
  if (storageError) {
    sender->tag("p").body(flashText(sender, PSTR(S_CALC_ERROR)));
  } else {
    auto switchField = [&](const char *name, const char *label, bool enabled) {
      sender->formField([&]() {
        sender->voidTag("input").attr("type", "hidden").attr("name", name).attr("value", "0").finish();
        labelForP(sender, name, label);
        sender->tag("label").body([&]() {
          sender->tag("span").attr("class", "switch").body([&]() {
            sender->checkboxInput(name, name, enabled, "1");
            sender->tag("span").attr("class", "slider").body("");
          });
        });
      }, "form-field right-checkbox");
    };
    for (uint8_t i = 0; i < savedCount + (savedCount < kMaxSets ? 1 : 0); ++i) {
      const Settings empty = {kNone, kNone, kNone, kNone};
      const auto &s = i < savedCount ? saved[i] : empty;
      char temp[8], humi[8], dew[8], heat[8], title[48];
      snprintf(temp, sizeof(temp), "ct%u", i);
      snprintf(humi, sizeof(humi), "ch%u", i);
      snprintf(dew, sizeof(dew), "cd%u", i);
      snprintf(heat, sizeof(heat), "ci%u", i);
      snprintf(title, sizeof(title), "%s %u", S_CALC_SET, i + 1);
      sender->tag("h4").body(title);
      labeledFieldP(sender, temp, PSTR(S_CALC_TEMPERATURE), [&]() { sendSources(sender, temp, true, s.temperature); });
      labeledFieldP(sender, humi, PSTR(S_CALC_HUMIDITY), [&]() { sendSources(sender, humi, false, s.humidity); });
      switchField(dew, PSTR(S_CALC_DEW), s.dew != kNone);
      switchField(heat, PSTR(S_CALC_HEAT), s.heat != kNone);
    }
    sender->tag("script").body([&]() {
      sender->send("(()=>{for(let i=0;i<8;i++){const t=document.getElementById('ct'+i),h=document.getElementById('ch'+i);"
          "if(t&&h)t.addEventListener('change',()=>{if(t.value!='255'&&Array.from(h.options).some(o=>o.value==t.value))h.value=t.value})}})()");
    });
  }
  box.end();
  if (!storageError) sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
  form.end();
}

bool Supla::Html::CalculatedSensorsParameter::handlePost(Supla::EspWebServer *server) {
  auto *request = server->getServerPtr();
  if (request->args() > 0 && request->argName(0) == "csrf" &&
      server->isCsrfTokenValid(request->arg(0).c_str())) return false;
  request->send(403, "text/plain", "Invalid CSRF token");
  return true;
}

bool Supla::Html::CalculatedSensorsParameter::handleResponse(const char *key, const char *value) {
  if (key[0] != 'c' || (key[1] != 't' && key[1] != 'h' && key[1] != 'd' && key[1] != 'i')) return false;
  if (!pending && !invalid) {
    pendingCount = savedCount + (savedCount < kMaxSets ? 1 : 0);
    pending = static_cast<Pending *>(malloc(pendingCount * sizeof(Pending)));
    if (!pending) { pendingCount = 0; invalid = true; return true; }
    for (uint8_t i = 0; i < pendingCount; ++i) {
      pending[i].settings = i < savedCount ? saved[i] : Settings{kNone, kNone, kNone, kNone};
      pending[i].fields = 0;
    }
  }
  if (!pending || key[2] < '0' || key[2] > '7' || key[3] || key[2] - '0' >= pendingCount) {
    invalid = true;
    return true;
  }
  auto &item = pending[key[2] - '0'];
  const bool flag = key[1] == 'd' || key[1] == 'i';
  char *end = nullptr;
  const long parsed = strtol(value, &end, 10);
  if (end == value || *end || parsed < 0 || parsed > (flag ? 1 : 255)) {
    invalid = true;
  } else if (key[1] == 't') {
    item.settings.temperature = parsed; item.fields |= TemperatureField;
  } else if (key[1] == 'h') {
    item.settings.humidity = parsed; item.fields |= HumidityField;
  } else {
    const uint8_t seen = key[1] == 'd' ? DewField : HeatField;
    const uint8_t enabled = key[1] == 'd' ? DewEnabled : HeatEnabled;
    item.fields = (item.fields & ~enabled) | seen | (parsed ? enabled : 0);
  }
  return true;
}

void Supla::Html::CalculatedSensorsParameter::onProcessingEnd() {
  if (!pending && !invalid) return;
  bool valid = !storageError && !invalid && pending;
  SettingsBlob blob = {1, {}};
  uint8_t count = 0;
  for (uint8_t i = 0; valid && i < pendingCount; ++i) {
    auto &item = pending[i];
    auto &s = item.settings;
    valid = (item.fields & AllFields) == AllFields;
    if (!valid) break;
    if (!(item.fields & DewEnabled)) s.dew = kNone;
    if (!(item.fields & HeatEnabled)) s.heat = kNone;
    if (!(item.fields & AnyEnabled)) continue;
    valid = sourceType(Supla::Channel::GetByChannelNumber(s.temperature), true) &&
            sourceType(Supla::Channel::GetByChannelNumber(s.humidity), false);
    if (valid && (item.fields & DewEnabled) && s.dew == kNone) {
      s.dew = findFreeSensorChannel(BASE_TEMP);
      valid = s.dew != kNone;
    }
    if (valid && (item.fields & HeatEnabled) && s.heat == kNone) {
      s.heat = findFreeSensorChannel(BASE_TEMP);
      valid = s.heat != kNone;
    }
    if (valid) blob.sets[count++] = s;
  }
  if (!valid) {
    WebMessage::error(PSTR(S_CALC_ERROR));
  } else if (count != savedCount || (count && memcmp(blob.sets, saved, count * sizeof(Settings)))) {
    auto *cfg = Supla::Storage::ConfigInstance();
    Settings *next = count ? static_cast<Settings *>(malloc(count * sizeof(Settings))) : nullptr;
    if (count && next) memcpy(next, blob.sets, count * sizeof(Settings));
    const size_t blobSize = 1 + count * sizeof(Settings);
    const bool stored = cfg && (!count || next) && (count ?
        cfg->setBlob(kKey, reinterpret_cast<const char *>(&blob), blobSize) &&
            cfg->getBlobSize(kKey) == static_cast<int>(blobSize) : cfg->eraseKey(kKey));
    if (!stored) {
      free(next);
      WebMessage::error(PSTR(S_CALC_ERROR));
    } else {
      if (saved != active) free(saved);
      saved = next;
      savedCount = count;
      cfg->saveWithDelay(1000);
      WebMessage::success(PSTR(S_CALC_SAVED));
      WebMessage::requireRestart();
    }
  }
  free(pending);
  pending = nullptr;
  pendingCount = 0;
  invalid = false;
}
#endif
