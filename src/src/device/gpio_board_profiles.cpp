#include "gpio_board_profiles.h"

#if defined(ARDUINO_ESP8266_GENERIC)

const GpioInfo gpioList[] = {{0, "0", "D3 GPIO0"},    {1, "1", "TX GPIO1"},    {2, "2", "D4 GPIO2"},    {3, "3", "RX GPIO3"},
                             {4, "4", "D2 GPIO4"},    {5, "5", "D1 GPIO5"},    {12, "12", "D6 GPIO12"}, {13, "13", "D7 GPIO13"},
                             {14, "14", "D5 GPIO14"}, {15, "15", "D8 GPIO15"}, {16, "16", "D0 GPIO16"}, {17, "A0", "A0 - ADC"}};

#elif defined(ARDUINO_ARCH_ESP8266)

const GpioInfo gpioList[] = {{0, "0", "D3 GPIO0"},    {1, "1", "TX GPIO1"},    {2, "2", "D4 GPIO2"},       {3, "3", "RX GPIO3"},
                             {4, "4", "D2 GPIO4"},    {5, "5", "D1 GPIO5"},    {9, "9", "GPIO9 - Flash!"}, {10, "10", "GPIO10 - Flash!"},
                             {12, "12", "D6 GPIO12"}, {13, "13", "D7 GPIO13"}, {14, "14", "D5 GPIO14"},    {15, "15", "D8 GPIO15"},
                             {16, "16", "D0 GPIO16"}, {17, "A0", "A0 - ADC"}};

#elif defined(CONFIG_IDF_TARGET_ESP32C3) || defined(ARDUINO_ESP32C3_DEV)

const GpioInfo gpioList[] = {{0, "0", "GPIO0"},       {1, "1", "GPIO1"},         {2, "2", "GPIO2"},        {3, "3", "GPIO3"},
                             {4, "4", "GPIO4 (SCK)"}, {5, "5", "GPIO5 (MISO)"},  {6, "6", "GPIO6 (MOSI)"}, {7, "7", "GPIO7 (CS)"},
                             {8, "8", "GPIO8 (SDA)"}, {9, "9", "GPIO9 (SCL)"},   {10, "10", "GPIO10"},     {18, "18", "GPIO18"},
                             {19, "19", "GPIO19"},    {20, "20", "GPIO20 (RX)"}, {21, "21", "GPIO21 (TX)"}};

#elif defined(CONFIG_IDF_TARGET_ESP32C6) || defined(ARDUINO_ESP32C6_DEV)

const GpioInfo gpioList[] = {
    {0, "0", "GPIO0"},      {1, "1", "GPIO1"},           {2, "2", "GPIO2 (MISO)"},     {3, "3", "GPIO3"},    {4, "4", "GPIO4"},
    {5, "5", "GPIO5 (CS)"}, {6, "6", "GPIO6 (SDA/SCK)"}, {7, "7", "GPIO7 (SCL/MOSI)"}, {8, "8", "GPIO8"},    {9, "9", "GPIO9"},
    {10, "10", "GPIO10"},   {11, "11", "GPIO11"},        {12, "12", "GPIO12"},         {13, "13", "GPIO13"}, {14, "14", "GPIO14"},
    {15, "15", "GPIO15"},   {16, "16", "GPIO16 (TX)"},   {17, "17", "GPIO17 (RX)"},    {18, "18", "GPIO18"}, {19, "19", "GPIO19"},
    {20, "20", "GPIO20"},   {21, "21", "GPIO21"},        {22, "22", "GPIO22"},         {23, "23", "GPIO23"}, {30, "30", "GPIO30"}};

#elif defined(CONFIG_IDF_TARGET_ESP32C5) || defined(ARDUINO_ESP32C5_DEV)

const GpioInfo gpioList[] = {
    {0, "0", "GPIO0"},      {1, "1", "GPIO1"},           {2, "2", "GPIO2 (MISO)"},     {3, "3", "GPIO3"},    {4, "4", "GPIO4"},
    {5, "5", "GPIO5 (CS)"}, {6, "6", "GPIO6 (SDA/SCK)"}, {7, "7", "GPIO7 (SCL/MOSI)"}, {8, "8", "GPIO8"},    {9, "9", "GPIO9"},
    {10, "10", "GPIO10"},   {11, "11", "GPIO11"},        {12, "12", "GPIO12"},         {13, "13", "GPIO13"}, {14, "14", "GPIO14"},
    {15, "15", "GPIO15"},   {16, "16", "GPIO16 (TX)"},   {17, "17", "GPIO17 (RX)"},    {18, "18", "GPIO18"}, {19, "19", "GPIO19"},
    {20, "20", "GPIO20"},   {21, "21", "GPIO21"},        {22, "22", "GPIO22"},         {23, "23", "GPIO23"}, {24, "24", "GPIO24"},
    {25, "25", "GPIO25"},   {26, "26", "GPIO26"},        {27, "27", "GPIO27"},         {28, "28", "GPIO28"}};

