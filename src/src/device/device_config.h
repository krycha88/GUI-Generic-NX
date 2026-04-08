#pragma once
#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include "device_types.h"

// ===================== GLOBALNE ZMIENNE =====================

#pragma pack(push, 1)
struct ConfigData {
  uint8_t channelCount;
  ChannelConfig channels[MAX_CHANNELS];

  uint8_t i2cSensorCount;
  I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
};
#pragma pack(pop)

extern ConfigData config;

extern GpioFunction gpioFunctions[];
extern const uint8_t gpioFunctionsCount;

// ===================== DEKLARACJE FUNKCJI =====================

GpioFunction *getFunctionByIndex(int index);
uint8_t findLowestFreeSuplaChannel(SuplaBase base);
uint8_t assignGroupedSuplaChannel(int group, SuplaBase base);
GpioFunction *getFunctionByType(ChannelType type);
int getChannelGpio(ChannelType type, int group);