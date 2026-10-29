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
#ifdef SUPLA_SHT3X
#include "SHT3x.h"
#endif

const I2CSensorDesc i2cSensorList[] = {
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

struct DetectedSensorLocation {
  I2CSensorType type;
  uint8_t instance;
  I2CSensorLocation location;
};
static DetectedSensorLocation sensorLocations[MAX_I2C_SENSORS] = {};

uint8_t getI2CSensorMaxInstances(I2CSensorType type) {
  bool multiple = false;
#ifdef SUPLA_BME280
  multiple |= type == I2C_SENSOR_BME280;
#endif
#ifdef SUPLA_BMP280
  multiple |= type == I2C_SENSOR_BMP280;
#endif
#ifdef SUPLA_SHT3X
  multiple |= type == I2C_SENSOR_SHT3X;
#endif
#ifdef SUPLA_LM75
  multiple |= type == I2C_SENSOR_LM75;
#endif
  if (!multiple) return 1;
  for (uint8_t i = 0; i < i2cSensorListCount; ++i) {
    const auto &desc = i2cSensorList[i];
    if (desc.type != type) continue;
    const uint8_t addresses = desc.lastAddress >= desc.address ?
        desc.lastAddress - desc.address + 1 : 1 + (desc.alternateAddress ? 1 : 0);
#ifdef SUPLA_SECOND_I2C
    const uint16_t candidates = uint16_t(addresses) * 2;
#else
    const uint16_t candidates = addresses;
#endif
    return candidates < MAX_I2C_SENSORS ? candidates : MAX_I2C_SENSORS;
  }
  return 1;
}

I2CSensorLocation getI2CSensorLocation(I2CSensorType type, uint8_t instance) {
  if (instance >= getI2CSensorMaxInstances(type)) return {0, 0};
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; ++i)
    if (sensorLocations[i].type == type && sensorLocations[i].instance == instance)
      return sensorLocations[i].location;
  return {0, 0};
}

I2CSensorLocation detectI2CSensor(const I2CSensorDesc &desc, uint8_t instance) {
  I2CSensorLocation location = {0, 0};
  if (instance >= getI2CSensorMaxInstances(desc.type)) return location;
  const uint8_t addressCount = desc.lastAddress >= desc.address ?
      desc.lastAddress - desc.address + 1 : 1 + (desc.alternateAddress ? 1 : 0);
#ifdef SUPLA_SECOND_I2C
  const uint8_t busCount = 2;
#else
  const uint8_t busCount = 1;
#endif
  const bool scanAllCandidates = getI2CSensorMaxInstances(desc.type) == 1;
  const uint8_t firstBus = scanAllCandidates ? 1 : instance / addressCount + 1;
  const uint8_t lastBus = scanAllCandidates ? busCount : firstBus;
  const uint8_t firstAddress = scanAllCandidates ? 0 : instance % addressCount;
  const uint8_t lastAddress = scanAllCandidates ? addressCount : firstAddress + 1;
  const uint8_t addresses[] = {desc.address, desc.alternateAddress};
  for (uint8_t bus = firstBus; bus <= lastBus && !location.bus; ++bus) {
    if (bus > busCount || getChannelGpio(CHANNEL_I2C_SDA, bus) == 255 ||
        getChannelGpio(CHANNEL_I2C_SCL, bus) == 255) continue;
    TwoWire *wire = &Wire;
#ifdef SUPLA_SECOND_I2C
    if (bus == 2) wire = &Wire1;
#endif
    for (uint8_t addressIndex = firstAddress;
         addressIndex < lastAddress && !location.bus; ++addressIndex) {
      const uint8_t address = desc.lastAddress >= desc.address ?
          desc.address + addressIndex : addresses[addressIndex];
      if (!address) continue;
      wire->beginTransmission(address);
      bool detected = wire->endTransmission() == 0;
      if (detected && desc.chipIdD0) {
        wire->beginTransmission(address);
        wire->write(0xD0);
        detected = wire->endTransmission(false) == 0 &&
            wire->requestFrom(address, uint8_t(1)) == 1 &&
            wire->read() == desc.chipIdD0;
      }
      if (detected && desc.detect) detected = desc.detect(wire, address);
      if (detected) location = {bus, address};
    }
  }
  DetectedSensorLocation *freeSlot = nullptr;
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; ++i) {
    if (sensorLocations[i].type == desc.type && sensorLocations[i].instance == instance) {
      sensorLocations[i].location = location;
      return location;
    }
    if (!freeSlot && sensorLocations[i].type == I2C_SENSOR_NONE)
      freeSlot = &sensorLocations[i];
  }
  if (freeSlot) *freeSlot = {desc.type, instance, location};
  return location;
}

// ======================================================================
//   KOD HTML — DYNAMICZNIE TWORZONY NA PODSTAWIE LISTY
// ======================================================================

