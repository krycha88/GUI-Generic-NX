// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AdcPin.h"
#include "../language/language.h"
#ifdef SUPLA_ADC_INPUT
#ifdef ARDUINO_ARCH_ESP32
#include <esp_adc/adc_oneshot.h>
#endif

bool Adc::validPin(int pin) {
#ifdef ARDUINO_ARCH_ESP8266
  return pin == A0;
#elif defined(ARDUINO_ARCH_ESP32)
  adc_unit_t unit;
  adc_channel_t channel;
  return pin >= 0 && adc_oneshot_io_to_channel(pin, &unit, &channel) == ESP_OK && unit == ADC_UNIT_1;
#else
  return false;
#endif
}

bool Adc::validAssignment(ChannelType type, int pin) {
  switch (type) {
#ifdef SUPLA_ADC
    case CHANNEL_ADC:
#endif
#ifdef SUPLA_NTC10K
    case CHANNEL_NTC10K:
#endif
      return validPin(pin);
    default:
      return true;
  }
}
#endif

#ifdef SUPLA_ADC
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <vector>
#include <memory>
#include <utility>
#include <new>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include "../html/web_message.h"
#include "../template/template_board.h"
#include "../network/flash_web.h"

namespace Adc {
namespace {
class Sensor : public Supla::Sensor::GeneralPurposeMeasurement {
 public:
  Sensor(const ChannelConfig &channel, const Settings &settings)
      : GeneralPurposeMeasurement(nullptr, false), settings(settings), pin(channel.gpio) {
    getChannel()->setChannelNumber(channel.suplaChannelNumber);
    getChannel()->setInitialCaption("ADC Pin");
    setDefaultValuePrecision(2);
    setDefaultRefreshIntervalMs(settings.interval);
  }
  void onInit() override {
    lastSample = millis();
    GeneralPurposeMeasurement::onInit();
  }
  double getValue() override { return calibrate(raw, settings); }
  void applySettings(const Settings &updated) {
    settings = updated;
    setDefaultRefreshIntervalMs(settings.interval);
    sum = count = 0;
    lastSample = millis();
  }
  void iterateAlways() override {
    const uint32_t now = millis();
    const uint32_t sampleInterval = settings.interval / settings.samples +
        (count < settings.interval % settings.samples ? 1 : 0);
    if (now - lastSample >= sampleInterval) {
      lastSample = now;
      const int reading = analogRead(pin);
      if (reading < 0 || reading > UINT16_MAX) {
        raw = NAN;
        sum = count = 0;
      } else {
        sum += reading;
        if (++count == settings.samples) {
          raw = static_cast<double>(sum) / count;
          sum = count = 0;
        }
      }
    }
    GeneralPurposeMeasurement::iterateAlways();
  }
  double raw = NAN;
 private:
  Settings settings;
  uint8_t pin;
  uint8_t count = 0;
  uint32_t lastSample = 0;
  uint32_t sum = 0;
};
struct Record {
  uint8_t id;
  Settings settings;
  Sensor *sensor = nullptr;
};
std::vector<Record> records;
std::unique_ptr<Settings[]> pending;
bool loaded = false;
bool dirty = false;
bool invalid = false;
constexpr size_t recordSize = 19;
constexpr size_t maxBlob = 2 + maxInputs * recordSize;

Record *find(uint8_t id, std::vector<Record> &list) {
  for (auto &record : list) if (record.id == id) return &record;
  return nullptr;
}
uint32_t readInt(const uint8_t *&p, uint8_t bytes) {
  uint32_t value = 0;
  for (uint8_t i = 0; i < bytes; ++i) value |= uint32_t(*p++) << (8 * i);
  return value;
}
void writeInt(uint8_t *&p, uint32_t value, uint8_t bytes) {
  for (uint8_t i = 0; i < bytes; ++i) *p++ = value >> (8 * i);
}
float readFloat(const uint8_t *&p) {
  const uint32_t bits = readInt(p, 4);
  float value;
  static_assert(sizeof(value) == sizeof(bits), "ADC float format");
  memcpy(&value, &bits, sizeof(value));
  return value;
}
void writeFloat(uint8_t *&p, float value) {
  uint32_t bits;
  memcpy(&bits, &value, sizeof(bits));
  writeInt(p, bits, 4);
}
void load() {
  if (loaded) return;
  loaded = true;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  const int size = cfg->getBlobSize("adcCfg1");
  if (size <= 0) return;
  uint8_t data[maxBlob];
  if (size < 2 || size > int(sizeof(data)) ||
      !cfg->getBlob("adcCfg1", reinterpret_cast<char *>(data), size) ||
      data[0] != 1 || data[1] > maxInputs || static_cast<size_t>(size) != 2 + data[1] * recordSize) {
    WebMessage::error(PSTR(S_ADC_ERR_DEFAULTS));
    dirty = true;
    return;
  }
  const uint8_t *p = data + 2;
  for (uint8_t i = 0; i < data[1]; ++i) {
    Record record{};
    record.id = *p++;
    auto &s = record.settings;
    s.adc1 = readInt(p, 2); s.adc2 = readInt(p, 2);
    s.value1 = readFloat(p); s.value2 = readFloat(p);
    s.interval = readInt(p, 4); s.samples = *p++; s.clamp = *p++;
    if (!record.id || record.id > maxInputs || find(record.id, records) || !validSettings(s)) {
      records.clear();
      WebMessage::error(PSTR(S_ADC_ERR_DEFAULTS));
      dirty = true;
      return;
    }
    records.push_back(record);
  }
}
void sync() {
  load();
  uint32_t used = 0;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    auto &ch = config.channels[i];
    if (ch.type != CHANNEL_ADC) continue;
    if (!ch.group || ch.group > maxInputs || (used & (1UL << ch.group))) ch.group = 0;
    else used |= 1UL << ch.group;
  }
  for (auto it = records.begin(); it != records.end();) {
    if (!(used & (1UL << it->id))) { it = records.erase(it); dirty = true; }
    else ++it;
  }
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    auto &ch = config.channels[i];
    if (ch.type != CHANNEL_ADC) continue;
    if (!ch.group) {
      for (uint8_t id = 1; id <= maxInputs; ++id) {
        if (used & (1UL << id)) continue;
        ch.group = id; used |= 1UL << id; break;
      }
    }
    if (ch.group && !find(ch.group, records)) {
      Record record{};
      record.id = ch.group;
      records.push_back(record);
      dirty = true;
    }
  }
}
bool save() {
  if (!dirty) return true;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  if (records.empty()) {
    if (cfg->getBlobSize("adcCfg1") <= 0) { dirty = false; return true; }
    if (!cfg->eraseKey("adcCfg1")) {
      WebMessage::error(PSTR(S_ADC_ERR_REMOVE));
      return false;
    }
    cfg->saveWithDelay(5000);
    dirty = false;
    return true;
  }
  uint8_t data[maxBlob] = {1, static_cast<uint8_t>(records.size())};
  uint8_t *p = data + 2;
  for (const auto &record : records) {
    *p++ = record.id;
    const auto &s = record.settings;
    writeInt(p, s.adc1, 2); writeInt(p, s.adc2, 2);
    writeFloat(p, s.value1); writeFloat(p, s.value2);
    writeInt(p, s.interval, 4); *p++ = s.samples; *p++ = s.clamp;
  }
  if (!cfg || !cfg->setBlob("adcCfg1", reinterpret_cast<const char *>(data), p - data)) {
    WebMessage::error(PSTR(S_ADC_ERR_SAVE));
    return false;
  }
  cfg->saveWithDelay(5000);
  dirty = false;
  return true;
}
}

