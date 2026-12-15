// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "i2c_sensor_parameter.h"
#include "../network/flash_web.h"
#include "../language/language.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "../html/web_message.h"
// ======================================================================
//   TYLKO WŁĄCZONE SENSORY TRAFIAJĄ DO LISTY
// ======================================================================
#ifdef SUPLA_I2C_SENSOR_UI
#include <Wire.h>
#ifdef SUPLA_TMP102
#include "TMP102.h"
#endif
#ifdef SUPLA_SHT3X
#include "SHT3x.h"
#endif

#ifdef SUPLA_TMP102
static constexpr I2CSensorDesc kTmp102Sensor = {
    I2C_SENSOR_TMP102, 0x48, "TMP102 (0x48-0x4B)", BASE_TEMP, BASE_NONE,
    /* alternateAddress */ 0, /* chipIdD0 */ 0, /* detect */ Supla::Sensor::TMP102::detect,
    /* lastAddress */ 0x4B};
#endif

const I2CSensorDesc i2cSensorList[] = {
#ifdef SUPLA_TMP102
    kTmp102Sensor,
#endif
#ifdef SUPLA_LM75
    {I2C_SENSOR_LM75, 0x48, "LM75 (0x48-0x4F)", BASE_TEMP, BASE_NONE,
     /* alternateAddress */ 0, /* chipIdD0 */ 0, /* detect */ nullptr, /* lastAddress */ 0x4F},
#endif

#ifdef SUPLA_VL53L0X
    {I2C_SENSOR_VL53L0X, 0x29, "VL53L0X", BASE_KPOP, BASE_NONE,
     /* alternateAddress */ 0, /* chipIdD0 */ 0, /* detect */ nullptr},
#endif

#ifdef SUPLA_BMP280
    {I2C_SENSOR_BMP280, 0x76, "BMP280 (0x76/0x77)", BASE_TEMP, BASE_PRESSURE,
     /* alternateAddress */ 0x77, /* chipIdD0 */ 0x58, /* detect */ nullptr},
#endif

#ifdef SUPLA_BMP180
    {I2C_SENSOR_BMP180, 0x77, "BMP180", BASE_TEMP, BASE_PRESSURE,
     /* alternateAddress */ 0, /* chipIdD0 */ 0x55, /* detect */ nullptr},
#endif

#ifdef SUPLA_BME280
    {I2C_SENSOR_BME280, 0x76, "BME280 (0x76/0x77)", BASE_TEMP_HUMID, BASE_PRESSURE,
     /* alternateAddress */ 0x77, /* chipIdD0 */ 0x60, /* detect */ nullptr},
#endif

#ifdef SUPLA_SHT4X
    {I2C_SENSOR_SHT4X, 0x44, "SHT4x (0x44/0x45)", BASE_TEMP_HUMID, BASE_NONE,
     /* alternateAddress */ 0x45, /* chipIdD0 */ 0, /* detect */ nullptr},
#endif

#ifdef SUPLA_SHT3X
    {I2C_SENSOR_SHT3X, 0x44, "SHT3x (0x44/0x45)", BASE_TEMP_HUMID, BASE_NONE,
     /* alternateAddress */ 0x45, /* chipIdD0 */ 0, /* detect */ Supla::Sensor::SHT3x::detect},
#endif

#ifdef SUPLA_AHT10
    {I2C_SENSOR_AHT10, 0x38, "AHT10", BASE_TEMP_HUMID, BASE_NONE,
     /* alternateAddress */ 0, /* chipIdD0 */ 0, /* detect */ nullptr},
#endif

#ifdef SUPLA_BH1750
    {I2C_SENSOR_BH1750, 0x23, "BH1750", BASE_KPOP, BASE_NONE,
     /* alternateAddress */ 0x5C, /* chipIdD0 */ 0, /* detect */ nullptr},
#endif

#ifdef SUPLA_INA219
    {I2C_SENSOR_INA219, 0x40, "INA219 DC energy meter", BASE_ELECTRICITY_METER, BASE_NONE,
     /* alternateAddress */ 0, /* chipIdD0 */ 0, /* detect */ nullptr},
#endif

#ifdef SUPLA_OLED
    {I2C_OLED, 0x3C, "OLED", BASE_NONE, BASE_NONE,
     /* alternateAddress */ 0x3D, /* chipIdD0 */ 0, /* detect */ nullptr},
#endif
};

