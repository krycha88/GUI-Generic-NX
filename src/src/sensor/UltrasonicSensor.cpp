// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "UltrasonicSensor.h"

#ifdef SUPLA_ULTRASONIC

#include "../device/device_config.h"
#include "../device/gpio_board_profiles.h"
#include "../html/web_message.h"
#include "../network/flash_web.h"
#include <stdlib.h>
#include <string.h>
#include "../network/lan_config.h"
#include <supla/storage/config.h>
#include <supla/storage/storage.h>

void IRAM_ATTR Supla::Sensor::UltrasonicSensor::onEcho(void *arg) {
  auto *sensor = static_cast<UltrasonicSensor *>(arg);
#ifdef ARDUINO_ARCH_ESP32
  portENTER_CRITICAL_ISR(&sensor->mux);
  const bool high = gpio_get_level(static_cast<gpio_num_t>(sensor->echoPin));
#else
  const bool high = digitalRead(sensor->echoPin);
#endif
  const uint32_t now = micros();
  if (sensor->capture == Capture::Rise && high) {
    sensor->echoStart = now;
    sensor->capture = Capture::Fall;
  } else if (sensor->capture == Capture::Fall && !high) {
    sensor->echoWidth = now - sensor->echoStart;
    sensor->echoEnd = now;
    sensor->capture = Capture::Done;
  }
#ifdef ARDUINO_ARCH_ESP32
  portEXIT_CRITICAL_ISR(&sensor->mux);
#endif
}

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
Supla::Sensor::UltrasonicSensor *sensor = nullptr;
}

void load() {
  if (loaded) return;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  loaded = true;
  StoredSettings candidate;
  const int size = cfg->getBlobSize(configKey);
  const bool read = (size == static_cast<int>(1 + offsetof(Settings, tankEmpty)) ||
                    size == static_cast<int>(sizeof(StoredSettings))) &&
      cfg->getBlob(configKey, reinterpret_cast<char *>(&candidate), size);
  if (read && candidate.enabled <= 1 &&
      size == static_cast<int>(1 + settingsSize(candidate.settings)) &&
      validSettings(candidate.settings)) {
    stored = candidate.settings;
    configured = candidate.enabled;
  }
}

const Settings &getSettings() { return stored; }
bool isConfigured() { return configured; }

const ChannelConfig *getGpioConfig(int8_t &echoPin) {
  const ChannelConfig *trigger = nullptr;
  uint8_t triggers = 0;
  uint8_t echoes = 0;
  echoPin = -1;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channelBase(channel.type) == CHANNEL_ULTRASONIC_TRIG) {
      trigger = &channel;
      ++triggers;
    } else if (channelBase(channel.type) == CHANNEL_ULTRASONIC_ECHO) {
      echoPin = channel.gpio;
      ++echoes;
    }
  }
  if (echoes != 1) echoPin = -1;
  if (triggers != 1 || echoes != 1) return nullptr;
  if (trigger->suplaChannelNumber < BASE_KPOP || trigger->suplaChannelNumber >= BASE_RGBW)
    return nullptr;
  return trigger;
}

bool validPin(int pin, bool output) {
  if (pin < 0 || Supla::Html::lanPinFunction(pin)) return false;
  bool listed = false;
  for (size_t i = 0; i < gpioListSize; ++i) {
    if (getGpioInfo(i).gpio == pin) listed = true;
  }
  if (!listed) return false;
#ifdef ARDUINO_ARCH_ESP8266
  return pin <= (output ? 16 : 15) && (pin < 6 || pin > 11);
#else
  return output ? GPIO_IS_VALID_OUTPUT_GPIO(pin) : GPIO_IS_VALID_GPIO(pin);
#endif
}

bool pinsAvailable(int8_t trigPin, int8_t echoPin) {
  if (trigPin == echoPin || !validPin(trigPin, true) || !validPin(echoPin, false)) return false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if ((channelBase(channel.type) == CHANNEL_ULTRASONIC_TRIG && channel.gpio == trigPin) ||
        (channelBase(channel.type) == CHANNEL_ULTRASONIC_ECHO && channel.gpio == echoPin)) continue;
    if (channel.type != CHANNEL_NONE &&
        (channel.gpio == trigPin || channel.gpio == echoPin)) return false;
  }
  return true;
}

bool save(Settings settings, bool enabled) {
  load();
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !validSettings(settings)) return false;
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

void begin() {
  load();
  if (!configured || sensor) return;
  int8_t echoPin;
  const auto *trigger = getGpioConfig(echoPin);
  if (!trigger || !pinsAvailable(trigger->gpio, echoPin)) return;
  if (!isSuplaChannelRangeAvailable(trigger->suplaChannelNumber, 1, trigger)) return;
  sensor = new Supla::Sensor::UltrasonicSensor(stored, *trigger, echoPin);
}

}