bool validSettings(const Settings &s) {
  return s.adc1 != s.adc2 && isfinite(s.value1) && isfinite(s.value2) &&
         s.interval >= 100 && s.interval <= 3600000 && s.samples >= 1 &&
         s.samples <= 64 && s.interval >= s.samples && s.clamp <= 1;
}
double calibrate(double raw, const Settings &s) {
  if (!isfinite(raw) || !validSettings(s)) return NAN;
  double value = s.value1 + (raw - s.adc1) * (double(s.value2) - s.value1) /
      (int32_t(s.adc2) - s.adc1);
  if (s.clamp) value = fmax(fmin(s.value1, s.value2), fmin(fmax(s.value1, s.value2), value));
  return isfinite(value) ? value : NAN;
}
bool syncAndSave() {
  if (!loaded) {
    bool present = false;
    for (uint8_t i = 0; i < config.channelCount; ++i) present |= config.channels[i].type == CHANNEL_ADC;
    auto cfg = Supla::Storage::ConfigInstance();
    if (!present && (!cfg || cfg->getBlobSize("adcCfg1") <= 0)) return true;
  }
  sync();
  return save();
}
void clear() {
  std::vector<Record>().swap(records);
  pending.reset();
  invalid = false;
  loaded = true;
  dirty = true;
}
void begin(const ChannelConfig &ch) {
  sync();
  if (!validPin(ch.gpio) ||
      !isSuplaChannelRangeAvailable(ch.suplaChannelNumber, 1, &ch)) {
    WebMessage::error(PSTR(S_ADC_ERR_GPIO));
    return;
  }
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    if (&config.channels[i] != &ch && config.channels[i].gpio == ch.gpio) {
      WebMessage::error("ADC GPIO is assigned to another function");
      return;
    }
  }
  auto record = find(ch.group, records);
  if (record && !record->sensor) {
    record->sensor = new (std::nothrow) Sensor(ch, record->settings);
    if (!record->sensor) WebMessage::error(PSTR(S_ADC_ERR_MEM_INPUT));
  }
}