#elif defined(CONFIG_IDF_TARGET_ESP32S2) || defined(ARDUINO_ESP32S2_DEV)

const GpioInfo gpioList[] = {
    {0, "0", "GPIO0"},         {1, "1", "GPIO1"},           {2, "2", "GPIO2"},    {3, "3", "GPIO3"},           {4, "4", "GPIO4"},
    {5, "5", "GPIO5"},         {6, "6", "GPIO6"},           {7, "7", "GPIO7"},    {8, "8", "GPIO8 (SDA)"},     {9, "9", "GPIO9 (SCL)"},
    {10, "10", "GPIO10 (CS)"}, {11, "11", "GPIO11 (MOSI)"}, {12, "12", "GPIO12"}, {13, "13", "GPIO13 (MISO)"}, {14, "14", "GPIO14"},
    {15, "15", "GPIO15"},      {16, "16", "GPIO16"},        {17, "17", "GPIO17"}, {18, "18", "GPIO18"},        {19, "19", "GPIO19"},
    {20, "20", "GPIO20"},      {21, "21", "GPIO21"},        {26, "26", "GPIO26"}, {33, "33", "GPIO33"},        {34, "34", "GPIO34"},
    {35, "35", "GPIO35"},      {36, "36", "GPIO36 (SCK)"},  {37, "37", "GPIO37"}, {38, "38", "GPIO38"},        {39, "39", "GPIO39"},
    {40, "40", "GPIO40"},      {41, "41", "GPIO41"},        {42, "42", "GPIO42"}, {43, "43", "GPIO43 (TX)"},   {44, "44", "GPIO44 (RX)"},
    {45, "45", "GPIO45"},      {46, "46", "GPIO46"}};

#elif defined(CONFIG_IDF_TARGET_ESP32S3) || defined(ARDUINO_ESP32S3_DEV)

const GpioInfo gpioList[] = {{0, "0", "GPIO0"},          {1, "1", "GPIO1"},           {2, "2", "GPIO2"},         {3, "3", "GPIO3"},
                             {4, "4", "GPIO4"},          {5, "5", "GPIO5"},           {6, "6", "GPIO6"},         {7, "7", "GPIO7"},
                             {8, "8", "GPIO8 (SDA)"},    {9, "9", "GPIO9 (SCL)"},     {10, "10", "GPIO10 (CS)"}, {11, "11", "GPIO11 (MOSI)"},
                             {12, "12", "GPIO12 (SCK)"}, {13, "13", "GPIO13 (MISO)"}, {14, "14", "GPIO14"},      {15, "15", "GPIO15"},
                             {16, "16", "GPIO16"},       {17, "17", "GPIO17"},        {18, "18", "GPIO18"},      {19, "19", "GPIO19"},
                             {20, "20", "GPIO20"},       {21, "21", "GPIO21"},        {35, "35", "GPIO35"},      {36, "36", "GPIO36"},
                             {37, "37", "GPIO37"},       {38, "38", "GPIO38"},        {39, "39", "GPIO39"},      {40, "40", "GPIO40"},
                             {41, "41", "GPIO41"},       {42, "42", "GPIO42"},        {43, "43", "GPIO43 (TX)"}, {44, "44", "GPIO44 (RX)"},
                             {45, "45", "GPIO45"},       {46, "46", "GPIO46"},        {47, "47", "GPIO47"},      {48, "48", "GPIO48"}};

#elif defined(ARDUINO_ARCH_ESP32)

const GpioInfo gpioList[] = {{0, "0", "GPIO0"},    {2, "2", "GPIO2"},    {4, "4", "GPIO4"},    {5, "5", "GPIO5"},    {12, "12", "GPIO12"},
                             {13, "13", "GPIO13"}, {14, "14", "GPIO14"}, {15, "15", "GPIO15"}, {18, "18", "GPIO18"}, {19, "19", "GPIO19"},
                             {21, "21", "GPIO21"}, {22, "22", "GPIO22"}, {23, "23", "GPIO23"}, {25, "25", "GPIO25"}, {26, "26", "GPIO26"},
                             {27, "27", "GPIO27"}, {32, "32", "GPIO32"}, {33, "33", "GPIO33"}};

#endif

const size_t gpioListSize = sizeof(gpioList) / sizeof(gpioList[0]);