// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "storage.h"
#include <supla-common/proto.h>
#include "../sensor/i2c_sensor_parameter.h"
#include "device_config.h"
#include "../io_expander/io_expander.h"

ConfigData config;

#ifdef SUPLA_BUTTON_LOCKS
static constexpr char kButtonLockKey[] = "btnMask1";

bool ButtonLockSelection::load() {
  memset(mask, 0, sizeof(mask));
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  const int size = cfg->getBlobSize(kButtonLockKey);
  return size <= 0 || (size <= static_cast<int>(sizeof(mask)) &&
                       cfg->getBlob(kButtonLockKey, reinterpret_cast<char *>(mask), size));
}

bool ButtonLockSelection::contains(uint8_t channel) const {
  return channel < SUPLA_CHANNELMAXCOUNT && bitRead(mask[channel / 8], channel % 8);
}

void ButtonLockSelection::set(uint8_t channel, bool selected) {
  if (channel < SUPLA_CHANNELMAXCOUNT) bitWrite(mask[channel / 8], channel % 8, selected);
}

bool ButtonLockSelection::save() const {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  size_t size = sizeof(mask);
  while (size && !mask[size - 1]) --size;
  const bool saved = size ? cfg->setBlob(kButtonLockKey, reinterpret_cast<const char *>(mask), size)
                          : cfg->eraseKey(kButtonLockKey);
  if (saved) cfg->saveWithDelay(500);
  return saved;
}
#endif

bool loadChannels() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return false;

  struct LegacyChannel {
    int8_t gpio;
    uint8_t type, group, buttonType, suplaChannelNumber;
  };
  struct LegacyConfig {
    uint8_t channelCount;
    LegacyChannel channels[MAX_CHANNELS];
    uint8_t i2cSensorCount;
    I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
  };
  static_assert(sizeof(LegacyChannel) == 5 && sizeof(ChannelConfig) == 6, "Unexpected GPIO record size");
  const int size = cfg->getBlobSize("cfg");
  bool loaded = false;
  if (size == sizeof(ConfigData)) {
    loaded = cfg->getBlob("cfg", reinterpret_cast<char *>(&config), sizeof(config));
  } else if (size == sizeof(LegacyConfig)) {
    LegacyConfig old;
    loaded = cfg->getBlob("cfg", reinterpret_cast<char *>(&old), sizeof(old));
    if (loaded) {
      config.channelCount = old.channelCount;
      for (uint8_t i = 0; i < MAX_CHANNELS; ++i) {
        const auto &ch = old.channels[i];
        uint8_t type = ch.type;
        uint8_t flags = 0;
        if (type < 0xE0) {
          flags = type >> 6;
          type &= 0x3F;
        }
        config.channels[i] = {ch.gpio, static_cast<ChannelType>(type), ch.group,
                              ch.buttonType, ch.suplaChannelNumber, flags};
      }
      config.i2cSensorCount = old.i2cSensorCount;
      memcpy(config.i2cSensors, old.i2cSensors, sizeof(old.i2cSensors));
    }
  }
  if (!loaded) {
    memset(&config, 0, sizeof(ConfigData));
  }

  if (config.channelCount > MAX_CHANNELS)
    config.channelCount = MAX_CHANNELS;

  if (config.i2cSensorCount > MAX_I2C_SENSORS)
    config.i2cSensorCount = MAX_I2C_SENSORS;

  return loaded;
}

bool saveChannels() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !cfg->setBlob("cfg", reinterpret_cast<const char *>(&config), sizeof(ConfigData)))
    return false;
  cfg->saveWithDelay(5000);
  return true;
}

void cleanupChannelsAndI2C() {
  // --- Kanały ---
  for (uint8_t i = 0; i < MAX_CHANNELS; i++) {
    config.channels[i] = {-1, CHANNEL_NONE, 0, 0, 0, 0};
  }
  config.channelCount = 0;

  // --- I2C Sensory ---
  for (uint8_t i = 0; i < MAX_I2C_SENSORS; i++) {
    config.i2cSensors[i] = {};
  }
  config.i2cSensorCount = 0;
}