namespace Supla {
namespace Html {

UltrasonicParameter::UltrasonicParameter()
    : Supla::CustomHtmlElement("/ultrasonic", HTML_SECTION_BUTTON_AFTER) {
  Ultrasonic::load();
}

void UltrasonicParameter::send(Supla::WebSender *sender) {
  sender->tag("button").attrStatic("type", PSTR("button"))
      .attrStatic("onclick", PSTR("location.href='/ultrasonic'")).body([&]() {
        sender->sendStatic(PSTR("Ultrasonic"));
      });
}

void UltrasonicParameter::sendCustom(Supla::WebSender *sender) {
  const auto &settings = Ultrasonic::getSettings();
  auto form = sender->tag("form");
  form.attrStatic("method", PSTR("POST")).attrStatic("action", PSTR("/ultrasonic")).close();
  auto number = [&](const char *name, const char *label, uint16_t value, bool cm) {
    const uint16_t lower = settings.model == 1 ? 2000 : 200;
    if (cm && value < lower) value = lower;
    char buffer[16];
    if (cm) SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), "%u.%02u", value / 100, value % 100);
    else SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), "%u", value);
    sender->formField([&]() {
      sender->tag("label").attrStatic("for", name).body([&]() { sender->sendStatic(label); });
      sender->voidTag("input").attrStatic("type", PSTR("number"))
          .attrStatic("id", name).attrStatic("name", name)
          .attrStatic("min", cm ? (settings.model == 1 ? PSTR("20") : PSTR("2")) : PSTR("1"))
          .attrStatic("max", cm ? PSTR("600") : PSTR("65535"))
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
    sender->tag("h3").body([&]() { sender->sendStatic(PSTR("Ultrasonic")); });
    int8_t echoPin;
    const auto *trigger = Ultrasonic::getGpioConfig(echoPin);
    sender->tag("p").body([&]() {
      if (trigger && trigger->gpio >= 0 && echoPin >= 0) {
        char pins[64];
        SUPLA_WEB_SNPRINTF(pins, sizeof(pins), "TRIG: GPIO%d, ECHO: GPIO%d", trigger->gpio, echoPin);
        sender->send(pins);
      } else {
        sender->sendStatic(PSTR("Assign one TRIG and one ECHO in GPIO Functions."));
      }
    });
    sender->tag("a").attrStatic("href", PSTR("/gpio"))
        .body([&]() { sender->sendStatic(PSTR("GPIO Functions")); });
    select(PSTR("us_enabled"), PSTR("Enabled"), PSTR("Disabled"), PSTR("Enabled"),
           Ultrasonic::isConfigured());
    select(PSTR("us_model"), PSTR("Model"), PSTR("HC-SR04"), PSTR("JSN-SR04T"), settings.model);
    select(PSTR("us_tank"), PSTR("Function"), PSTR("Distance"), PSTR("Tank Level"), settings.mode);
    number(PSTR("us_min"), PSTR("Minimum distance [cm]"), settings.minDistance, true);
    number(PSTR("us_max"), PSTR("Maximum distance [cm]"), settings.maxDistance, true);
    number(PSTR("us_interval"), PSTR("Measurement interval [ms]"), settings.intervalMs, false);
  }
  {
    auto box = sender->tag("section");
    box.attrStatic("class", PSTR("box")).attrStatic("id", PSTR("us-calibration")).close();
    sender->tag("h3").body([&]() { sender->sendStatic(PSTR("Tank Level calibration")); });
    number(PSTR("us_empty"), PSTR("D0: empty tank distance [cm]"), settings.tankEmpty, true);
    number(PSTR("us_full"), PSTR("D100: full tank distance [cm]"), settings.tankFull, true);
  }
  Supla::sendFlash(sender, PSTR("<script>"
      "function ultrasonicUpdate(){var lower=document.getElementById('us_model').value==='1'?20:2;"
      "document.querySelectorAll('#us_min,#us_max,#us_empty,#us_full').forEach(function(input){"
      "input.min=lower;if(Number(input.value)<lower)input.value=lower.toFixed(2);});"
      "var box=document.getElementById('us-calibration');"
      "box.hidden=document.getElementById('us_tank').value!=='1';"
      "box.querySelectorAll('input').forEach(function(input){input.disabled=box.hidden;});}"
      "['us_model','us_tank'].forEach(function(id){"
      "document.getElementById(id).addEventListener('change',ultrasonicUpdate);});"
      "ultrasonicUpdate();"
      "</script>"));
  sender->tag("button").attrStatic("type", PSTR("submit"))
      .body([&]() { sender->sendStatic(PSTR("Save")); });
  form.end();
}

bool UltrasonicParameter::handleResponse(const char *key, const char *value) {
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
    pending = Ultrasonic::getSettings();
    enabled = Ultrasonic::isConfigured();
    invalid = false;
  }
  if (fields & (1U << field)) invalid = true;
  fields |= 1U << field;
  const bool cm = field == 3 || field == 4 || field == 6 || field == 7;
  char *end = nullptr;
  const double parsed = strtod(value, &end);
  const double scaled = cm ? parsed * 100.0 : parsed;
  if (end == value || *end || !isfinite(scaled) || scaled < 0 || scaled > 65535 ||
      ((field <= 2) && scaled > 1)) {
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
  if (!fields) return;
  const uint16_t required = pending.mode ? 0xFF : 0x3F;
  if (invalid || (fields & required) != required) {
    WebMessage::error("Invalid or incomplete ultrasonic form.");
  } else if (!Ultrasonic::validSettings(pending)) {
    WebMessage::error("Check distance range, interval and tank calibration.");
    if (pending.mode) {
      WebMessage::error(pending.model == 1 ?
          "Tank: min <= D100 < D0 <= max; D100 >= 20 cm." :
          "Tank: min <= D100 < D0 <= max; D100 >= 2 cm.");
    }
  } else if (!Ultrasonic::save(pending, enabled)) {
    WebMessage::error("Cannot save ultrasonic settings. Check GPIO Functions.");
  } else {
    WebMessage::success("Ultrasonic settings saved. Restart to apply.");
  }
  fields = 0;
}

}
}

#endif
