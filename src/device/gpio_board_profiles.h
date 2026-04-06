#pragma once
#include <Arduino.h>

typedef struct {
  uint8_t gpio;
  const char *gpioStr;
  const char *label;
} GpioInfo;

extern const GpioInfo gpioList[];  
extern const size_t gpioListSize;