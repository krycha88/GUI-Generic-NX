#pragma once

#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>
#include "device_config.h"
#include "i2c_sensor_parameter.h"

inline void loadChannels() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  // ===== GPIO channels =====
  cfg->getUInt8("ch_count", &channelCount);
  if (channelCount > MAX_CHANNELS)
    channelCount = MAX_CHANNELS;

  cfg->getBlob("channels", reinterpret_cast<char *>(channels), sizeof(ChannelConfig) * channelCount);

  // przygotuj runtime
  // runtimeChannels.clear();
  // runtimeChannels.resize(channelCount);

  // ===== I2C sensors =====
  // cfg->getUInt8("i2c_count", &i2cSensorCount);
  // if (i2cSensorCount > MAX_I2C_SENSORS)
  //   i2cSensorCount = MAX_I2C_SENSORS;

  cfg->getBlob("i2c_sensors", reinterpret_cast<char *>(i2cSensors), sizeof(I2CSensorConfig) * i2cSensorCount);
}

inline void saveChannels() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;

  // ===== GPIO channels =====
  cfg->setUInt8("ch_count", channelCount);

  cfg->setBlob("channels", reinterpret_cast<const char *>(channels), sizeof(ChannelConfig) * channelCount);

  // ===== I2C sensors =====
  // cfg->setUInt8("i2c_count", i2cSensorCount);

  cfg->setBlob("i2c_sensors", reinterpret_cast<const char *>(i2cSensors), sizeof(I2CSensorConfig) * i2cSensorCount);

  cfg->saveWithDelay(5000);
}

void cleanupChannels() {
    for (uint8_t i = 0; i < channelCount; ) {
        if (channels[i].type == CHANNEL_NONE) {
            for (uint8_t j = i; j < channelCount - 1; j++) {
                channels[j] = channels[j + 1];
            }
            channelCount--;
        } else {
            i++;
        }
    }
    saveChannels();
}


inline int32_t cfgGetInt32(const char *key, int32_t def = 0, int32_t minVal = 0, int32_t maxVal = 0) {
  auto cfg = Supla::Storage::ConfigInstance();
  int32_t value;

  if (!cfg || !cfg->getInt32(key, &value)) {
    value = def;
    if (cfg) {
      cfg->setInt32(key, value);
    }
  }

  if ((minVal != 0 && value < minVal) || (maxVal != 0 && value > maxVal)) {
    value = def;
    if (cfg) {
      cfg->setInt32(key, value);
    }
  }

  // SUPLA_LOG_DEBUG("# Param[%s]: %d", key, value);
  return value;
}

inline uint32_t cfgGetUInt32(const char *key, uint32_t def = 0, uint32_t minVal = 0, uint32_t maxVal = 0) {
  auto cfg = Supla::Storage::ConfigInstance();
  uint32_t value;

  if (!cfg->getUInt32(key, &value)) {
    value = def;
    cfg->setUInt32(key, value);
  }

  if ((minVal != 0 && value < minVal) || (maxVal != 0 && value > maxVal)) {
    value = def;
    cfg->setUInt32(key, value);
  }

  // SUPLA_LOG_DEBUG("# Param[%s]: %u", key, value);
  return value;
}

inline void cfgGetString(const char *key, char *value, size_t maxSize, const char *def = "") {
  auto cfg = Supla::Storage::ConfigInstance();

  if (cfg && cfg->getString(key, value, maxSize)) {
    SUPLA_LOG_DEBUG("# Param[%s]: %s", key, value);
  }
  else {
    strncpy(value, def, maxSize);
    value[maxSize - 1] = '\0';  // zabezpieczenie końca stringa
    if (cfg) {
      cfg->setString(key, value);
    }
    // SUPLA_LOG_DEBUG("# Param[%s] is not set, default=%s", key, value);
  }
}

inline uint32_t cfgGetStringAsUInt32(const char *key, uint32_t def = 0) {
  char valueStr[32];
  cfgGetString(key, valueStr, sizeof(valueStr), "-1");

  if (strcmp(valueStr, "-1") == 0) {
    return def;
  }

  return static_cast<uint32_t>(atoi(valueStr));
}
// if (Supla::Storage::ConfigInstance()->getString(DEV_NAME, devName, 30)) {
//   SUPLA_LOG_DEBUG("# Param[%s]: %s", DEV_NAME, devName);
// }
// else {
//   SUPLA_LOG_DEBUG("# Param[%s] is not set", DEV_NAME);
// }

inline bool cfgSetUInt32(const char *key, uint32_t value, uint32_t minVal, uint32_t maxVal, uint32_t &varRef) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return false;

  if (value < minVal)
    value = minVal;
  if (value > maxVal)
    value = maxVal;

  cfg->setUInt32(key, value);
  varRef = value;

  // SUPLA_LOG_DEBUG("# Set Param[%s]: %u", key, value);
  return true;
}

inline bool cfgSetInt32(const char *key, int32_t value, int32_t minVal, int32_t maxVal, int32_t &varRef) {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return false;

  if (value < minVal)
    value = minVal;
  if (value > maxVal)
    value = maxVal;

  cfg->setInt32(key, value);
  varRef = value;

  // SUPLA_LOG_DEBUG("# Set Param[%s]: %d", key, value);
  return true;
}
