#include "gpio_board_profiles.h"

#ifdef ARDUINO_ARCH_ESP8266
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