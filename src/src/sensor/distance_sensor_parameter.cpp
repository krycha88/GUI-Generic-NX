// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "distance_sensor_parameter.h"

#ifdef SUPLA_DISTANCE_SENSOR
#include "../device/device_config.h"
#ifdef SUPLA_ULTRASONIC
#include "UltrasonicSensor.h"
#endif
#include "../html/web_message.h"
#include "../network/flash_web.h"
#include <supla/sensor/general_purpose_measurement.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <stdlib.h>
#include <string.h>

namespace {
Supla::Sensor::GeneralPurposeMeasurement *measurementForChannel(int channel) {
  auto *element = Supla::Element::getElementByChannelNumber(channel);
  if (!element || !element->getChannel() ||
      element->getChannel()->getChannelType() != SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT)
    return nullptr;
  return static_cast<Supla::Sensor::GeneralPurposeMeasurement *>(element);
}
}

#ifdef SUPLA_ULTRASONIC
namespace Ultrasonic {
namespace {
struct __attribute__((packed)) StoredSettings {
  uint8_t enabled = 0;
  Settings settings;
};
static_assert(sizeof(StoredSettings) == 13, "Invalid ultrasonic storage size");
Settings stored;
bool loaded = false;
bool configured = false;
}

void load() {
  if (loaded) return;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  loaded = true;
  StoredSettings candidate;
  const int size = cfg->getBlobSize(configKey);
  if ((size == static_cast<int>(1 + offsetof(Settings, tankEmpty)) ||
       size == static_cast<int>(sizeof(StoredSettings))) &&
      cfg->getBlob(configKey, reinterpret_cast<char *>(&candidate), size) &&
      candidate.enabled <= 1 && candidate.settings.model < 2 &&
      size == static_cast<int>(1 + settingsSize(candidate.settings)) && validSettings(candidate.settings)) {
    stored = candidate.settings;
    configured = candidate.enabled;
  }
}

const Settings &getSettings() { return stored; }
bool isConfigured() { return configured; }

Supla::Sensor::GeneralPurposeMeasurement *measurement() {
  int8_t echoPin;
  const auto *trigger = getGpioConfig(echoPin);
  return trigger ? measurementForChannel(trigger->suplaChannelNumber) : nullptr;
}

bool save(Settings settings, bool enabled) {
  load();
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || settings.model > 1 || !validSettings(settings)) return false;
  int8_t echoPin;
  const auto *trigger = getGpioConfig(echoPin);
  if (enabled && (!trigger || !pinsAvailable(trigger->gpio, echoPin))) return false;
  if (!settings.mode) {
    settings.tankEmpty = Settings{}.tankEmpty;
    settings.tankFull = Settings{}.tankFull;
  }
  const size_t size = 1 + settingsSize(settings);
  if (cfg->getBlobSize(configKey) == static_cast<int>(size) && configured == enabled &&
      memcmp(&settings, &stored, sizeof(settings)) == 0) return true;
  StoredSettings record;
  record.enabled = enabled;
  record.settings = settings;
  if (!cfg->setBlob(configKey, reinterpret_cast<const char *>(&record), size)) return false;
  if (trigger && settings.mode != stored.mode) {
    char key[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
    Supla::Config::generateKey(key, trigger->suplaChannelNumber, "gpm_common");
    cfg->eraseKey(key);
  }
  stored = settings;
  configured = enabled;
  cfg->saveWithDelay(5000);
  return true;
}
}
#endif

#ifdef SUPLA_VL53L0X
namespace Vl53l0x {
namespace {
constexpr const char *configKey = "vl_dist1";
constexpr size_t settingsOffset = offsetof(Ultrasonic::Settings, mode);
Ultrasonic::Settings defaults() {
  Ultrasonic::Settings settings;
  settings.model = 2;
  settings.maxDistance = settings.tankEmpty = 20000;
  return settings;
}
Ultrasonic::Settings stored = defaults();
bool loaded = false;
int channelNumber() {
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; ++i)
    if (config.i2cSensors[i].type == I2C_SENSOR_VL53L0X)
      return config.i2cSensors[i].suplaChannelNumber;
  return -1;
}
}

