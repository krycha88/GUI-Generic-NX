#pragma once

#include <Arduino.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>

void loadChannels();
void saveChannels();
void cleanupChannelsAndI2C();
int32_t cfgGetInt32(const char *key, int32_t def = 0, int32_t minVal = 0, int32_t maxVal = 0);
uint32_t cfgGetUInt32(const char *key, uint32_t def = 0, uint32_t minVal = 0, uint32_t maxVal = 0);
void cfgGetString(const char *key, char *value, size_t maxSize, const char *def = "");
uint32_t cfgGetStringAsUInt32(const char *key, uint32_t def = 0);
bool cfgSetUInt32(const char *key, uint32_t value, uint32_t minVal, uint32_t maxVal, uint32_t &varRef);
bool cfgSetInt32(const char *key, int32_t value, int32_t minVal, int32_t maxVal, int32_t &varRef);
