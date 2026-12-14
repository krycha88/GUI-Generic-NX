// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lighting_settings.h"

#ifdef SUPLA_RGBW
#include "device_config.h"
#include "output_startup.h"
#include "storage.h"
#include "../html/web_message.h"
#include "../language/language.h"
#include "../network/flash_web.h"
#include <supla-common/proto.h>
#include <supla/control/lighting_pwm_base.h>
#include <supla/storage/config_tags.h>
#include <bitset>
#include <stdlib.h>

#ifdef SUPLA_PCA9685
#include "../io_expander/io_expander.h"
#include <PCA9685.h>
#endif

namespace LightingSettings {
namespace {
constexpr char kKey[] = "lightPwm";
constexpr uint8_t kVersion = 1;
constexpr uint8_t kFirstPcaId = SUPLA_CHANNELMAXCOUNT;
constexpr uint8_t kGpioFrequencyId = 255;
constexpr uint8_t kStoredPcaCount = 5;
constexpr uint8_t kMaxRecords = SUPLA_CHANNELMAXCOUNT + kStoredPcaCount + 1;
constexpr uint16_t kGpioDefaultHz = 500;
constexpr uint16_t kPcaDefaultHz = 1000;
constexpr uint16_t kGpioMinHz = 100;
constexpr uint16_t kGpioMaxHz = 9000;
std::bitset<SUPLA_CHANNELMAXCOUNT> whiteChannels;
std::bitset<SUPLA_CHANNELMAXCOUNT> colorChannels;
bool hasGpioLighting = false;
uint16_t gpioDefaultHz = kGpioDefaultHz;
#ifdef SUPLA_PCA9685
constexpr uint8_t kPcaCount = Supla::IoExpander::MAX_DEVICES;
static_assert(kPcaCount <= kStoredPcaCount, "PCA9685 slots must fit in lighting settings");
#endif

struct Record {
  uint8_t id;
  uint8_t values[4];
};
static_assert(sizeof(Record) == 5, "Lighting configuration record size");

Record defaults(uint8_t id) {
  if (id < kFirstPcaId) return {id, {0, 100, 0, 100}};
  const uint16_t hz = id == kGpioFrequencyId ? gpioDefaultHz : kPcaDefaultHz;
  return {id, {uint8_t(hz), uint8_t(hz >> 8), 0, 0}};
}

uint16_t frequencyOf(const Record &record) {
  return record.values[0] | (uint16_t(record.values[1]) << 8);
}

uint8_t *data = nullptr;
uint8_t count = 0;
bool loaded = false;
bool changed = false;
bool invalid = false;

Record *records() {
  return reinterpret_cast<Record *>(data + 1);
}

Record *find(uint8_t id) {
  for (uint8_t i = 0; i < count; ++i)
    if (records()[i].id == id) return &records()[i];
  return nullptr;
}

Record get(uint8_t id) {
  auto *record = find(id);
  return record ? *record : defaults(id);
}

bool valid() {
  for (uint8_t i = 0; i < count; ++i) {
    const auto &record = records()[i];
    const auto *v = record.values;
    if (record.id < kFirstPcaId) {
      if (v[0] > v[1] || v[1] > 100 || v[2] > v[3] || v[3] > 100) return false;
      continue;
    }
    const auto hz = frequencyOf(record);
    if (record.id == kGpioFrequencyId) {
      if (hz < kGpioMinHz || hz > kGpioMaxHz) return false;
    } else {
      if (record.id >= kFirstPcaId + kStoredPcaCount) return false;
#ifdef SUPLA_PCA9685
      if (hz < PCA9685_MIN_FREQ || hz > PCA9685_MAX_FREQ) return false;
#endif
    }
  }
  return true;
}

bool load(Supla::Config &cfg) {
  if (loaded) return true;
  const int size = cfg.getBlobSize(kKey);
  if (size > 0) {
    if (size > 1 + kMaxRecords * int(sizeof(Record)) || (size - 1) % sizeof(Record)) return false;
    data = static_cast<uint8_t *>(malloc(size));
    if (!data || !cfg.getBlob(kKey, reinterpret_cast<char *>(data), size) || data[0] != kVersion)
      return false;
    count = (size - 1) / sizeof(Record);
    if (!valid()) return false;
  }
  loaded = true;
  return true;
}

bool active(unsigned id, unsigned index = 0) {
  if (id < kFirstPcaId) {
    if (index >= 4) return false;
    return index < 2 ? whiteChannels[id] : colorChannels[id];
  }
  if (index) return false;
  if (id == kGpioFrequencyId) return hasGpioLighting;
#ifdef SUPLA_PCA9685
  return id < kFirstPcaId + kPcaCount && Supla::IoExpander::isPca9685(id - kFirstPcaId);
#else
  return false;
#endif
}

bool update(uint8_t id, unsigned index, uint16_t value) {
  auto *stored = find(id);
  const auto record = stored ? *stored : defaults(id);
  if ((id < kFirstPcaId ? record.values[index] : frequencyOf(record)) == value) return true;
  if (!stored) {
    if (count >= kMaxRecords) return false;
    auto *next = static_cast<uint8_t *>(realloc(data, 1 + (count + 1) * sizeof(Record)));
    if (!next) return false;
    data = next;
    data[0] = kVersion;
    stored = &records()[count++];
    *stored = record;
  }
  stored->values[index] = uint8_t(value);
  if (id >= kFirstPcaId) stored->values[1] = uint8_t(value >> 8);
  changed = true;
  return true;
}

bool write(Supla::Config &cfg) {
  uint8_t used = 0;
  for (uint8_t i = 0; i < count; ++i) {
    const auto &record = records()[i];
    const auto initial = defaults(record.id);
    if (!memcmp(&record, &initial, sizeof(Record))) continue;
#ifdef SUPLA_PCA9685
    if (!active(record.id) && !active(record.id, 2)) continue;
#endif
    records()[used++] = record;
  }
  if (!used) return cfg.getBlobSize(kKey) <= 0 || cfg.eraseKey(kKey);
  return cfg.setBlob(kKey, reinterpret_cast<const char *>(data), 1 + used * sizeof(Record));
}

void field(Supla::WebSender *sender, const char *label, uint8_t id, uint8_t index,
           uint16_t value, uint16_t min = 0, uint16_t max = 100) {
  char key[16];
  snprintf(key, sizeof(key), "light%u_%u", id, index);
  labeledFieldP(sender, key, label, [&]() {
    sender->numberInput(key, Supla::NumericInputSpec{min, max, value, 1});
  });
}

void sendChannelTitle(Supla::WebSender *sender, uint8_t channel) {
  uint8_t group = 0;
  bool cold = false;
  char pins[48] = {};
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &pin = config.channels[i];
    if (pin.suplaChannelNumber != channel || pin.gpio < 0) continue;
    if ((pin.type >= CHANNEL_RGB_R && pin.type <= CHANNEL_RGB_B) ||
        pin.type == CHANNEL_CCT_WARM || pin.type == CHANNEL_CCT_COLD) {
      group = pin.group;
      if (pin.type == CHANNEL_CCT_COLD) cold = true;
      const size_t len = strlen(pins);
      snprintf(pins + len, sizeof(pins) - len, len ? ", %d" : "GPIO %d", pin.gpio);
    }
  }
#ifdef SUPLA_PCA9685
  if (!pins[0]) {
    using namespace Supla::IoExpander;
    for (uint8_t i = 0; i < MAX_PINS; ++i) {
      const auto *pin = getPinConfig(i);
      if (!pin) break;
      if (pin->suplaChannel != channel) continue;
      if ((pin->function >= PIN_RGB_R && pin->function <= PIN_RGB_B) ||
          pin->function == PIN_CCT_WARM || pin->function == PIN_CCT_COLD) {
        group = pin->group;
        if (pin->function == PIN_CCT_COLD) cold = true;
        const size_t len = strlen(pins);
        snprintf(pins + len, sizeof(pins) - len, "%sEX%u.P%u", len ? ", " : "",
                 pin->deviceSlot + 1u, pin->pin);
      }
    }
  }
#endif
  const char *type = cold ? PSTR("CCT") : nullptr;
  if (colorChannels[channel])
    type = !whiteChannels[channel] ? PSTR("RGB") : cold ? PSTR("RGB + CCT") : PSTR("RGBW");