const uint8_t i2cSensorListCount = sizeof(i2cSensorList) / sizeof(i2cSensorList[0]);

static I2CSensorLocation sensorLocations[i2cSensorListCount] = {};

I2CSensorLocation getI2CSensorLocation(I2CSensorType type) {
  for (uint8_t i = 0; i < i2cSensorListCount; ++i)
    if (i2cSensorList[i].type == type) return sensorLocations[i];
  return {0, 0};
}

I2CSensorLocation detectI2CSensor(const I2CSensorDesc &desc,
                                 I2CSensorLocation target, bool remember) {
  I2CSensorLocation location = {0, 0};
#ifdef SUPLA_SECOND_I2C
  const uint8_t busCount = 2;
#else
  const uint8_t busCount = 1;
#endif
  for (uint8_t bus = 1; bus <= busCount && !location.bus; ++bus) {
    if (target.bus && target.bus != bus) continue;
    if (getChannelGpio(CHANNEL_I2C_SDA, bus) == 255 ||
        getChannelGpio(CHANNEL_I2C_SCL, bus) == 255) continue;
    TwoWire *wire = &Wire;
#ifdef SUPLA_SECOND_I2C
    if (bus == 2) wire = &Wire1;
#endif
    const uint8_t addresses[] = {desc.address, desc.alternateAddress};
    const uint16_t addressCount = desc.lastAddress >= desc.address ?
        uint16_t(desc.lastAddress) - desc.address + 1 : 2;
    for (uint16_t i = 0; i < addressCount; ++i) {
      const uint8_t address = desc.lastAddress >= desc.address ?
          desc.address + i : addresses[i];
      if (target.address && target.address != address) continue;
      if (!address) continue;
      wire->beginTransmission(address);
      if (wire->endTransmission() != 0) continue;
      if (desc.chipIdD0) {
        wire->beginTransmission(address);
        wire->write(0xD0);
        if (wire->endTransmission(false) != 0 || wire->requestFrom(address, uint8_t(1)) != 1) continue;
        if (wire->read() != desc.chipIdD0) continue;
      }
      if (desc.detect && !desc.detect(wire, address)) continue;
      location = {bus, address};
      break;
    }
  }
  if (remember)
    for (uint8_t i = 0; i < i2cSensorListCount; ++i)
      if (i2cSensorList[i].type == desc.type) sensorLocations[i] = location;
  return location;
}

#ifdef SUPLA_TMP102
constexpr uint16_t kTmp102EnabledBit = 1u << 9;
constexpr uint8_t kTmp102LocationBase = 0x80;
#ifdef SUPLA_SECOND_I2C
constexpr uint8_t kTmp102LocationCount = 8;
#else
constexpr uint8_t kTmp102LocationCount = 4;
#endif

static I2CSensorLocation tmp102Location(uint8_t slot) {
  return {static_cast<uint8_t>(1 + slot / 4),
          static_cast<uint8_t>(0x48 + slot % 4)};
}

I2CSensorLocation configuredI2CSensorLocation(const I2CSensorConfig &sensor) {
  const uint8_t code = sensor.getTmp102Location();
  if (sensor.type != I2C_SENSOR_TMP102 || code < kTmp102LocationBase ||
      code >= kTmp102LocationBase + 8) return {};
  return tmp102Location(code - kTmp102LocationBase);
}