bool sendReading(Supla::WebSender *sender, uint8_t channel) {
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &ch = config.channels[i];
    if (ch.type != CHANNEL_ADC || ch.suplaChannelNumber != channel) continue;
    const auto record = find(ch.group, records);
    if (!record) return false;
    const double raw = record->sensor ? record->sensor->raw : NAN;
    char text[160];
    snprintf(text, sizeof(text), "<p>ADC: <span id='adcRaw%u'>%.3f</span>; Value: <span id='adcValue%u'>%.6g</span></p>", ch.group, raw, ch.group, calibrate(raw, record->settings));
    sender->send(text);
    return true;
  }
  return false;
}
void send(Supla::WebSender *sender) {
  sync();
  if (!records.empty()) Supla::sendFlash(sender, PSTR(
      "<style>.form-field.adc-captured-value{border-top:0}</style>"));
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &ch = config.channels[i];
    if (ch.type != CHANNEL_ADC) continue;
    const auto record = find(ch.group, records);
    if (!record) continue;
    char text[192];
    snprintf(text, sizeof(text), "<div class='box' id='gpio-%d'><h3>ADC Pin GPIO %d</h3><h4>" S_ADC_MEASUREMENT "</h4>", ch.gpio, ch.gpio);
    sender->send(text);
    sendReading(sender, ch.suplaChannelNumber);
    const auto &s = record->settings;
    const double values[] = {double(s.interval), double(s.samples), double(s.adc1), s.value1, double(s.adc2), s.value2, double(s.clamp)};
    const char *labels[] = {S_ADC_INTERVAL, S_ADC_SAMPLES, S_ADC_RAW, S_ADC_OUT1, S_ADC_RAW, S_ADC_OUT2, S_ADC_OUTSIDE};
    for (uint8_t field = 0; field < 7; ++field) {
      if (field == 2) Supla::sendFlash(sender, PSTR(
          "<h4>" S_ADC_POINT1 "</h4>"
          "<p>" S_ADC_CAL_HINT "</p>"));
      if (field == 4) Supla::sendFlash(sender, PSTR("<h4>" S_ADC_POINT2 "</h4>"));
      if (field == 6) Supla::sendFlash(sender, PSTR("<h4>" S_ADC_OUTPUT_RANGE "</h4>"));
      char name[20];
      snprintf(name, sizeof(name), "adc%u_%u", ch.group, field);
      sender->labeledField(name, labels[field], [&]() {
        if (field == 6) {
          sender->selectInput(name, name, [&]() {
            selectOptionP(sender, 0, PSTR(S_ADC_ALLOW_BEYOND), !s.clamp);
            selectOptionP(sender, 1, PSTR(S_ADC_LIMIT), s.clamp);
          });
        } else {
          snprintf(text, sizeof(text), "<input type='number' step='%s' name='%s' id='%s' value='%.9g'>", field == 3 || field == 5 ? "any" : "1", name, name, values[field]);
          sender->send(text);
        }
      }, field == 3 || field == 5 ? "form-field adc-captured-value" : "form-field");
      if (field == 2 || field == 4) {
        snprintf(text, sizeof(text), "adcCapture(%u,%u)", ch.group, field);
        sender->tag("button").attr("type", "button").attr("onclick", text).body(flashText(sender, PSTR(S_ADC_USE_CURRENT)));
      }
      if (field == 6) Supla::sendFlash(sender, PSTR(
          "<p>" S_ADC_RANGE_HINT "</p>"));
    }
    sender->send("</div>");
  }
  if (!records.empty()) Supla::sendFlash(sender, PSTR(
      "<script>async function adcRefresh(){let r=await fetch('/adc',{cache:'no-store'});if(!r.ok)throw Error();"
      "let d=new DOMParser().parseFromString(await r.text(),'text/html');"
      "document.querySelectorAll('[id^=adcRaw],[id^=adcValue]').forEach(e=>{let n=d.getElementById(e.id);if(n)e.textContent=n.textContent});}"
      "async function adcCapture(id,p){try{await adcRefresh();let v=Number(document.getElementById('adcRaw'+id).textContent);"
      "if(Number.isFinite(v))document.getElementById('adc'+id+'_'+p).value=Math.round(v);}catch(e){}}"
      "setInterval(()=>adcRefresh().catch(()=>{}),2000);</script>"));
}