void loadSettings() {
  if (loaded) return;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  loaded = true;
  auto candidate = defaults();
  const int size = cfg->getBlobSize(configKey);
  if ((size == static_cast<int>(offsetof(Ultrasonic::Settings, tankEmpty) - settingsOffset) ||
       size == static_cast<int>(sizeof(candidate) - settingsOffset)) &&
      cfg->getBlob(configKey, reinterpret_cast<char *>(&candidate) + settingsOffset, size) &&
      size == static_cast<int>(Ultrasonic::settingsSize(candidate) - settingsOffset) &&
      Ultrasonic::validSettings(candidate)) stored = candidate;
}

const Ultrasonic::Settings &getSettings() {
  loadSettings();
  return stored;
}
Supla::Sensor::GeneralPurposeMeasurement *measurement() {
  return measurementForChannel(channelNumber());
}

bool saveSettings(Ultrasonic::Settings settings) {
  loadSettings();
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || settings.model != 2 || !Ultrasonic::validSettings(settings)) return false;
  if (!settings.mode) {
    settings.tankEmpty = defaults().tankEmpty;
    settings.tankFull = defaults().tankFull;
  }
  const size_t size = Ultrasonic::settingsSize(settings) - settingsOffset;
  if (cfg->getBlobSize(configKey) == static_cast<int>(size) &&
      memcmp(&settings, &stored, sizeof(settings)) == 0) return true;
  if (!cfg->setBlob(configKey, reinterpret_cast<const char *>(&settings) + settingsOffset, size)) return false;
  const int channel = channelNumber();
  if (settings.mode != stored.mode && channel >= 0 && channel < SUPLA_CHANNELMAXCOUNT) {
    char key[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
    Supla::Config::generateKey(key, channel, "gpm_common");
    cfg->eraseKey(key);
  }
  stored = settings;
  cfg->saveWithDelay(5000);
  return true;
}
}
#endif