int32_t cfgGetInt32(const char *key, int32_t def, int32_t minVal, int32_t maxVal) {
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

uint32_t cfgGetUInt32(const char *key, uint32_t def, uint32_t minVal, uint32_t maxVal) {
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

void cfgGetString(const char *key, char *value, size_t maxSize, const char *def) {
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

uint32_t cfgGetStringAsUInt32(const char *key, uint32_t def) {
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

bool cfgSetUInt32(const char *key, uint32_t value, uint32_t minVal, uint32_t maxVal, uint32_t &varRef) {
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

bool cfgSetInt32(const char *key, int32_t value, int32_t minVal, int32_t maxVal, int32_t &varRef) {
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

bool isButtonFunctionValid(int32_t value) {
#ifdef SUPLA_STAIRCASE_BUTTON
  if (value == BUTTON_FUNCTION_STAIRCASE) return true;
#endif
  return (value >= BUTTON_FUNCTION_LEGACY && value <= BUTTON_FUNCTION_ROLLER_DOWN) ||
         (value >= BUTTON_FUNCTION_PANEL_MINUS && value <= BUTTON_FUNCTION_PANEL_OK);
}

namespace {
#ifdef SUPLA_BUTTON
ChannelConfig *findButtonByChannel(uint8_t number) {
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    auto &channel = config.channels[i];
    if (channel.type == CHANNEL_BUTTON && channel.suplaChannelNumber == number)
      return &channel;
    if (channel.type == CHANNEL_BUTTON_RESISTOR_LADDER &&
        number >= channel.suplaChannelNumber &&
        number - channel.suplaChannelNumber < getLadderButtonCount(channel.gpio))
      return &channel;
  }
  return nullptr;
}
#endif

bool writeButtonFunctionByChannel(uint8_t number, uint8_t function) {
#ifdef SUPLA_BUTTON
  if (auto channel = findButtonByChannel(number)) {
    if (channel->type != CHANNEL_BUTTON_RESISTOR_LADDER)
      return setButtonFunction(channel->gpio, function);
    const uint8_t button = number - channel->suplaChannelNumber + 1;
    auto value = getLadderButtonConfig(channel->gpio, button);
    value.function = function;
    return setLadderButtonConfig(channel->gpio, button, value);
  }
#endif
#ifdef SUPLA_IO_EXPANDER
  return Supla::IoExpander::setButtonFunction(number, function);
#else
  return false;
#endif
}
}

uint8_t getButtonFunctionByChannel(uint8_t number) {
#ifdef SUPLA_BUTTON
  if (auto channel = findButtonByChannel(number)) {
    if (channel->type != CHANNEL_BUTTON_RESISTOR_LADDER)
      return getButtonFunction(channel->gpio);
    return getLadderButtonConfig(channel->gpio, number - channel->suplaChannelNumber + 1).function;
  }
#endif
#ifdef SUPLA_IO_EXPANDER
  return Supla::IoExpander::getButtonFunction(number);
#else
  return BUTTON_FUNCTION_LEGACY;
#endif
}

bool setButtonFunctionByChannel(uint8_t number, uint8_t function) {
  if (!isButtonFunctionValid(function) || (number != 255 && number >= SUPLA_CHANNELMAXCOUNT)) return false;
#ifdef SUPLA_DISPLAY
  if (function >= BUTTON_FUNCTION_PANEL_MINUS && function <= BUTTON_FUNCTION_PANEL_OK) {
    for (uint16_t current = 0; current < SUPLA_CHANNELMAXCOUNT; ++current) {
      if (current != number && getButtonFunctionByChannel(current) == function &&
          !writeButtonFunctionByChannel(current, BUTTON_FUNCTION_LEGACY)) return false;
    }
    if (number == 255) return true;
  }
#endif
  return number != 255 && writeButtonFunctionByChannel(number, function);
}

bool setButtonFunction(int gpio, uint8_t function) {
  if (!isButtonFunctionValid(function)) return false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    auto &channel = config.channels[i];
    if (channel.gpio == gpio && channel.type == CHANNEL_BUTTON) {
      channel.buttonType = (channel.buttonType & ~BUTTON_FUNCTION_MASK) | (function << BUTTON_FUNCTION_SHIFT);
      return saveChannels();
    }
  }
  return false;
}

ButtonFunction getButtonFunction(int gpio) {
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const auto &channel = config.channels[i];
    if (channel.gpio == gpio && channel.type == CHANNEL_BUTTON) {
      const uint8_t value = (channel.buttonType & BUTTON_FUNCTION_MASK) >> BUTTON_FUNCTION_SHIFT;
      return isButtonFunctionValid(value) ? static_cast<ButtonFunction>(value) : BUTTON_FUNCTION_LEGACY;
    }
  }
  return BUTTON_FUNCTION_LEGACY;
}

namespace {
constexpr uint8_t kLadderConfigVersion = 1;
constexpr size_t kLadderBlobMaxSize = 2 + MAX_LADDER_INPUTS * (2 + MAX_LADDER_BUTTONS * sizeof(LadderButtonConfig));

struct LadderInputConfig {
  int8_t gpio;
  uint8_t buttonCount;
  LadderButtonConfig buttons[MAX_LADDER_BUTTONS];
};

struct LadderConfig {
  uint8_t inputCount;
  LadderInputConfig inputs[MAX_LADDER_INPUTS];
};

LadderConfig ladderConfig = {};
bool ladderConfigLoaded = false;

uint8_t getLadderControlGroup(int gpio) {
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channel.gpio == gpio && channel.type == CHANNEL_BUTTON_RESISTOR_LADDER)
      return channel.group >= 1 && channel.group <= MAX_CONTROL_GROUPS ? channel.group : 1;
  }
  return 1;
}

LadderButtonConfig defaultLadderButtonConfig(int gpio) {
  return {0, 30, 0, BUTTON_FUNCTION_LEGACY, getLadderControlGroup(gpio)};
}

void loadLadderConfig() {
  if (ladderConfigLoaded)
    return;
  ladderConfigLoaded = true;
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg)
    return;
  uint8_t data[kLadderBlobMaxSize] = {};
  const int size = cfg->getBlobSize("ladderConfig");
  if (size < 2 || size > static_cast<int>(sizeof(data)) || !cfg->getBlob("ladderConfig", reinterpret_cast<char *>(data), size) ||
      data[0] != kLadderConfigVersion)
    return;
  size_t offset = 2;
  const uint8_t inputCount = data[1];
  if (inputCount > MAX_LADDER_INPUTS)
    return;
  for (uint8_t input = 0; input < inputCount; ++input) {
    if (offset + 2 > static_cast<size_t>(size)) return;
    auto &dst = ladderConfig.inputs[input];
    dst.gpio = data[offset++];
    dst.buttonCount = data[offset++];
    if (dst.buttonCount == 0 || dst.buttonCount > MAX_LADDER_BUTTONS ||
        offset + dst.buttonCount * sizeof(LadderButtonConfig) > static_cast<size_t>(size)) return;
    memcpy(dst.buttons, data + offset, dst.buttonCount * sizeof(LadderButtonConfig));
    offset += dst.buttonCount * sizeof(LadderButtonConfig);
  }
  if (offset == static_cast<size_t>(size))
    ladderConfig.inputCount = inputCount;
}

bool saveLadderConfig() {
  uint8_t data[kLadderBlobMaxSize] = {kLadderConfigVersion, ladderConfig.inputCount};
  size_t offset = 2;
  for (uint8_t input = 0; input < ladderConfig.inputCount; ++input) {
    const auto &src = ladderConfig.inputs[input];
    data[offset++] = src.gpio;
    data[offset++] = src.buttonCount;
    memcpy(data + offset, src.buttons, src.buttonCount * sizeof(LadderButtonConfig));
    offset += src.buttonCount * sizeof(LadderButtonConfig);
  }
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !cfg->setBlob("ladderConfig", reinterpret_cast<const char *>(data), offset))
    return false;
  cfg->saveWithDelay(5000);
  return true;
}

