#include "gpio_board_profiles.h"

#ifdef ARDUINO_ARCH_ESP8266
const GpioInfo gpioList[] = {
    {16, "16", "D0 GPIO16"}, {5, "5", "D1 GPIO5"},   {4, "4", "D2 GPIO4"},
    {0, "0", "D3 GPIO0"},    {2, "2", "D4 GPIO2"},   {14, "14", "D5 GPIO14"},
    {12, "12", "D6 GPIO12"}, {13, "13", "D7 GPIO13"},{15, "15", "D8 GPIO15"},
    {3, "3", "RX GPIO3"},    {1, "1", "TX GPIO1"}};
    
const size_t gpioListSize = sizeof(gpioList) / sizeof(gpioList[0]);

#endif


#ifdef ARDUINO_ARCH_ESP32

const GpioInfo gpioList[] = {
    {0, "0", "GPIO0"},   {2, "2", "GPIO2"},   {4, "4", "GPIO4"},
    {5, "5", "GPIO5"},   {12, "12", "GPIO12"},{13, "13", "GPIO13"},
    {14, "14", "GPIO14"},{15, "15", "GPIO15"},{18, "18", "GPIO18"},
    {19, "19", "GPIO19"},{21, "21", "GPIO21"},{22, "22", "GPIO22"},
    {23, "23", "GPIO23"},{25, "25", "GPIO25"},{26, "26", "GPIO26"},
    {27, "27", "GPIO27"},{32, "32", "GPIO32"},{33, "33", "GPIO33"}};

const size_t gpioListSize = sizeof(gpioList) / sizeof(gpioList[0]);

#endif