namespace Supla {
namespace Html {

UltrasonicParameter::UltrasonicParameter(bool vl53l0x)
    : Supla::CustomHtmlElement(vl53l0x ? "/vl53l0x" : "/ultrasonic", HTML_SECTION_BUTTON_AFTER),
      vl53l0x(vl53l0x) {
}

const Ultrasonic::Settings &UltrasonicParameter::settings() const {
#ifdef SUPLA_VL53L0X
  if (vl53l0x) {
    return Vl53l0x::getSettings();
  }
#endif
#ifdef SUPLA_ULTRASONIC
  Ultrasonic::load();
  return Ultrasonic::getSettings();
#else
  return Vl53l0x::getSettings();
#endif
}

Supla::Sensor::GeneralPurposeMeasurement *UltrasonicParameter::measurement() const {
#ifdef SUPLA_VL53L0X
  if (vl53l0x) return Vl53l0x::measurement();
#endif
#ifdef SUPLA_ULTRASONIC
  return Ultrasonic::measurement();
#else
  return nullptr;
#endif
}

void UltrasonicParameter::send(Supla::WebSender *sender) {
  sender->tag("button").attr("type", "button")
      .attr("onclick", vl53l0x ? "location.href='/vl53l0x'" : "location.href='/ultrasonic'")
      .body(vl53l0x ? "VL53L0X" : "Ultrasonic");
}

void UltrasonicParameter::sendCustom(Supla::WebSender *sender) {
  const auto &settings = this->settings();
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", getUrl()).close();
  auto number = [&](const char *name, const char *label, uint16_t value, bool cm) {
    char buffer[16];
    if (cm) SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), "%u.%02u", value / 100, value % 100);
    else SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), "%u", value);
    sender->formField([&]() {
      sender->tag("label").attrStatic("for", name).body([&]() { sender->sendStatic(label); });
      sender->voidTag("input").attrStatic("type", PSTR("number"))
          .attrStatic("id", name).attrStatic("name", name)
          .attrStatic("min", cm ? (settings.model == 1 ? PSTR("20") : PSTR("2")) : PSTR("1"))
          .attrStatic("max", cm ? (settings.model == 2 ? PSTR("200") : PSTR("600")) : PSTR("65535"))
          .attrStatic("step", cm ? PSTR("0.01") : PSTR("1"))
          .attr("value", buffer).attrStatic("required", PSTR("required")).finish();
    });
  };
  auto select = [&](const char *name, const char *label, const char *first,
                    const char *second, bool selected) {
    sender->formField([&]() {
      sender->tag("label").attrStatic("for", name).body([&]() { sender->sendStatic(label); });
      sender->tag("select").attrStatic("name", name).attrStatic("id", name).body([&]() {
        sender->tag("option").attrStatic("value", PSTR("0")).attrIf("selected", !selected)
            .body([&]() { sender->sendStatic(first); });
        sender->tag("option").attrStatic("value", PSTR("1")).attrIf("selected", selected)
            .body([&]() { sender->sendStatic(second); });
      });
    });
  };
  {
    auto box = sender->tag("section");
    box.attrStatic("class", PSTR("box")).close();
    sender->tag("h3").body([&]() { sender->send(vl53l0x ? "VL53L0X" : "Ultrasonic"); });
    sender->tag("p").body([&]() {
#ifdef SUPLA_ULTRASONIC
      if (!vl53l0x) sender->sendStatic(PSTR("Assign TRIG/ECHO in GPIO Functions."));
#endif
#ifdef SUPLA_VL53L0X
      if (vl53l0x) sender->sendStatic(PSTR("Assign SDA/SCL in GPIO Functions; I2C address 0x29."));
#endif
    });
    sender->tag("a").attrStatic("href", PSTR("/gpio"))
        .body([&]() { sender->sendStatic(PSTR("GPIO Functions")); });
#ifdef SUPLA_VL53L0X
    if (vl53l0x) {
      sender->voidTag("input").attr("type", "hidden").attr("id", "us_model")
          .attr("name", "us_model").attr("value", "2").finish();
      sender->tag("p").body([&]() {
        sender->tag("a").attr("href", "/i2c-sensors").body("Enable or disable in I2C Sensors");
      });
    }
#endif
#ifdef SUPLA_ULTRASONIC
    if (!vl53l0x) {
      select(PSTR("us_enabled"), PSTR("Enabled"), PSTR("Disabled"), PSTR("Enabled"),
             Ultrasonic::isConfigured());
      sender->formField([&]() {
        sender->labelFor("us_model", "Model");
        sender->tag("select").attr("name", "us_model").attr("id", "us_model").body([&]() {
          sender->tag("option").attr("value", "0").attrIf("selected", settings.model == 0).body("HC-SR04");
          sender->tag("option").attr("value", "1").attrIf("selected", settings.model == 1).body("JSN-SR04T");
        });
      });
    }
#endif
    select(PSTR("us_tank"), PSTR("Function"), PSTR("Distance"), PSTR("Tank Level"), settings.mode);
    number(PSTR("us_min"), PSTR("Minimum distance [cm]"), settings.minDistance, true);
    number(PSTR("us_max"), PSTR("Maximum distance [cm]"), settings.maxDistance, true);
    number(PSTR("us_interval"), PSTR("Measurement interval [ms]"), settings.intervalMs, false);
    if (auto *sensor = measurement()) {
      char offset[24];
      snprintf(offset, sizeof(offset), "%.3f", sensor->getValueAdded() / 1000.0);
      sender->formField([&]() {
        sender->labelFor("ds_added", settings.mode ? "Measurement correction [%]" : "Measurement correction [cm]");
        sender->voidTag("input").attr("type", "number").attr("id", "ds_added").attr("name", "ds_added")
            .attr("min", "-100").attr("max", "100").attr("step", "0.001").attr("value", offset).finish();
      });
    }
  }
  {
    auto box = sender->tag("section");
    box.attrStatic("class", PSTR("box")).attrStatic("id", PSTR("us-calibration")).close();
    sender->tag("h3").body([&]() { sender->sendStatic(PSTR("Tank Level calibration")); });
    number(PSTR("us_empty"), PSTR("D0: empty tank distance [cm]"), settings.tankEmpty, true);
    number(PSTR("us_full"), PSTR("D100: full tank distance [cm]"), settings.tankFull, true);
  }
  Supla::sendFlash(sender, PSTR("<script>"
      "var originalModel=document.getElementById('us_model').value,originalMode=document.getElementById('us_tank').value;"
      "function ultrasonicUpdate(){var model=document.getElementById('us_model').value;var lower=model==='1'?20:2;"
      "var upper=model==='2'?200:model==='1'?600:400;"
      "document.querySelectorAll('#us_min,#us_max,#us_empty,#us_full').forEach(function(input){"
      "input.min=lower;input.max=upper;if(Number(input.value)<lower)input.value=lower.toFixed(2);"
      "if(Number(input.value)>upper)input.value=upper.toFixed(2);});"
      "var box=document.getElementById('us-calibration');"
      "box.hidden=document.getElementById('us_tank').value!=='1';"
      "box.querySelectorAll('input').forEach(function(input){input.disabled=box.hidden;});"
      "var correction=document.getElementById('ds_added');if(correction)correction.disabled="
      "model!==originalModel||document.getElementById('us_tank').value!==originalMode;}"
      "['us_model','us_tank'].forEach(function(id){"
      "document.getElementById(id).addEventListener('change',ultrasonicUpdate);});"
      "ultrasonicUpdate();"
      "</script>"));
  sender->tag("button").attrStatic("type", PSTR("submit"))
      .body([&]() { sender->sendStatic(PSTR("Save")); });
  form.end();
}

