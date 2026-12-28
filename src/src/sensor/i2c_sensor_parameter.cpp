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

const I2CSensorDesc i2cSensorList[] = {
#ifdef SUPLA_TMP102
    {I2C_SENSOR_TMP102, 0x48, "TMP102 (0x48-0x4B)", BASE_TEMP, BASE_NONE,
     /* alternateAddress */ 0, /* chipIdD0 */ 0, /* detect */ Supla::Sensor::TMP102::detect,
     /* lastAddress */ 0x4B},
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

#ifdef SUPLA_SECOND_I2C
constexpr uint8_t kSlotCount = 16;
#else
constexpr uint8_t kSlotCount = 8;
#endif

I2CSensorLocation I2CSensorDesc::location(uint8_t slot) const {
  if (!slot || slot > kSlotCount) return {};
  const uint8_t index = (slot - 1) % 8;
  uint8_t addr = address;
  if (lastAddress) {
    addr += index;
    if (addr > lastAddress) return {};
  } else if (index) {
    if (index != 1 || !alternateAddress) return {};
    addr = alternateAddress;
  }
  return {static_cast<uint8_t>(slot <= 8 ? 1 : 2), addr};
}

uint8_t I2CSensorDesc::slotFor(I2CSensorLocation target) const {
  if (!target.bus) return 0;
  for (uint8_t slot = 1; slot <= kSlotCount; ++slot)
    if (location(slot) == target) return slot;
  return 0;
}

const I2CSensorDesc *getI2CSensorDesc(I2CSensorType type) {
  for (const auto &desc : i2cSensorList)
    if (desc.type == type) return &desc;
  return nullptr;
}

TwoWire *getI2CSensorBus(uint8_t bus) {
  if (!bus || getChannelGpio(CHANNEL_I2C_SDA, bus) == 255 ||
      getChannelGpio(CHANNEL_I2C_SCL, bus) == 255) return nullptr;
#ifdef SUPLA_SECOND_I2C
  if (bus == 2) return &Wire1;
#endif
  return bus == 1 ? &Wire : nullptr;
}

static I2CSensorLocation automaticLocations[i2cSensorListCount] = {};

I2CSensorLocation getI2CSensorLocation(I2CSensorType type) {
  for (uint8_t i = 0; i < i2cSensorListCount; ++i)
    if (i2cSensorList[i].type == type) return automaticLocations[i];
  return {};
}

I2CSensorLocation getI2CSensorLocation(const I2CSensorConfig &sensor) {
  if (!sensor.slot) return getI2CSensorLocation(sensor.type);
  const auto *desc = getI2CSensorDesc(sensor.type);
  return desc ? desc->location(sensor.slot) : I2CSensorLocation{};
}

bool isI2CLocationInUse(I2CSensorLocation target, I2CSensorType type) {
  for (const auto &sensor : config.i2cSensors)
    if (sensor.enabled && sensor.type != type && getI2CSensorLocation(sensor) == target)
      return true;
  return false;
}

I2CSensorLocation detectI2CSensor(const I2CSensorDesc &desc,
                                 I2CSensorLocation target, bool remember) {
  I2CSensorLocation found = {};
  for (uint8_t slot = 1; slot <= kSlotCount; ++slot) {
    const auto candidate = desc.location(slot);
    if (!candidate.bus || (target.bus && target.bus != candidate.bus) ||
        (target.address && target.address != candidate.address)) continue;
    TwoWire *wire = getI2CSensorBus(candidate.bus);
    if (!wire || isI2CLocationInUse(candidate, desc.type)) continue;
    const uint8_t address = candidate.address;
    wire->beginTransmission(address);
    if (wire->endTransmission() != 0) continue;
    if (desc.chipIdD0) {
      wire->beginTransmission(address);
      wire->write(0xD0);
      if (wire->endTransmission(false) != 0 || wire->requestFrom(address, uint8_t(1)) != 1) continue;
      if (wire->read() != desc.chipIdD0) continue;
    }
    if (desc.detect && !desc.detect(wire, address)) continue;
    found = candidate;
    break;
  }
  if (remember) {
    for (uint8_t i = 0; i < i2cSensorListCount; ++i)
      if (i2cSensorList[i].type == desc.type) automaticLocations[i] = found;
  }
  return found;
}

constexpr uint8_t kEnable = 17;
constexpr uint8_t kSubmitted = 18;
static uint32_t selections[i2cSensorListCount] = {};
static_assert(i2cSensorListCount <= 16, "I2C scan mask too small");

static uint8_t selectedSlot(const I2CSensorConfig &sensor, const I2CSensorDesc &desc) {
  if (sensor.slot || desc.type == I2C_OLED) return sensor.slot;
  return desc.slotFor(getI2CSensorLocation(sensor.type));
}

static bool addSensor(const I2CSensorDesc &desc, uint8_t slot) {
  if (slot) {
    const auto target = desc.location(slot);
    if (!target.bus || desc.type == I2C_OLED || !detectI2CSensor(desc, target, false).bus)
      return false;
  }

  I2CSensorConfig *entry = nullptr;
  uint8_t primary = 0xFF;
  uint8_t secondary = 0xFF;
  for (auto &sensor : config.i2cSensors) {
    if (sensor.enabled) continue;
    if (sensor.type == desc.type && (!sensor.slot || sensor.slot == slot)) {
      entry = &sensor;
      primary = sensor.suplaChannelNumber;
      secondary = sensor.pressureChannelNumber;
      break;
    }
    if (!entry || entry->type != I2C_SENSOR_NONE) entry = &sensor;
  }
  if (!entry) return false;

  if (desc.base != BASE_NONE) {
    if (primary == 0xFF || !isSuplaChannelRangeAvailable(primary, 1))
      primary = findFreeSensorChannel(desc.base);
    if (primary == 0xFF) return false;
  }
  if (desc.secondaryBase != BASE_NONE) {
    if (secondary == 0xFF || secondary == primary || !isSuplaChannelRangeAvailable(secondary, 1))
      secondary = findFreeSensorChannel(desc.secondaryBase, 1, primary);
    if (secondary == 0xFF) return false;
  }
  *entry = {desc.type, true, slot, primary, secondary};
  return true;
}

static bool applySelections(uint32_t *selected) {
  for (uint8_t i = 0; i < i2cSensorListCount; ++i) {
    auto &mask = selected[i];
    if (!mask) continue;
    const auto &desc = i2cSensorList[i];
    const bool enabled = mask & (1UL << kEnable);
    mask = enabled ? mask & ((1UL << kEnable) - 1) : 0;
    if ((mask & 1) && mask != 1) return false;
    for (auto &sensor : config.i2cSensors) {
      if (sensor.type != desc.type || !sensor.enabled) continue;
      const uint8_t slot = selectedSlot(sensor, desc);
      if (slot && !desc.location(slot).bus) continue;
      const uint32_t bit = 1UL << slot;
      if (mask & bit) {
        if (mask != bit) sensor.slot = slot;
        mask &= ~bit;
      } else if (!enabled && !sensor.slot) {
        sensor.enabled = false;
      } else {
        sensor = {};
      }
    }
  }

  for (uint8_t i = 0; i < i2cSensorListCount; ++i) {
    for (uint8_t slot = 0; slot <= kSlotCount; ++slot) {
      if ((selected[i] & (1UL << slot)) && !addSensor(i2cSensorList[i], slot)) return false;
    }
  }
  return true;
}
static bool saveSelections(uint32_t *selected) {
  I2CSensorConfig previous[MAX_I2C_SENSORS];
  memcpy(previous, config.i2cSensors, sizeof(previous));
  if (applySelections(selected)) {
    if (memcmp(previous, config.i2cSensors, sizeof(previous)) == 0) return true;
    const uint8_t previousCount = config.i2cSensorCount;
    config.i2cSensorCount = 0;
    for (const auto &sensor : config.i2cSensors)
      if (sensor.type != I2C_SENSOR_NONE) ++config.i2cSensorCount;
    if (saveChannels()) {
      WebMessage::requireRestart();
      return true;
    }
    config.i2cSensorCount = previousCount;
  }
  memcpy(config.i2cSensors, previous, sizeof(previous));
  return false;
}

// ======================================================================
//   KOD HTML — DYNAMICZNIE TWORZONY NA PODSTAWIE LISTY
// ======================================================================

namespace Supla {
namespace Html {

#if defined(SUPLA_BME280) || defined(SUPLA_BMP280)
static void sendAltitude(WebSender *sender, const char *key, const char *label) {
  char altitude[16] = {};
  int32_t meters = 0;
  auto cfg = Supla::Storage::ConfigInstance();
  if (cfg && cfg->getInt32(key, &meters))
    snprintf(altitude, sizeof(altitude), "%ld", static_cast<long>(meters));
  sender->formField([&]() {
    labelForP(sender, key, label);
    sender->voidTag("input").attr("type", "number").attr("id", key)
        .attr("name", key).attr("min", "-500").attr("max", "9000")
        .attr("step", "1").attr("value", altitude)
        .attrStatic("title", PSTR(S_BME_ALTITUDE_TITLE)).finish();
  });
}

static bool saveAltitude(const char *key, const char *value) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  int32_t previous = 0;
  const bool hadAltitude = cfg->getInt32(key, &previous);
  if (!*value) {
    if (!hadAltitude) return true;
    if (!cfg->eraseKey(key)) return false;
  } else {
    char *end = nullptr;
    const long meters = strtol(value, &end, 10);
    if (end == value || *end || meters < -500 || meters > 9000) return false;
    if (hadAltitude && previous == meters) return true;
    if (!cfg->setInt32(key, static_cast<int32_t>(meters))) return false;
  }
  cfg->saveWithDelay(5000);
  WebMessage::requireRestart();
  return true;
}
#endif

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

    char name[16];
    snprintf(name, sizeof(name), "i2c_%u", idx);
    const bool enabled = (scanTypes & (1u << idx)) || isTypeEnabledInConfig(d.type);
    auto checkbox = [&](uint8_t option, const char *label, bool checked) {
      char id[24], value[4];
      snprintf(id, sizeof(id), "%s_%u", name, option);
      snprintf(value, sizeof(value), "%u", option);
      sender->formField([&]() {
#ifdef SUPLA_VL53L0X
        if (d.type == I2C_SENSOR_VL53L0X && option == kEnable) {
          sender->tag("label").attr("for", id).body([&]() {
            sender->tag("a").attr("href", "/vl53l0x").body(label);
          });
        } else
#endif
          sender->labelFor(id, label);
        sender->tag("label").body([&]() {
          sender->tag("span").attr("class", "switch").body([&]() {
            sender->checkboxInput(name, id, checked, value);
            sender->tag("span").attr("class", "slider").body("");
          });
        });
      }, "form-field right-checkbox");
    };
    char submitted[4];
    snprintf(submitted, sizeof(submitted), "%u", kSubmitted);
    sender->voidTag("input").attr("type", "hidden").attr("name", name).attr("value", submitted).finish();
    if (d.type == I2C_OLED) {
      char label[64];
      const auto location = getI2CSensorLocation(d.type);
      if (location.bus)
        snprintf(label, sizeof(label), "%s (0x%02X) - I2C %u", d.label, location.address, location.bus);
      else
        snprintf(label, sizeof(label), "%s%s", d.label, enabled ? " - " S_UNKNOWN : "");
      checkbox(kEnable, label, enabled);
      section.end();
      return;
    }

    checkbox(kEnable, d.label, enabled);
    if (enabled) {
      bool hasEntries = false;
      for (uint8_t slot = 0; slot <= kSlotCount; ++slot) {
        const auto target = d.location(slot);
        if (slot && !target.bus) continue;
        const I2CSensorConfig *saved = nullptr;
        for (const auto &sensor : config.i2cSensors) {
          if (sensor.type == d.type && sensor.enabled && selectedSlot(sensor, d) == slot) {
            saved = &sensor;
            break;
          }
        }
        const bool detected = slot && detectI2CSensor(d, target, false).bus;
        if (!saved && !detected) continue;
        hasEntries = true;
        char label[96], channels[16] = {};
        if (saved) {
          if (d.secondaryBase == BASE_NONE)
            snprintf(channels, sizeof(channels), " [%u]", saved->suplaChannelNumber);
          else
            snprintf(channels, sizeof(channels), " [%u, %u]", saved->suplaChannelNumber, saved->pressureChannelNumber);
        }
        if (slot)
          snprintf(label, sizeof(label), "I2C %u - 0x%02X%s%s", target.bus, target.address,
                   channels, detected ? "" : " - " S_UNAVAILABLE);
        else
          snprintf(label, sizeof(label), "Auto%s - %s", channels, S_UNAVAILABLE);
        checkbox(slot, label, saved != nullptr);
      }
      if (!hasEntries) sender->tag("p").body(S_NO_DEVICES);
    }
#ifdef SUPLA_BME280
    if (d.type == I2C_SENSOR_BME280) sendAltitude(sender, "bme_alt", PSTR(S_BME_ALTITUDE));
#endif
#ifdef SUPLA_BMP280
    if (d.type == I2C_SENSOR_BMP280) sendAltitude(sender, "bmp_alt", PSTR(S_BMP_ALTITUDE));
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

  scanTypes = 0;
  sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
  form.end();
}

bool I2CSensorParameter::handleResponse(const char *key, const char *value) {
#ifdef SUPLA_BME280
  if (strcmp(key, "bme_alt") == 0) {
    if (!saveAltitude("bme_alt", value)) invalid = true;
    return true;
  }
#endif
#ifdef SUPLA_BMP280
  if (strcmp(key, "bmp_alt") == 0) {
    if (!saveAltitude("bmp_alt", value)) invalid = true;
    return true;
  }
#endif
  if (strncmp(key, "i2c_", 4) != 0) return false;
  char *end = nullptr;
  const long idx = strtol(key + 4, &end, 10);
  if (end == key + 4 || *end || idx < 0 || idx >= i2cSensorListCount) {
    invalid = true;
    return false;
  }
  const long option = strtol(value, &end, 10);
  if (end == value || *end || option < 0 || option > kSubmitted ||
      (option > kSlotCount && option < kEnable)) {
    invalid = true;
    return false;
  }
  selections[idx] |= 1UL << option;
  return true;
}

void I2CSensorParameter::onProcessingEnd() {
  scanTypes = 0;
  for (uint8_t i = 0; i < i2cSensorListCount; ++i) {
    if (selections[i] && !(selections[i] & (1UL << kSubmitted))) invalid = true;
    if (!(selections[i] & (1UL << kEnable))) continue;
    if (i2cSensorList[i].type == I2C_OLED)
      selections[i] |= 1;
    else
      scanTypes |= 1u << i;
  }
  if (invalid || !saveSelections(selections)) WebMessage::error(PSTR(S_SAVE_FAILED));
  memset(selections, 0, sizeof(selections));
  invalid = false;
}

bool I2CSensorParameter::setSensorEnabled(I2CSensorType type, bool enabled) {
  for (uint8_t i = 0; i < i2cSensorListCount; ++i) {
    if (i2cSensorList[i].type != type) continue;
    if (isTypeEnabledInConfig(type) == enabled) return true;
    uint32_t selected[i2cSensorListCount] = {};
    selected[i] = enabled ? (1UL << kEnable) | 1 : 1UL << kSubmitted;
    return saveSelections(selected);
  }
  return false;
}

}  // namespace Html
}  // namespace Supla
#endif  // SUPLA_I2C_SENSOR_UI