LadderInputConfig *findLadderInput(int gpio, bool create) {
  loadLadderConfig();
  for (uint8_t input = 0; input < ladderConfig.inputCount; ++input)
    if (ladderConfig.inputs[input].gpio == gpio)
      return &ladderConfig.inputs[input];
  if (!create || ladderConfig.inputCount >= MAX_LADDER_INPUTS)
    return nullptr;
  auto &input = ladderConfig.inputs[ladderConfig.inputCount++];
  input.gpio = gpio;
  input.buttonCount = 1;
  input.buttons[0] = defaultLadderButtonConfig(gpio);
  return &input;
}
}  // namespace

uint8_t getLadderButtonCount(int gpio) {
  auto *input = findLadderInput(gpio, false);
  return input ? input->buttonCount : 1;
}

LadderButtonConfig getLadderButtonConfig(int gpio, uint8_t button) {
  auto *input = findLadderInput(gpio, false);
  if (!input || button == 0 || button > input->buttonCount)
    return defaultLadderButtonConfig(gpio);
  auto result = input->buttons[button - 1];
  if (!isButtonFunctionValid(result.function))
    result.function = BUTTON_FUNCTION_LEGACY;
  return result;
}

bool setLadderButtonCount(int gpio, uint8_t count) {
  if (count == 0 || count > MAX_LADDER_BUTTONS)
    return false;
  auto *input = findLadderInput(gpio, true);
  if (!input)
    return false;
  for (uint8_t button = input->buttonCount; button < count; ++button)
    input->buttons[button] = defaultLadderButtonConfig(gpio);
  input->buttonCount = count;
  return saveLadderConfig();
}

bool setLadderButtonConfig(int gpio, uint8_t button, const LadderButtonConfig &buttonConfig) {
  auto *input = findLadderInput(gpio, true);
  if (!input || button == 0 || button > input->buttonCount)
    return false;
  input->buttons[button - 1] = buttonConfig;
  return saveLadderConfig();
}