static bool saveTmp102Locations(uint16_t selected) {
  constexpr uint8_t automaticSlot = 8;
  constexpr uint16_t automatic = 1u << automaticSlot;
  constexpr uint16_t fixed = (1u << kTmp102LocationCount) - 1;
  if (selected > fixed && selected != automatic) return false;

  I2CSensorConfig previous[MAX_I2C_SENSORS];
  memcpy(previous, config.i2cSensors, sizeof(previous));
  const auto legacy = getI2CSensorLocation(I2C_SENSOR_TMP102);
  const uint8_t legacySlot = legacy.bus && selected != automatic
      ? (legacy.bus - 1) * 4 + legacy.address - 0x48 : automaticSlot;
  for (auto &sensor : config.i2cSensors) {
    if (sensor.type != I2C_SENSOR_TMP102) continue;
    const uint8_t slot = configuredI2CSensorLocation(sensor).bus
        ? sensor.getTmp102Location() - kTmp102LocationBase : legacySlot;
    if (sensor.enabled && (selected & (1u << slot))) {
      if (slot != automaticSlot) sensor.setTmp102Location(kTmp102LocationBase + slot);
      selected &= ~(1u << slot);
    } else {
      sensor = {};
    }
  }

  selected &= fixed;
  auto *entry = config.i2cSensors;
  const auto *end = entry + MAX_I2C_SENSORS;
  for (uint8_t slot = 0; selected && slot < kTmp102LocationCount; ++slot) {
    const uint16_t bit = 1u << slot;
    if (!(selected & bit)) continue;
    while (entry != end && entry->enabled) ++entry;
    if (entry == end || !detectI2CSensor(kTmp102Sensor, tmp102Location(slot), false).bus) break;
    const uint8_t channel = findFreeSensorChannel(kTmp102Sensor.base);
    if (channel == 0xFF) break;
    *entry++ = {I2C_SENSOR_TMP102, true, channel,
              static_cast<uint8_t>(kTmp102LocationBase + slot)};
    selected &= ~bit;
  }

  if (!selected) {
    if (memcmp(previous, config.i2cSensors, sizeof(previous)) == 0) return true;
    if (saveChannels()) {
      WebMessage::requireRestart();
      return true;
    }
  }
  memcpy(config.i2cSensors, previous, sizeof(previous));
  return false;
}
#endif

// ======================================================================
//   KOD HTML — DYNAMICZNIE TWORZONY NA PODSTAWIE LISTY
// ======================================================================