  char title[32];
  if (group) {
    SUPLA_WEB_SNPRINTF(title, sizeof(title), S_DEVICE_GROUP " %u", group);
    sender->tag("h3").body(title);
  }
  if (type) sender->tag("h4").body(flashText(sender, type));
  if (pins[0]) sender->tag("h5").body(pins);
}
}

void release() {
  free(data);
  data = nullptr;
  count = 0;
  loaded = changed = invalid = false;
}

bool available() {
#ifdef SUPLA_PCA9685
  for (uint8_t slot = 0; slot < kPcaCount; ++slot)
    if (Supla::IoExpander::isPca9685(slot)) return true;
#endif
  return hasGpioLighting;
}

void send(Supla::WebSender *sender) {
  auto cfg = Supla::Storage::ConfigInstance();
  const bool pwmLoaded = cfg && load(*cfg);
  if (!pwmLoaded) sender->tag("p").body(flashText(sender, PSTR(S_LIGHTING_READ_ERROR)));
  if (pwmLoaded && hasGpioLighting) {
    sender->tag("h3").body(flashText(sender, PSTR(S_SHARED_PWM " · GPIO")));
    field(sender, PSTR(S_PWM_FREQUENCY_HZ), kGpioFrequencyId, 0,
          frequencyOf(get(kGpioFrequencyId)), kGpioMinHz, kGpioMaxHz);
  }
#ifdef SUPLA_PCA9685
  for (uint8_t slot = 0; pwmLoaded && slot < kPcaCount; ++slot) {
    if (!Supla::IoExpander::isPca9685(slot)) continue;
    char title[64];
    SUPLA_WEB_SNPRINTF(title, sizeof(title), S_SHARED_PWM " · " S_EXPANDER_FMT, slot + 1);
    sender->tag("h3").body(title);
    const uint8_t id = kFirstPcaId + slot;
    field(sender, PSTR(S_PWM_FREQUENCY_HZ), id, 0, frequencyOf(get(id)), PCA9685_MIN_FREQ, PCA9685_MAX_FREQ);
  }
#endif
  for (uint8_t channel = 0; channel < SUPLA_CHANNELMAXCOUNT; ++channel) {
    if (!whiteChannels[channel] && !colorChannels[channel]) continue;
    sendChannelTitle(sender, channel);
    OutputStartup::send(sender, channel);
    if (!pwmLoaded) continue;
    const auto record = get(channel);
    if (whiteChannels[channel]) {
      field(sender, PSTR(S_WHITE_BRIGHTNESS_MIN), channel, 0, record.values[0]);
      field(sender, PSTR(S_WHITE_BRIGHTNESS_MAX), channel, 1, record.values[1]);
    }
    if (colorChannels[channel]) {
      field(sender, PSTR(S_COLOR_BRIGHTNESS_MIN), channel, 2, record.values[2]);
      field(sender, PSTR(S_COLOR_BRIGHTNESS_MAX), channel, 3, record.values[3]);
    }
  }
  release();
}