namespace Supla {
namespace Html {

I2CSensorParameter::I2CSensorParameter() : Supla::CustomHtmlElement("/i2c-sensors", HTML_SECTION_BUTTON_AFTER) {
}

bool I2CSensorParameter::isTypeEnabledInConfig(I2CSensorType t) {
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    if (config.i2cSensors[i].type == t)
      return config.i2cSensors[i].enabled;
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

  auto sendSensor = [&](uint8_t idx, uint8_t instance) {
    const auto &d = i2cSensorList[idx];
    auto section = sender->tag("div");
    section.attr("class", "i2c-sensor").close();

    char name[24];
    if (instance)
      snprintf(name, sizeof(name), "i2c_%u_%u", idx, instance);
    else
      snprintf(name, sizeof(name), "i2c_%u", idx);

    int16_t suplaCh = -1;
    bool enabled = false;

    uint8_t foundInstance = 0;
    for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
      auto &cfg = config.i2cSensors[i];
      if (cfg.type == d.type && cfg.type != I2C_SENSOR_NONE) {
        if (foundInstance++ != instance) continue;
        suplaCh = cfg.suplaChannelNumber;
        enabled = cfg.enabled;
        break;
      }
    }

    char label[96];
    const auto location = getI2CSensorLocation(d.type, instance);
    if (getI2CSensorMaxInstances(d.type) > 1)
      snprintf(label, sizeof(label), "%s #%u", d.label, instance + 1);
    else
      snprintf(label, sizeof(label), "%s", d.label);
    if (location.bus || !enabled) {
      const size_t length = strlen(label);
      snprintf(label + length, sizeof(label) - length, " (0x%02X)",
               location.bus ? location.address :
               (instance && d.alternateAddress ? d.alternateAddress : d.address));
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
    if (d.type == I2C_SENSOR_BME280 && instance == 0) {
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

#ifdef SUPLA_OLED
  for (uint8_t idx = 0; idx < i2cSensorListCount; idx++) {
    if (i2cSensorList[idx].type != I2C_OLED)
      continue;

    auto devices = sender->tag("div");
    devices.attr("class", "box").close();
    sender->tag("h3").body("I2C Devices");
    sendSensor(idx, 0);
    devices.end();
  }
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
      for (uint8_t instance = 0;
           instance < getI2CSensorMaxInstances(i2cSensorList[idx].type); ++instance)
        sendSensor(idx, instance);
    }
    sensors.end();
  }

  sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
  form.end();
}

bool I2CSensorParameter::handleResponse(const char *key, const char *value) {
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

  unsigned listIdx = 0, instance = 0;
  const int fields = sscanf(key, "i2c_%u_%u", &listIdx, &instance);
  if (fields < 1)
    return false;
  if (listIdx >= i2cSensorListCount)
    return false;

  const auto type = i2cSensorList[listIdx].type;
  if (instance >= getI2CSensorMaxInstances(type))
    return false;
#ifdef SUPLA_VL53L0X
  if (type == I2C_SENSOR_VL53L0X) {
    pendingVlEnabled = atoi(value) != 0;
    return true;
  }
#endif
  return setSensorEnabled(type, atoi(value) != 0, instance);
}

#ifdef SUPLA_VL53L0X
void I2CSensorParameter::onProcessingEnd() {
  if (pendingVlEnabled < 0) return;
  const bool enabled = pendingVlEnabled;
  pendingVlEnabled = -1;
  if (!setSensorEnabled(I2C_SENSOR_VL53L0X, enabled))
    WebMessage::error(PSTR(S_VL_SAVE_FAILED));
  else
    WebMessage::success(PSTR(S_VL_SAVED));
}
#endif

bool I2CSensorParameter::setSensorEnabled(I2CSensorType type, bool enabled, uint8_t instance) {
  const I2CSensorDesc *description = nullptr;
  for (uint8_t i = 0; i < i2cSensorListCount; ++i)
    if (i2cSensorList[i].type == type) description = &i2cSensorList[i];
  if (!description) return false;
  const auto &desc = *description;
  if (instance >= getI2CSensorMaxInstances(type)) return false;
  if (enabled && instance) {
    const auto location = detectI2CSensor(desc, instance);
    if (!location.bus) return false;
    for (uint8_t i = 0; i < instance; ++i) {
      const auto used = getI2CSensorLocation(type, i);
      if (used.bus == location.bus && used.address == location.address) return false;
    }
  }
  uint8_t foundInstance = 0;
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    if (config.i2cSensors[i].type == desc.type) {
      if (foundInstance++ != instance) continue;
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
    const uint8_t missing = instance - foundInstance + 1;
    uint8_t slots[MAX_I2C_SENSORS] = {};
    uint8_t slotCount = 0;
    int8_t lastTypeSlot = -1;
    for (uint8_t i = 0; i < MAX_I2C_SENSORS; ++i)
      if (config.i2cSensors[i].type == desc.type) lastTypeSlot = i;
    for (uint8_t i = lastTypeSlot + 1; i < MAX_I2C_SENSORS && slotCount < missing; ++i)
      if (config.i2cSensors[i].type == I2C_SENSOR_NONE || !config.i2cSensors[i].enabled)
        slots[slotCount++] = i;
    if (slotCount != missing) return false;
    const uint8_t primary = desc.base == BASE_NONE ? 0xFF :
        findFreeSensorChannel(desc.base);
    const uint8_t secondary = desc.secondaryBase == BASE_NONE ? 0xFF :
        findFreeSensorChannel(desc.secondaryBase, 1, primary);
    if ((desc.base != BASE_NONE && primary == 0xFF) ||
        (desc.secondaryBase != BASE_NONE && secondary == 0xFF)) return false;
    for (uint8_t i = 0; i < missing; ++i) {
      auto &sensor = config.i2cSensors[slots[i]];
      sensor = {desc.type, i + 1 == missing, 0xFF, 0xFF};
      if (sensor.enabled) {
        sensor.suplaChannelNumber = primary;
        sensor.pressureChannelNumber = secondary;
      }
    }
    saveChannels();
    WebMessage::requireRestart();
    return true;
  }

  return !enabled;
}

}  // namespace Html
}  // namespace Supla
#endif  // SUPLA_I2C_SENSOR_UI