namespace Supla {
namespace Html {

I2CSensorParameter::I2CSensorParameter() : Supla::CustomHtmlElement("/i2c-sensors", HTML_SECTION_BUTTON_AFTER) {
}

bool I2CSensorParameter::isTypeEnabledInConfig(I2CSensorType t) {
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    if (config.i2cSensors[i].type == t && config.i2cSensors[i].enabled)
      return true;
  }
  return false;
}

void I2CSensorParameter::send(Supla::WebSender *sender) {
  sender->tag("button").attr("type", "button").attr("onclick", "location.href='/i2c-sensors'").body("I2C Sensors");
}

void I2CSensorParameter::sendCustom(Supla::WebSender *sender) {
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/i2c-sensors").attr("id", "i2c-form").close();
  sender->tag("style").body("#i2c-form .form-field{border-top:0}"
                            "#i2c-form .i2c-sensor+.i2c-sensor{border-top:1px solid #00d150;margin:0 -10px;padding:0 10px}");

  auto sendSensor = [&](uint8_t idx) {
    const auto &d = i2cSensorList[idx];
    auto section = sender->tag("div");
    section.attr("class", "i2c-sensor").close();

#ifdef SUPLA_TMP102
    if (d.type == I2C_SENSOR_TMP102) {
      const bool enabled = scanTmp102 || isTypeEnabledInConfig(d.type);
      scanTmp102 = false;
      char enabledValue[4];
      snprintf(enabledValue, sizeof(enabledValue), "%u", unsigned(kTmp102EnabledBit));
      sender->formField([&]() {
        sender->voidTag("input").attr("type", "hidden")
            .attr("name", "tmp102").attr("value", "0").finish();
        sender->labelFor("tmp102_enabled", d.label);
        sender->tag("label").body([&]() {
          sender->tag("span").attr("class", "switch").body([&]() {
            sender->checkboxInput("tmp102", "tmp102_enabled", enabled, enabledValue);
            sender->tag("span").attr("class", "slider").body("");
          });
        });
      }, "form-field right-checkbox");
      if (!enabled) {
        section.end();
        return;
      }
      const auto legacy = getI2CSensorLocation(d.type);
      bool hasEntries = false;
      for (uint8_t slot = 0; slot <= 8; ++slot) {
        const bool automatic = slot == 8;
        const auto target = tmp102Location(slot);
        const I2CSensorConfig *saved = nullptr;
        for (const auto &sensor : config.i2cSensors) {
          if (sensor.type != d.type || !sensor.enabled) continue;
          if (configuredI2CSensorLocation(sensor).bus ? sensor.getTmp102Location() == kTmp102LocationBase + slot :
              automatic ? !legacy.bus : legacy.bus == target.bus && legacy.address == target.address) {
            saved = &sensor;
            break;
          }
        }
        const bool detected = slot < kTmp102LocationCount &&
                              detectI2CSensor(d, target, false).bus;
        if (!detected && !saved) continue;
        hasEntries = true;
        char label[80], value[5], id[12];
        if (automatic)
          snprintf(label, sizeof(label), "TMP102 [%u] - %s", saved->suplaChannelNumber, S_UNAVAILABLE);
        else if (saved)
          snprintf(label, sizeof(label), "I2C %u - 0x%02X [%u]%s", target.bus, target.address,
                   saved->suplaChannelNumber, detected ? "" : " - " S_UNAVAILABLE);
        else
          snprintf(label, sizeof(label), "I2C %u - 0x%02X", target.bus, target.address);
        snprintf(value, sizeof(value), "%u", 1u << slot);
        snprintf(id, sizeof(id), "tmp102_%u", slot);
        sender->formField([&]() {
          sender->labelFor(id, label);
          sender->tag("label").body([&]() {
            sender->tag("span").attr("class", "switch").body([&]() {
              sender->checkboxInput("tmp102", id, saved != nullptr, value);
              sender->tag("span").attr("class", "slider").body("");
            });
          });
        }, "form-field right-checkbox");
      }
      if (!hasEntries) sender->tag("p").body(S_NO_DEVICES);
      section.end();
      return;
    }
#endif

    char name[24];
    snprintf(name, sizeof(name), "i2c_%u", idx);

    int16_t suplaCh = -1;
    bool enabled = false;

    for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
      auto &cfg = config.i2cSensors[i];
      if (cfg.type == d.type && cfg.type != I2C_SENSOR_NONE) {
        suplaCh = cfg.suplaChannelNumber;
        enabled = cfg.enabled;
        break;
      }
    }

    char label[96];
    const auto location = getI2CSensorLocation(d.type);
    snprintf(label, sizeof(label), "%s", d.label);
    if (location.bus || !enabled) {
      const size_t length = strlen(label);
      snprintf(label + length, sizeof(label) - length, " (0x%02X)",
               location.bus ? location.address : d.address);
    }
    if (suplaCh >= 0 && suplaCh != 0xFF) {
      const size_t length = strlen(label);
      snprintf(label + length, sizeof(label) - length, " [%d]", suplaCh);
    }
    const size_t length = strlen(label);
    if (location.bus)
      snprintf(label + length, sizeof(label) - length, " - I2C %u", location.bus);
    else if (enabled)
      snprintf(label + length, sizeof(label) - length, " - %s", S_UNKNOWN);

    sender->formField([&]() {
      sender->voidTag("input")
          .attr("type", "hidden")
          .attr("name", name)
          .attr("value", "0")
          .finish();
#ifdef SUPLA_VL53L0X
      if (d.type == I2C_SENSOR_VL53L0X) {
        sender->tag("label").attr("for", name).body([&]() {
          sender->tag("a").attr("href", "/vl53l0x").body(label);
        });
      } else
#endif
        sender->labelFor(name, label);
      sender->tag("label").body([&]() {
        sender->tag("span").attr("class", "switch").body([&]() {
          sender->checkboxInput(name, name, enabled, "1");
          sender->tag("span").attr("class", "slider").body("");
        });
      });
    }, "form-field right-checkbox");
#ifdef SUPLA_BME280
    if (d.type == I2C_SENSOR_BME280) {
      char altitude[16] = {};
      int32_t meters = 0;
      auto cfg = Supla::Storage::ConfigInstance();
      if (cfg && cfg->getInt32("bme_alt", &meters))
        snprintf(altitude, sizeof(altitude), "%ld", static_cast<long>(meters));
      sender->formField([&]() {
        labelForP(sender, "bme_alt", PSTR(S_BME_ALTITUDE));
        sender->voidTag("input").attr("type", "number").attr("id", "bme_alt")
            .attr("name", "bme_alt").attr("min", "-500").attr("max", "9000")
            .attr("step", "1").attr("value", altitude)
            .attrStatic("title", PSTR(S_BME_ALTITUDE_TITLE)).finish();
      });
    }
#endif
#ifdef SUPLA_BMP280
    if (d.type == I2C_SENSOR_BMP280) {
      char altitude[16] = {};
      int32_t meters = 0;
      auto cfg = Supla::Storage::ConfigInstance();
      if (cfg && cfg->getInt32("bmp_alt", &meters))
        snprintf(altitude, sizeof(altitude), "%ld", static_cast<long>(meters));
      sender->formField([&]() {
        labelForP(sender, "bmp_alt", PSTR(S_BMP_ALTITUDE));
        sender->voidTag("input").attr("type", "number").attr("id", "bmp_alt")
            .attr("name", "bmp_alt").attr("min", "-500").attr("max", "9000")
            .attr("step", "1").attr("value", altitude)
            .attrStatic("title", PSTR(S_BME_ALTITUDE_TITLE)).finish();
      });
    }
#endif
    section.end();
  };

#if defined(SUPLA_OLED) || defined(SUPLA_DS1307)
  auto devices = sender->tag("div");
  devices.attr("class", "box").close();
  sender->tag("h3").body("I2C Devices");
#ifdef SUPLA_OLED
  for (uint8_t idx = 0; idx < i2cSensorListCount; idx++) {
    if (i2cSensorList[idx].type == I2C_OLED) {
      sendSensor(idx);
      break;
    }
  }
#endif
#ifdef SUPLA_DS1307
  sender->tag("p").body(flashText(sender, PSTR(S_DS1307_AUTO_START)));
#endif
  devices.end();
#endif