Parameter::Parameter() : Supla::CustomHtmlElement("/adc", Supla::HTML_SECTION_BUTTON_AFTER) {}

void Parameter::sendCustom(Supla::WebSender *sender) {
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/adc").close();
  sender->sendCsrfField();
  Adc::send(sender);
  WebMessage::send(sender);
  sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
}

bool handle(const char *key, const char *value) {
  if (strncmp(key, "adc", 3)) return false;
  if (invalid) return true;
  if (!pending) {
    sync();
    if (records.empty()) { invalid = true; return true; }
    pending.reset(new (std::nothrow) Settings[records.size()]);
    if (!pending) {
      WebMessage::error(PSTR(S_ADC_ERR_MEM_SETTINGS));
      invalid = true;
      return true;
    }
    for (size_t i = 0; i < records.size(); ++i) pending[i] = records[i].settings;
  }
  char *end;
  const long id = strtol(key + 3, &end, 10);
  if (*end != '_' || id < 1 || id > maxInputs) { invalid = true; return true; }
  char *fieldEnd;
  const long field = strtol(end + 1, &fieldEnd, 10);
  char *valueEnd;
  const double number = strtod(value, &valueEnd);
  auto record = find(id, records);
  if (!record || fieldEnd == end + 1 || *fieldEnd || field < 0 || field > 6 ||
      valueEnd == value || *valueEnd || !isfinite(number) ||
      ((field == 3 || field == 5) && fabs(number) > FLT_MAX) ||
      ((field != 3 && field != 5) && (number < 0 || number > UINT32_MAX || floor(number) != number))) {
    invalid = true; return true;
  }
  auto &s = pending[record - records.data()];
  switch (field) {
    case 0: s.interval = number; break;
    case 1: if (number > 64) invalid = true; else s.samples = number; break;
    case 2: if (number > UINT16_MAX) invalid = true; else s.adc1 = number; break;
    case 3: s.value1 = number; break;
    case 4: if (number > UINT16_MAX) invalid = true; else s.adc2 = number; break;
    case 5: s.value2 = number; break;
    case 6: if (number > 1) invalid = true; else s.clamp = number; break;
  }
  return true;
}
void finish() {
  if (!pending && !invalid) return;
  if (pending)
    for (size_t i = 0; i < records.size(); ++i) invalid |= !validSettings(pending[i]);
  if (invalid) WebMessage::error(PSTR(S_ADC_ERR_INVALID));
  else {
    for (size_t i = 0; i < records.size(); ++i) std::swap(records[i].settings, pending[i]);
    dirty = true;
    if (save()) {
      for (auto &record : records)
        if (record.sensor) record.sensor->applySettings(record.settings);
      WebMessage::info(PSTR(S_ADC_SAVED));
    } else
      for (size_t i = 0; i < records.size(); ++i) std::swap(records[i].settings, pending[i]);
  }
  pending.reset(); invalid = false;
}

