// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include "device_types.h"

// ===================== GLOBALNE ZMIENNE =====================
struct __attribute__((packed)) ConfigData {
  uint8_t channelCount;
  ChannelConfig channels[MAX_CHANNELS];

  uint8_t i2cSensorCount;
  I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
};

extern ConfigData config;

// name points to Flash; a null name indicates no matching function.
GpioFunction getGpioFunction(uint8_t index);
extern const uint8_t gpioFunctionsCount;

#ifdef SUPLA_IMPULSE_COUNTER
bool isImpulseCounterGpio(int gpio);
#endif

// ===================== DEKLARACJE FUNKCJI =====================
uint8_t findLowestFreeSuplaChannel(SuplaBase base);
#ifdef SUPLA_IO_EXPANDER
uint8_t findFreeExpanderTemplateChannel(SuplaBase base, const uint8_t *reserved,
                                        const uint8_t *replaceable = nullptr);
#endif
uint8_t getReservedChannelSpan(ChannelType type);
bool isLocalSuplaChannelConfigured(uint8_t channelNumber,
                                  const ChannelConfig *excluded = nullptr);
bool isSuplaChannelRangeAvailable(uint8_t first, uint8_t width,
                                  const ChannelConfig *excluded = nullptr);
uint8_t findFreeSensorChannel(SuplaBase base, uint8_t width = 1,
                              uint8_t excluded = 0xFF,
                              uint8_t secondExcluded = 0xFF);
bool isSuplaChannelConfigured(uint8_t channel);
#ifdef SUPLA_IO_EXPANDER
bool isSuplaChannelConfiguredOutsideExpanders(uint8_t channel);
#endif
uint8_t assignGroupedSuplaChannel(uint8_t group, SuplaBase base,
                                  ChannelType sharedChannel = CHANNEL_NONE,
                                  const ConfigData *previous = nullptr,
                                  bool *changed = nullptr,
                                  const ChannelConfig *current = nullptr);
GpioFunction getFunctionByType(ChannelType type);
uint8_t getChannelGpio(ChannelType type, uint8_t group);