bool UltrasonicParameter::handleResponse(const char *key, const char *value) {
  if (!strcmp(key, "ds_added")) {
    char *end = nullptr;
    const double parsed = strtod(value, &end);
    if (correctionSet || end == value || *end || !isfinite(parsed) || parsed < -100 || parsed > 100)
      invalid = true;
    else
      correction = static_cast<int64_t>(round(parsed * 1000.0));
    correctionSet = true;
    return true;
  }
  static const char names[][12] SUPLA_WEB_PROGMEM = {"us_enabled", "us_model", "us_tank",
      "us_min", "us_max", "us_interval", "us_empty", "us_full"};
  uint8_t field = 0;
  for (; field < 8; ++field) {
#ifdef ARDUINO_ARCH_ESP8266
    if (strcmp_P(key, names[field]) == 0) break;
#else
    if (strcmp(key, names[field]) == 0) break;
#endif
  }
  if (field == 8) return false;
  if (!fields) {
    pending = settings();
#ifdef SUPLA_ULTRASONIC
    enabled = !vl53l0x && Ultrasonic::isConfigured();
#endif
    if (!correctionSet) invalid = false;
  }
  if (fields & (1U << field)) invalid = true;
  fields |= 1U << field;
  const bool cm = field == 3 || field == 4 || field == 6 || field == 7;
  char *end = nullptr;
  const double parsed = strtod(value, &end);
  const double scaled = cm ? parsed * 100.0 : parsed;
  if (end == value || *end || !isfinite(scaled) || scaled < 0 || scaled > 65535 ||
      ((field == 0 || field == 2) && scaled > 1) || (field == 1 && scaled > 2)) {
    invalid = true;
    return true;
  }
  const uint16_t number = static_cast<uint16_t>(scaled + 0.5);
  if (fabs(scaled - number) > 0.000001) {
    invalid = true;
    return true;
  }
  switch (field) {
    case 0: enabled = number; break;
    case 1: pending.model = number; break;
    case 2: pending.mode = number; break;
    case 3: pending.minDistance = number; break;
    case 4: pending.maxDistance = number; break;
    case 5: pending.intervalMs = number; break;
    case 6: pending.tankEmpty = number; break;
    case 7: pending.tankFull = number; break;
  }
  return true;
}

void UltrasonicParameter::onProcessingEnd() {
  if (!fields) {
    correctionSet = false;
    invalid = false;
    return;
  }
  const auto &current = settings();
  const bool sameMeasurement = pending.model == current.model && pending.mode == current.mode;
  if ((vl53l0x && (pending.model != 2 || (fields & 1))) || (!vl53l0x && pending.model > 1)) invalid = true;
  const uint16_t required = (pending.mode ? 0xFF : 0x3F) & (vl53l0x ? ~1U : 0xFFFFU);
  if (invalid || (fields & required) != required) {
    WebMessage::error("Invalid or incomplete distance sensor form.");
  } else if (!Ultrasonic::validSettings(pending)) {
    WebMessage::error("Check distance range, interval and tank calibration.");
    if (pending.mode) {
      WebMessage::error(pending.model == 1 ?
          "Tank: min <= D100 < D0 <= max; D100 >= 20 cm." :
          "Tank: min <= D100 < D0 <= max; D100 >= 2 cm.");
    }
  } else {
    bool saved = false;
#ifdef SUPLA_VL53L0X
    if (vl53l0x) saved = Vl53l0x::saveSettings(pending);
#endif
#ifdef SUPLA_ULTRASONIC
    if (!vl53l0x) saved = Ultrasonic::save(pending, enabled);
#endif
    if (!saved) {
      WebMessage::error("Cannot save sensor settings. Check GPIO configuration.");
    } else {
      if (correctionSet && sameMeasurement) {
        if (auto *sensor = measurement()) sensor->setValueAdded(correction);
      }
      WebMessage::success("Sensor settings saved. Restart to apply.");
      WebMessage::requireRestart();
    }
  }
  fields = 0;
  correctionSet = false;
  invalid = false;
}

}
}

#endif