void exportJson(Supla::WebSender *sender) {
  sync();
  if (records.empty()) return;
  sender->send(",\"ADC\":[");
  bool first = true;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &ch = config.channels[i];
    if (ch.type != CHANNEL_ADC) continue;
    auto record = find(ch.group, records);
    if (!record) continue;
    const auto &s = record->settings;
    char text[192];
    snprintf(text, sizeof(text), "%s[%d,%u,%u,%.9g,%.9g,%lu,%u,%u]", first ? "" : ",", ch.gpio, s.adc1, s.adc2, s.value1, s.value2, static_cast<unsigned long>(s.interval), s.samples, s.clamp);
    sender->send(text); first = false;
  }
  sender->send("]");
}
bool importJson(const char *board, bool apply) {
  const char *p = strstr(board, "\"ADC\"");
  if (!p) return true;
  p += 5; p += strspn(p, " \t\r\n");
  if (*p++ != ':') return false;
  p += strspn(p, " \t\r\n");
  return readJson(p, apply, board);
}
bool readJson(const char *&p, bool apply, const char *board) {
  if (*p++ != '[') return false;
  uint8_t count = 0;
  uint64_t usedPins = 0;
  p += strspn(p, " \t\r\n");
  if (*p == ']') { ++p; return true; }
  for (; count < maxInputs; ++count) {
    p += strspn(p, " \t\r\n");
    if (*p++ != '[') return false;
    double values[8];
    for (uint8_t field = 0; field < 8; ++field) {
      char *end;
      values[field] = strtod(p, &end);
      if (end == p || !isfinite(values[field])) return false;
      p = end + strspn(end, " \t\r\n");
      if (*p++ != (field == 7 ? ']' : ',')) return false;
    }
    for (uint8_t field : {0, 1, 2, 5, 6, 7}) {
      if (values[field] < 0 || values[field] > UINT32_MAX || floor(values[field]) != values[field]) return false;
    }
    if (values[0] >= 64 || !validPin(values[0]) || (usedPins & (1ULL << int(values[0]))) ||
        values[1] > UINT16_MAX || values[2] > UINT16_MAX || values[6] > 64 || values[7] > 1 ||
        fabs(values[3]) > FLT_MAX || fabs(values[4]) > FLT_MAX) return false;
    usedPins |= 1ULL << int(values[0]);
    if (board) {
      const char *gpio = strstr(board, "\"GPIO\":[");
      if (!gpio) return false;
      gpio += 8;
      bool matched = false;
      for (uint8_t slot = 0; slot < 64; ++slot) {
        char *end;
        const long function = strtol(gpio, &end, 10);
        if (gpio == end) return false;
        if (Supla::Html::TemplateParameter::getGPIO(slot) == values[0]) matched = function == NewAdcPin;
        gpio = end + strspn(end, " \t\r\n");
        if (*gpio == ']') break;
        if (*gpio++ != ',') return false;
      }
      if (!matched) return false;
    }
    Settings s;
    s.adc1 = values[1]; s.adc2 = values[2]; s.value1 = values[3]; s.value2 = values[4];
    s.interval = values[5]; s.samples = values[6]; s.clamp = values[7];
    if (!validSettings(s)) return false;
    if (apply) {
      sync();
      Record *record = nullptr;
      for (uint8_t i = 0; i < config.channelCount; ++i) {
        const auto &ch = config.channels[i];
        if (ch.type == CHANNEL_ADC && ch.gpio == values[0]) record = find(ch.group, records);
      }
      if (!record) return false;
      record->settings = s;
      dirty = true;
    }
    p += strspn(p, " \t\r\n");
    if (*p == ']') { ++p; return true; }
    if (*p++ != ',') return false;
  }
  return false;
}
}
#endif