  bool hasSensors = false;
  for (uint8_t idx = 0; idx < i2cSensorListCount; idx++) {
#ifdef SUPLA_OLED
    if (i2cSensorList[idx].type == I2C_OLED)
      continue;
#endif
    hasSensors = true;
    break;
  }

  if (hasSensors) {
    auto sensors = sender->tag("div");
    sensors.attr("class", "box").close();
    sender->tag("h3").body("I2C Sensors");
    for (uint8_t idx = 0; idx < i2cSensorListCount; idx++) {
#ifdef SUPLA_OLED
      if (i2cSensorList[idx].type == I2C_OLED)
        continue;
#endif
      sendSensor(idx);
    }
    sensors.end();
  }

  sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
  form.end();
}

bool I2CSensorParameter::handleResponse(const char *key, const char *value) {
#ifdef SUPLA_TMP102
  if (strcmp(key, "tmp102") == 0) {
    char *end = nullptr;
    const long mask = strtol(value, &end, 10);
    if (end == value || *end || mask < 0 || mask > kTmp102EnabledBit ||
        (mask && (mask & (mask - 1)))) return false;
    if (pendingTmp102 < 0) pendingTmp102 = 0;
    pendingTmp102 |= mask;
    return true;
  }
#endif
#ifdef SUPLA_BME280
  if (strcmp(key, "bme_alt") == 0) {
    auto cfg = Supla::Storage::ConfigInstance();
    if (!cfg)
      return false;
    int32_t previousAltitude = 0;
    const bool hadAltitude = cfg->getInt32("bme_alt", &previousAltitude);
    if (*value == '\0') {
      if (!hadAltitude) return true;
      if (!cfg->eraseKey("bme_alt")) return false;
    } else {
      char *end = nullptr;
      const long meters = strtol(value, &end, 10);
      if (end == value || *end != '\0' || meters < -500 || meters > 9000)
        return false;
      if (hadAltitude && previousAltitude == meters) return true;
      if (!cfg->setInt32("bme_alt", static_cast<int32_t>(meters)))
        return false;
    }
    cfg->saveWithDelay(5000);
    WebMessage::requireRestart();
    return true;
  }
#endif
#ifdef SUPLA_BMP280
  if (strcmp(key, "bmp_alt") == 0) {
    auto cfg = Supla::Storage::ConfigInstance();
    if (!cfg)
      return false;
    int32_t previousAltitude = 0;
    const bool hadAltitude = cfg->getInt32("bmp_alt", &previousAltitude);
    if (*value == '\0') {
      if (!hadAltitude) return true;
      if (!cfg->eraseKey("bmp_alt")) return false;
    } else {
      char *end = nullptr;
      const long meters = strtol(value, &end, 10);
      if (end == value || *end != '\0' || meters < -500 || meters > 9000)
        return false;
      if (hadAltitude && previousAltitude == meters) return true;
      if (!cfg->setInt32("bmp_alt", static_cast<int32_t>(meters)))
        return false;
    }
    cfg->saveWithDelay(5000);
    WebMessage::requireRestart();
    return true;
  }
#endif
  if (strncmp(key, "i2c_", 4) != 0)
    return false;

  int listIdx = atoi(key + 4);
  if (listIdx < 0 || listIdx >= i2cSensorListCount)
    return false;

  const auto type = i2cSensorList[listIdx].type;
#ifdef SUPLA_VL53L0X
  if (type == I2C_SENSOR_VL53L0X) {
    pendingVlEnabled = atoi(value) != 0;
    return true;
  }
#endif
  return setSensorEnabled(type, atoi(value) != 0);
}