bool handle(const char *key, const char *value) {
  if (strncmp(key, "light", 5)) return false;
  if (invalid) return true;
  unsigned id, index;
  char extra;
  char *end = nullptr;
  const long number = strtol(value, &end, 10);
  auto cfg = Supla::Storage::ConfigInstance();
  invalid = !cfg || end == value || *end || number < 0 || number > UINT16_MAX ||
            sscanf(key + 5, "%3u_%1u%c", &id, &index, &extra) != 2 ||
            (id < kFirstPcaId && number > 100) || !active(id, index) ||
            !load(*cfg) || !update(id, index, number);
  return true;
}

void save() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (invalid || !valid()) {
    WebMessage::error(PSTR(S_LIGHTING_INVALID));
  } else if (changed && cfg) {
    if (write(*cfg)) {
      cfg->saveWithDelay(1000);
      WebMessage::requireRestart();
    } else {
      WebMessage::error(PSTR(S_SAVE_FAILED));
    }
  }
  release();
}

void loadForStartup() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  uint32_t hz = kGpioDefaultHz;
  cfg->getUInt32(Supla::ConfigTag::PwmFrequencyTag, &hz);
  gpioDefaultHz = Supla::Control::LightingPwmBase::normalizePwmFrequency(
      hz > UINT16_MAX ? UINT16_MAX : hz, kGpioMinHz, kGpioMaxHz, 1);
  if (!load(*cfg)) release();
}

void configure(uint8_t channel, Supla::Control::LightingPwmBase *lighting,
               uint8_t outputCount, bool gpio) {
  if (channel >= SUPLA_CHANNELMAXCOUNT) return;
  whiteChannels[channel] = outputCount != 3;
  colorChannels[channel] = outputCount >= 3;
  if (gpio) {
    hasGpioLighting = true;
    if (const auto *setting = find(kGpioFrequencyId)) {
      const auto hz = frequencyOf(*setting);
      // SUPLA loads pwm_freq again in onLoadConfig().
      lighting->setMinPwmFrequency(hz);
      lighting->setMaxPwmFrequency(hz);
      lighting->setPwmFrequency(hz);
    }
  }
  const auto *record = find(channel);
  if (!record) return;
  const auto *v = record->values;
  lighting->setBrightnessRatioLimits(v[0] / 100.0f, v[1] / 100.0f)
      .setColorBrightnessRatioLimits(v[2] / 100.0f, v[3] / 100.0f);
}

#ifdef SUPLA_PCA9685
uint16_t frequency(uint8_t slot) {
  return frequencyOf(get(kFirstPcaId + slot));
}
#endif
}
#endif
