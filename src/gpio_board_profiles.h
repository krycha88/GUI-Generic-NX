#pragma once
#include <Arduino.h>

typedef struct {
  uint8_t gpio;
  const char *gpioStr;
  const char *label;
} GpioInfo;

// Deklaracja — definicja jest w gpio_list.cpp
const GpioInfo gpioList[] = {
    {16, "16", "D0 GPIO16"}, {5, "5", "D1 GPIO5"},   {4, "4", "D2 GPIO4"},
    {0, "0", "D3 GPIO0"},    {2, "2", "D4 GPIO2"},   {14, "14", "D5 GPIO14"},
    {12, "12", "D6 GPIO12"}, {13, "13", "D7 GPIO13"},{15, "15", "D8 GPIO15"},
    {3, "3", "RX GPIO3"},    {1, "1", "TX GPIO1"}};
    
extern const size_t gpioListSize;