#if defined(SUPLA_VL53L0X) || defined(SUPLA_TMP102)
void I2CSensorParameter::onProcessingEnd() {
#ifdef SUPLA_TMP102
  if (pendingTmp102 >= 0) {
    scanTmp102 = pendingTmp102 & kTmp102EnabledBit;
    const uint16_t selected = scanTmp102 ? pendingTmp102 & ~kTmp102EnabledBit : 0;
    pendingTmp102 = -1;
    if ((selected || isTypeEnabledInConfig(I2C_SENSOR_TMP102)) &&
        !saveTmp102Locations(selected))
      WebMessage::error(PSTR(S_SAVE_FAILED));
  }
#endif
#ifdef SUPLA_VL53L0X
  if (pendingVlEnabled < 0) return;
  const bool enabled = pendingVlEnabled;
  pendingVlEnabled = -1;
  if (!setSensorEnabled(I2C_SENSOR_VL53L0X, enabled))
    WebMessage::error(PSTR(S_VL_SAVE_FAILED));
  else
    WebMessage::success(PSTR(S_VL_SAVED));
#endif
}
#endif

bool I2CSensorParameter::setSensorEnabled(I2CSensorType type, bool enabled) {
  const I2CSensorDesc *description = nullptr;
  for (uint8_t i = 0; i < i2cSensorListCount; ++i)
    if (i2cSensorList[i].type == type) description = &i2cSensorList[i];
  if (!description) return false;
  const auto &desc = *description;
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    if (config.i2cSensors[i].type == desc.type) {
      const bool changed = config.i2cSensors[i].enabled != enabled;
      if (enabled && !config.i2cSensors[i].enabled && desc.base != BASE_NONE) {
        const bool hasSecondary = desc.secondaryBase != BASE_NONE;
        const uint8_t primary = config.i2cSensors[i].suplaChannelNumber;
        const uint8_t secondary = config.i2cSensors[i].pressureChannelNumber;
        if (primary == 0xFF || isSuplaChannelConfigured(primary) ||
            (hasSecondary && (secondary == 0xFF || secondary == primary ||
                              isSuplaChannelConfigured(secondary)))) {
          const uint8_t newPrimary = findFreeSensorChannel(desc.base);
          const uint8_t newSecondary = hasSecondary ?
              findFreeSensorChannel(desc.secondaryBase, 1, newPrimary) : 0xFF;
          if (newPrimary == 0xFF || (hasSecondary && newSecondary == 0xFF)) return false;
          config.i2cSensors[i].suplaChannelNumber = newPrimary;
          config.i2cSensors[i].pressureChannelNumber = newSecondary;
        }
      }
      config.i2cSensors[i].enabled = enabled;
      saveChannels();
      if (changed) WebMessage::requireRestart();
      return true;
    }
  }

  if (enabled) {
    for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
      if (config.i2cSensors[i].type == I2C_SENSOR_NONE || !config.i2cSensors[i].enabled) {
        const uint8_t primary = desc.base == BASE_NONE ? 0xFF :
            findFreeSensorChannel(desc.base);
        const uint8_t secondary = desc.secondaryBase == BASE_NONE ? 0xFF :
            findFreeSensorChannel(desc.secondaryBase, 1, primary);
        if ((desc.base != BASE_NONE && primary == 0xFF) ||
            (desc.secondaryBase != BASE_NONE && secondary == 0xFF)) return false;
        config.i2cSensors[i].type = desc.type;
        config.i2cSensors[i].enabled = true;
        config.i2cSensors[i].suplaChannelNumber = primary;
        config.i2cSensors[i].pressureChannelNumber = secondary;
        saveChannels();
        WebMessage::requireRestart();
        return true;
      }
    }
  }

  return !enabled;
}

}  // namespace Html
}  // namespace Supla
#endif  // SUPLA_I2C_SENSOR_UI
