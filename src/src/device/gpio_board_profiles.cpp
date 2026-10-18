// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gpio_board_profiles.h"

#if defined(ARDUINO_ESP8266_GENERIC)

static const char gpioListText0[] PROGMEM = "0";
static const char gpioListText1[] PROGMEM = "D3 GPIO0";
static const char gpioListText2[] PROGMEM = "1";
static const char gpioListText3[] PROGMEM = "TX GPIO1";
static const char gpioListText4[] PROGMEM = "2";
static const char gpioListText5[] PROGMEM = "D4 GPIO2";
static const char gpioListText6[] PROGMEM = "3";
static const char gpioListText7[] PROGMEM = "RX GPIO3";
static const char gpioListText8[] PROGMEM = "4";
static const char gpioListText9[] PROGMEM = "D2 GPIO4";
static const char gpioListText10[] PROGMEM = "5";
static const char gpioListText11[] PROGMEM = "D1 GPIO5";
static const char gpioListText12[] PROGMEM = "12";
static const char gpioListText13[] PROGMEM = "D6 GPIO12";
static const char gpioListText14[] PROGMEM = "13";
static const char gpioListText15[] PROGMEM = "D7 GPIO13";
static const char gpioListText16[] PROGMEM = "14";
static const char gpioListText17[] PROGMEM = "D5 GPIO14";
static const char gpioListText18[] PROGMEM = "15";
static const char gpioListText19[] PROGMEM = "D8 GPIO15";
static const char gpioListText20[] PROGMEM = "16";
static const char gpioListText21[] PROGMEM = "D0 GPIO16";
static const char gpioListText22[] PROGMEM = "A0";
static const char gpioListText23[] PROGMEM = "A0 - ADC";
const GpioInfo gpioList[] PROGMEM = {{0, gpioListText0, gpioListText1},    {1, gpioListText2, gpioListText3},    {2, gpioListText4, gpioListText5},    {3, gpioListText6, gpioListText7},
                             {4, gpioListText8, gpioListText9},    {5, gpioListText10, gpioListText11},    {12, gpioListText12, gpioListText13}, {13, gpioListText14, gpioListText15},
                             {14, gpioListText16, gpioListText17}, {15, gpioListText18, gpioListText19}, {16, gpioListText20, gpioListText21}, {17, gpioListText22, gpioListText23}
};

#elif defined(ARDUINO_ARCH_ESP8266)

static const char gpioListText24[] PROGMEM = "0";
static const char gpioListText25[] PROGMEM = "D3 GPIO0";
static const char gpioListText26[] PROGMEM = "1";
static const char gpioListText27[] PROGMEM = "TX GPIO1";
static const char gpioListText28[] PROGMEM = "2";
static const char gpioListText29[] PROGMEM = "D4 GPIO2";
static const char gpioListText30[] PROGMEM = "3";
static const char gpioListText31[] PROGMEM = "RX GPIO3";
static const char gpioListText32[] PROGMEM = "4";
static const char gpioListText33[] PROGMEM = "D2 GPIO4";
static const char gpioListText34[] PROGMEM = "5";
static const char gpioListText35[] PROGMEM = "D1 GPIO5";
static const char gpioListText36[] PROGMEM = "9";
static const char gpioListText37[] PROGMEM = "GPIO9 - Flash!";
static const char gpioListText38[] PROGMEM = "10";
static const char gpioListText39[] PROGMEM = "GPIO10 - Flash!";
static const char gpioListText40[] PROGMEM = "12";
static const char gpioListText41[] PROGMEM = "D6 GPIO12";
static const char gpioListText42[] PROGMEM = "13";
static const char gpioListText43[] PROGMEM = "D7 GPIO13";
static const char gpioListText44[] PROGMEM = "14";
static const char gpioListText45[] PROGMEM = "D5 GPIO14";
static const char gpioListText46[] PROGMEM = "15";
static const char gpioListText47[] PROGMEM = "D8 GPIO15";
static const char gpioListText48[] PROGMEM = "16";
static const char gpioListText49[] PROGMEM = "D0 GPIO16";
static const char gpioListText50[] PROGMEM = "A0";
static const char gpioListText51[] PROGMEM = "A0 - ADC";
const GpioInfo gpioList[] PROGMEM = {{0, gpioListText24, gpioListText25},    {1, gpioListText26, gpioListText27},    {2, gpioListText28, gpioListText29},       {3, gpioListText30, gpioListText31},
                             {4, gpioListText32, gpioListText33},    {5, gpioListText34, gpioListText35},    {9, gpioListText36, gpioListText37}, {10, gpioListText38, gpioListText39},
                             {12, gpioListText40, gpioListText41}, {13, gpioListText42, gpioListText43}, {14, gpioListText44, gpioListText45},    {15, gpioListText46, gpioListText47},
                             {16, gpioListText48, gpioListText49}, {17, gpioListText50, gpioListText51}
};

#elif defined(CONFIG_IDF_TARGET_ESP32C3) || defined(ARDUINO_ESP32C3_DEV)

static const char gpioListText52[] PROGMEM = "0";
static const char gpioListText53[] PROGMEM = "GPIO0";
static const char gpioListText54[] PROGMEM = "1";
static const char gpioListText55[] PROGMEM = "GPIO1";
static const char gpioListText56[] PROGMEM = "2";
static const char gpioListText57[] PROGMEM = "GPIO2";
static const char gpioListText58[] PROGMEM = "3";
static const char gpioListText59[] PROGMEM = "GPIO3";
static const char gpioListText60[] PROGMEM = "4";
static const char gpioListText61[] PROGMEM = "GPIO4 (SCK)";
static const char gpioListText62[] PROGMEM = "5";
static const char gpioListText63[] PROGMEM = "GPIO5 (MISO)";
static const char gpioListText64[] PROGMEM = "6";
static const char gpioListText65[] PROGMEM = "GPIO6 (MOSI)";
static const char gpioListText66[] PROGMEM = "7";
static const char gpioListText67[] PROGMEM = "GPIO7 (CS)";
static const char gpioListText68[] PROGMEM = "8";
static const char gpioListText69[] PROGMEM = "GPIO8 (SDA)";
static const char gpioListText70[] PROGMEM = "9";
static const char gpioListText71[] PROGMEM = "GPIO9 (SCL)";
static const char gpioListText72[] PROGMEM = "10";
static const char gpioListText73[] PROGMEM = "GPIO10";
static const char gpioListText74[] PROGMEM = "18";
static const char gpioListText75[] PROGMEM = "GPIO18";
static const char gpioListText76[] PROGMEM = "19";
static const char gpioListText77[] PROGMEM = "GPIO19";
static const char gpioListText78[] PROGMEM = "20";
static const char gpioListText79[] PROGMEM = "GPIO20 (RX)";
static const char gpioListText80[] PROGMEM = "21";
static const char gpioListText81[] PROGMEM = "GPIO21 (TX)";
const GpioInfo gpioList[] PROGMEM = {{0, gpioListText52, gpioListText53},       {1, gpioListText54, gpioListText55},         {2, gpioListText56, gpioListText57},        {3, gpioListText58, gpioListText59},
                             {4, gpioListText60, gpioListText61}, {5, gpioListText62, gpioListText63},  {6, gpioListText64, gpioListText65}, {7, gpioListText66, gpioListText67},
                             {8, gpioListText68, gpioListText69}, {9, gpioListText70, gpioListText71},   {10, gpioListText72, gpioListText73},     {18, gpioListText74, gpioListText75},
                             {19, gpioListText76, gpioListText77},    {20, gpioListText78, gpioListText79}, {21, gpioListText80, gpioListText81}
};

#elif defined(CONFIG_IDF_TARGET_ESP32C6) || defined(ARDUINO_ESP32C6_DEV)

static const char gpioListText82[] PROGMEM = "0";
static const char gpioListText83[] PROGMEM = "GPIO0";
static const char gpioListText84[] PROGMEM = "1";
static const char gpioListText85[] PROGMEM = "GPIO1";
static const char gpioListText86[] PROGMEM = "2";
static const char gpioListText87[] PROGMEM = "GPIO2 (MISO)";
static const char gpioListText88[] PROGMEM = "3";
static const char gpioListText89[] PROGMEM = "GPIO3";
static const char gpioListText90[] PROGMEM = "4";
static const char gpioListText91[] PROGMEM = "GPIO4";
static const char gpioListText92[] PROGMEM = "5";
static const char gpioListText93[] PROGMEM = "GPIO5 (CS)";
static const char gpioListText94[] PROGMEM = "6";
static const char gpioListText95[] PROGMEM = "GPIO6 (SDA/SCK)";
static const char gpioListText96[] PROGMEM = "7";
static const char gpioListText97[] PROGMEM = "GPIO7 (SCL/MOSI)";
static const char gpioListText98[] PROGMEM = "8";
static const char gpioListText99[] PROGMEM = "GPIO8";
static const char gpioListText100[] PROGMEM = "9";
static const char gpioListText101[] PROGMEM = "GPIO9";
static const char gpioListText102[] PROGMEM = "10";
static const char gpioListText103[] PROGMEM = "GPIO10";
static const char gpioListText104[] PROGMEM = "11";
static const char gpioListText105[] PROGMEM = "GPIO11";
static const char gpioListText106[] PROGMEM = "12";
static const char gpioListText107[] PROGMEM = "GPIO12";
static const char gpioListText108[] PROGMEM = "13";
static const char gpioListText109[] PROGMEM = "GPIO13";
static const char gpioListText110[] PROGMEM = "14";
static const char gpioListText111[] PROGMEM = "GPIO14";
static const char gpioListText112[] PROGMEM = "15";
static const char gpioListText113[] PROGMEM = "GPIO15";
static const char gpioListText114[] PROGMEM = "16";
static const char gpioListText115[] PROGMEM = "GPIO16 (TX)";
static const char gpioListText116[] PROGMEM = "17";
static const char gpioListText117[] PROGMEM = "GPIO17 (RX)";
static const char gpioListText118[] PROGMEM = "18";
static const char gpioListText119[] PROGMEM = "GPIO18";
static const char gpioListText120[] PROGMEM = "19";
static const char gpioListText121[] PROGMEM = "GPIO19";
static const char gpioListText122[] PROGMEM = "20";
static const char gpioListText123[] PROGMEM = "GPIO20";
static const char gpioListText124[] PROGMEM = "21";
static const char gpioListText125[] PROGMEM = "GPIO21";
static const char gpioListText126[] PROGMEM = "22";
static const char gpioListText127[] PROGMEM = "GPIO22";
static const char gpioListText128[] PROGMEM = "23";
static const char gpioListText129[] PROGMEM = "GPIO23";
static const char gpioListText130[] PROGMEM = "30";
static const char gpioListText131[] PROGMEM = "GPIO30";
const GpioInfo gpioList[] PROGMEM = {
    {0, gpioListText82, gpioListText83},      {1, gpioListText84, gpioListText85},           {2, gpioListText86, gpioListText87},     {3, gpioListText88, gpioListText89},    {4, gpioListText90, gpioListText91},
    {5, gpioListText92, gpioListText93}, {6, gpioListText94, gpioListText95}, {7, gpioListText96, gpioListText97}, {8, gpioListText98, gpioListText99},    {9, gpioListText100, gpioListText101},
    {10, gpioListText102, gpioListText103},   {11, gpioListText104, gpioListText105},        {12, gpioListText106, gpioListText107},         {13, gpioListText108, gpioListText109}, {14, gpioListText110, gpioListText111},
    {15, gpioListText112, gpioListText113},   {16, gpioListText114, gpioListText115},   {17, gpioListText116, gpioListText117},    {18, gpioListText118, gpioListText119}, {19, gpioListText120, gpioListText121},
    {20, gpioListText122, gpioListText123},   {21, gpioListText124, gpioListText125},        {22, gpioListText126, gpioListText127},         {23, gpioListText128, gpioListText129}, {30, gpioListText130, gpioListText131}
};

#elif defined(CONFIG_IDF_TARGET_ESP32C5) || defined(ARDUINO_ESP32C5_DEV)

static const char gpioListText132[] PROGMEM = "0";
static const char gpioListText133[] PROGMEM = "GPIO0";
static const char gpioListText134[] PROGMEM = "1";
static const char gpioListText135[] PROGMEM = "GPIO1";
static const char gpioListText136[] PROGMEM = "2";
static const char gpioListText137[] PROGMEM = "GPIO2 (MISO)";
static const char gpioListText138[] PROGMEM = "3";
static const char gpioListText139[] PROGMEM = "GPIO3";
static const char gpioListText140[] PROGMEM = "4";
static const char gpioListText141[] PROGMEM = "GPIO4";
static const char gpioListText142[] PROGMEM = "5";
static const char gpioListText143[] PROGMEM = "GPIO5 (CS)";
static const char gpioListText144[] PROGMEM = "6";
static const char gpioListText145[] PROGMEM = "GPIO6 (SDA/SCK)";
static const char gpioListText146[] PROGMEM = "7";
static const char gpioListText147[] PROGMEM = "GPIO7 (SCL/MOSI)";
static const char gpioListText148[] PROGMEM = "8";
static const char gpioListText149[] PROGMEM = "GPIO8";
static const char gpioListText150[] PROGMEM = "9";
static const char gpioListText151[] PROGMEM = "GPIO9";
static const char gpioListText152[] PROGMEM = "10";
static const char gpioListText153[] PROGMEM = "GPIO10";
static const char gpioListText154[] PROGMEM = "11";
static const char gpioListText155[] PROGMEM = "GPIO11";
static const char gpioListText156[] PROGMEM = "12";
static const char gpioListText157[] PROGMEM = "GPIO12";
static const char gpioListText158[] PROGMEM = "13";
static const char gpioListText159[] PROGMEM = "GPIO13";
static const char gpioListText160[] PROGMEM = "14";
static const char gpioListText161[] PROGMEM = "GPIO14";
static const char gpioListText162[] PROGMEM = "15";
static const char gpioListText163[] PROGMEM = "GPIO15";
static const char gpioListText164[] PROGMEM = "16";
static const char gpioListText165[] PROGMEM = "GPIO16 (TX)";
static const char gpioListText166[] PROGMEM = "17";
static const char gpioListText167[] PROGMEM = "GPIO17 (RX)";
static const char gpioListText168[] PROGMEM = "18";
static const char gpioListText169[] PROGMEM = "GPIO18";
static const char gpioListText170[] PROGMEM = "19";
static const char gpioListText171[] PROGMEM = "GPIO19";
static const char gpioListText172[] PROGMEM = "20";
static const char gpioListText173[] PROGMEM = "GPIO20";
static const char gpioListText174[] PROGMEM = "21";
static const char gpioListText175[] PROGMEM = "GPIO21";
static const char gpioListText176[] PROGMEM = "22";
static const char gpioListText177[] PROGMEM = "GPIO22";
static const char gpioListText178[] PROGMEM = "23";
static const char gpioListText179[] PROGMEM = "GPIO23";
static const char gpioListText180[] PROGMEM = "24";
static const char gpioListText181[] PROGMEM = "GPIO24";
static const char gpioListText182[] PROGMEM = "25";
static const char gpioListText183[] PROGMEM = "GPIO25";
static const char gpioListText184[] PROGMEM = "26";
static const char gpioListText185[] PROGMEM = "GPIO26";
static const char gpioListText186[] PROGMEM = "27";
static const char gpioListText187[] PROGMEM = "GPIO27";
static const char gpioListText188[] PROGMEM = "28";
static const char gpioListText189[] PROGMEM = "GPIO28";
const GpioInfo gpioList[] PROGMEM = {
    {0, gpioListText132, gpioListText133},      {1, gpioListText134, gpioListText135},           {2, gpioListText136, gpioListText137},     {3, gpioListText138, gpioListText139},    {4, gpioListText140, gpioListText141},
    {5, gpioListText142, gpioListText143}, {6, gpioListText144, gpioListText145}, {7, gpioListText146, gpioListText147}, {8, gpioListText148, gpioListText149},    {9, gpioListText150, gpioListText151},
    {10, gpioListText152, gpioListText153},   {11, gpioListText154, gpioListText155},        {12, gpioListText156, gpioListText157},         {13, gpioListText158, gpioListText159}, {14, gpioListText160, gpioListText161},
    {15, gpioListText162, gpioListText163},   {16, gpioListText164, gpioListText165},   {17, gpioListText166, gpioListText167},    {18, gpioListText168, gpioListText169}, {19, gpioListText170, gpioListText171},
    {20, gpioListText172, gpioListText173},   {21, gpioListText174, gpioListText175},        {22, gpioListText176, gpioListText177},         {23, gpioListText178, gpioListText179}, {24, gpioListText180, gpioListText181},
    {25, gpioListText182, gpioListText183},   {26, gpioListText184, gpioListText185},        {27, gpioListText186, gpioListText187},         {28, gpioListText188, gpioListText189}
};

#elif defined(CONFIG_IDF_TARGET_ESP32S2) || defined(ARDUINO_ESP32S2_DEV)

static const char gpioListText190[] PROGMEM = "0";
static const char gpioListText191[] PROGMEM = "GPIO0";
static const char gpioListText192[] PROGMEM = "1";
static const char gpioListText193[] PROGMEM = "GPIO1";
static const char gpioListText194[] PROGMEM = "2";
static const char gpioListText195[] PROGMEM = "GPIO2";
static const char gpioListText196[] PROGMEM = "3";
static const char gpioListText197[] PROGMEM = "GPIO3";
static const char gpioListText198[] PROGMEM = "4";
static const char gpioListText199[] PROGMEM = "GPIO4";
static const char gpioListText200[] PROGMEM = "5";
static const char gpioListText201[] PROGMEM = "GPIO5";
static const char gpioListText202[] PROGMEM = "6";
static const char gpioListText203[] PROGMEM = "GPIO6";
static const char gpioListText204[] PROGMEM = "7";
static const char gpioListText205[] PROGMEM = "GPIO7";
static const char gpioListText206[] PROGMEM = "8";
static const char gpioListText207[] PROGMEM = "GPIO8 (SDA)";
static const char gpioListText208[] PROGMEM = "9";
static const char gpioListText209[] PROGMEM = "GPIO9 (SCL)";
static const char gpioListText210[] PROGMEM = "10";
static const char gpioListText211[] PROGMEM = "GPIO10 (CS)";
static const char gpioListText212[] PROGMEM = "11";
static const char gpioListText213[] PROGMEM = "GPIO11 (MOSI)";
static const char gpioListText214[] PROGMEM = "12";
static const char gpioListText215[] PROGMEM = "GPIO12";
static const char gpioListText216[] PROGMEM = "13";
static const char gpioListText217[] PROGMEM = "GPIO13 (MISO)";
static const char gpioListText218[] PROGMEM = "14";
static const char gpioListText219[] PROGMEM = "GPIO14";
static const char gpioListText220[] PROGMEM = "15";
static const char gpioListText221[] PROGMEM = "GPIO15";
static const char gpioListText222[] PROGMEM = "16";
static const char gpioListText223[] PROGMEM = "GPIO16";
static const char gpioListText224[] PROGMEM = "17";
static const char gpioListText225[] PROGMEM = "GPIO17";
static const char gpioListText226[] PROGMEM = "18";
static const char gpioListText227[] PROGMEM = "GPIO18";
static const char gpioListText228[] PROGMEM = "19";
static const char gpioListText229[] PROGMEM = "GPIO19";
static const char gpioListText230[] PROGMEM = "20";
static const char gpioListText231[] PROGMEM = "GPIO20";
static const char gpioListText232[] PROGMEM = "21";
static const char gpioListText233[] PROGMEM = "GPIO21";
static const char gpioListText234[] PROGMEM = "26";
static const char gpioListText235[] PROGMEM = "GPIO26";
static const char gpioListText236[] PROGMEM = "33";
static const char gpioListText237[] PROGMEM = "GPIO33";
static const char gpioListText238[] PROGMEM = "34";
static const char gpioListText239[] PROGMEM = "GPIO34";
static const char gpioListText240[] PROGMEM = "35";
static const char gpioListText241[] PROGMEM = "GPIO35";
static const char gpioListText242[] PROGMEM = "36";
static const char gpioListText243[] PROGMEM = "GPIO36 (SCK)";
static const char gpioListText244[] PROGMEM = "37";
static const char gpioListText245[] PROGMEM = "GPIO37";
static const char gpioListText246[] PROGMEM = "38";
static const char gpioListText247[] PROGMEM = "GPIO38";
static const char gpioListText248[] PROGMEM = "39";
static const char gpioListText249[] PROGMEM = "GPIO39";
static const char gpioListText250[] PROGMEM = "40";
static const char gpioListText251[] PROGMEM = "GPIO40";
static const char gpioListText252[] PROGMEM = "41";
static const char gpioListText253[] PROGMEM = "GPIO41";
static const char gpioListText254[] PROGMEM = "42";
static const char gpioListText255[] PROGMEM = "GPIO42";
static const char gpioListText256[] PROGMEM = "43";
static const char gpioListText257[] PROGMEM = "GPIO43 (TX)";
static const char gpioListText258[] PROGMEM = "44";
static const char gpioListText259[] PROGMEM = "GPIO44 (RX)";
static const char gpioListText260[] PROGMEM = "45";
static const char gpioListText261[] PROGMEM = "GPIO45";
static const char gpioListText262[] PROGMEM = "46";
static const char gpioListText263[] PROGMEM = "GPIO46";
const GpioInfo gpioList[] PROGMEM = {
    {0, gpioListText190, gpioListText191},         {1, gpioListText192, gpioListText193},           {2, gpioListText194, gpioListText195},    {3, gpioListText196, gpioListText197},           {4, gpioListText198, gpioListText199},
    {5, gpioListText200, gpioListText201},         {6, gpioListText202, gpioListText203},           {7, gpioListText204, gpioListText205},    {8, gpioListText206, gpioListText207},     {9, gpioListText208, gpioListText209},
    {10, gpioListText210, gpioListText211}, {11, gpioListText212, gpioListText213}, {12, gpioListText214, gpioListText215}, {13, gpioListText216, gpioListText217}, {14, gpioListText218, gpioListText219},
    {15, gpioListText220, gpioListText221},      {16, gpioListText222, gpioListText223},        {17, gpioListText224, gpioListText225}, {18, gpioListText226, gpioListText227},        {19, gpioListText228, gpioListText229},
    {20, gpioListText230, gpioListText231},      {21, gpioListText232, gpioListText233},        {26, gpioListText234, gpioListText235}, {33, gpioListText236, gpioListText237},        {34, gpioListText238, gpioListText239},
    {35, gpioListText240, gpioListText241},      {36, gpioListText242, gpioListText243},  {37, gpioListText244, gpioListText245}, {38, gpioListText246, gpioListText247},        {39, gpioListText248, gpioListText249},
    {40, gpioListText250, gpioListText251},      {41, gpioListText252, gpioListText253},        {42, gpioListText254, gpioListText255}, {43, gpioListText256, gpioListText257},   {44, gpioListText258, gpioListText259},
    {45, gpioListText260, gpioListText261},      {46, gpioListText262, gpioListText263}
};

#elif defined(CONFIG_IDF_TARGET_ESP32S3) || defined(ARDUINO_ESP32S3_DEV)

static const char gpioListText264[] PROGMEM = "0";
static const char gpioListText265[] PROGMEM = "GPIO0";
static const char gpioListText266[] PROGMEM = "1";
static const char gpioListText267[] PROGMEM = "GPIO1";
static const char gpioListText268[] PROGMEM = "2";
static const char gpioListText269[] PROGMEM = "GPIO2";
static const char gpioListText270[] PROGMEM = "3";
static const char gpioListText271[] PROGMEM = "GPIO3";
static const char gpioListText272[] PROGMEM = "4";
static const char gpioListText273[] PROGMEM = "GPIO4";
static const char gpioListText274[] PROGMEM = "5";
static const char gpioListText275[] PROGMEM = "GPIO5";
static const char gpioListText276[] PROGMEM = "6";
static const char gpioListText277[] PROGMEM = "GPIO6";
static const char gpioListText278[] PROGMEM = "7";
static const char gpioListText279[] PROGMEM = "GPIO7";
static const char gpioListText280[] PROGMEM = "8";
static const char gpioListText281[] PROGMEM = "GPIO8 (SDA)";
static const char gpioListText282[] PROGMEM = "9";
static const char gpioListText283[] PROGMEM = "GPIO9 (SCL)";
static const char gpioListText284[] PROGMEM = "10";
static const char gpioListText285[] PROGMEM = "GPIO10 (CS)";
static const char gpioListText286[] PROGMEM = "11";
static const char gpioListText287[] PROGMEM = "GPIO11 (MOSI)";
static const char gpioListText288[] PROGMEM = "12";
static const char gpioListText289[] PROGMEM = "GPIO12 (SCK)";
static const char gpioListText290[] PROGMEM = "13";
static const char gpioListText291[] PROGMEM = "GPIO13 (MISO)";
static const char gpioListText292[] PROGMEM = "14";
static const char gpioListText293[] PROGMEM = "GPIO14";
static const char gpioListText294[] PROGMEM = "15";
static const char gpioListText295[] PROGMEM = "GPIO15";
static const char gpioListText296[] PROGMEM = "16";
static const char gpioListText297[] PROGMEM = "GPIO16";
static const char gpioListText298[] PROGMEM = "17";
static const char gpioListText299[] PROGMEM = "GPIO17";
static const char gpioListText300[] PROGMEM = "18";
static const char gpioListText301[] PROGMEM = "GPIO18";
static const char gpioListText302[] PROGMEM = "19";
static const char gpioListText303[] PROGMEM = "GPIO19";
static const char gpioListText304[] PROGMEM = "20";
static const char gpioListText305[] PROGMEM = "GPIO20";
static const char gpioListText306[] PROGMEM = "21";
static const char gpioListText307[] PROGMEM = "GPIO21";
static const char gpioListText308[] PROGMEM = "35";
static const char gpioListText309[] PROGMEM = "GPIO35";
static const char gpioListText310[] PROGMEM = "36";
static const char gpioListText311[] PROGMEM = "GPIO36";
static const char gpioListText312[] PROGMEM = "37";
static const char gpioListText313[] PROGMEM = "GPIO37";
static const char gpioListText314[] PROGMEM = "38";
static const char gpioListText315[] PROGMEM = "GPIO38";
static const char gpioListText316[] PROGMEM = "39";
static const char gpioListText317[] PROGMEM = "GPIO39";
static const char gpioListText318[] PROGMEM = "40";
static const char gpioListText319[] PROGMEM = "GPIO40";
static const char gpioListText320[] PROGMEM = "41";
static const char gpioListText321[] PROGMEM = "GPIO41";
static const char gpioListText322[] PROGMEM = "42";
static const char gpioListText323[] PROGMEM = "GPIO42";
static const char gpioListText324[] PROGMEM = "43";
static const char gpioListText325[] PROGMEM = "GPIO43 (TX)";
static const char gpioListText326[] PROGMEM = "44";
static const char gpioListText327[] PROGMEM = "GPIO44 (RX)";
static const char gpioListText328[] PROGMEM = "45";
static const char gpioListText329[] PROGMEM = "GPIO45";
static const char gpioListText330[] PROGMEM = "46";
static const char gpioListText331[] PROGMEM = "GPIO46";
static const char gpioListText332[] PROGMEM = "47";
static const char gpioListText333[] PROGMEM = "GPIO47";
static const char gpioListText334[] PROGMEM = "48";
static const char gpioListText335[] PROGMEM = "GPIO48";
const GpioInfo gpioList[] PROGMEM = {{0, gpioListText264, gpioListText265},          {1, gpioListText266, gpioListText267},           {2, gpioListText268, gpioListText269},         {3, gpioListText270, gpioListText271},
                             {4, gpioListText272, gpioListText273},          {5, gpioListText274, gpioListText275},           {6, gpioListText276, gpioListText277},         {7, gpioListText278, gpioListText279},
                             {8, gpioListText280, gpioListText281},    {9, gpioListText282, gpioListText283},     {10, gpioListText284, gpioListText285}, {11, gpioListText286, gpioListText287},
                             {12, gpioListText288, gpioListText289}, {13, gpioListText290, gpioListText291}, {14, gpioListText292, gpioListText293},      {15, gpioListText294, gpioListText295},
                             {16, gpioListText296, gpioListText297},       {17, gpioListText298, gpioListText299},        {18, gpioListText300, gpioListText301},      {19, gpioListText302, gpioListText303},
                             {20, gpioListText304, gpioListText305},       {21, gpioListText306, gpioListText307},        {35, gpioListText308, gpioListText309},      {36, gpioListText310, gpioListText311},
                             {37, gpioListText312, gpioListText313},       {38, gpioListText314, gpioListText315},        {39, gpioListText316, gpioListText317},      {40, gpioListText318, gpioListText319},
                             {41, gpioListText320, gpioListText321},       {42, gpioListText322, gpioListText323},        {43, gpioListText324, gpioListText325}, {44, gpioListText326, gpioListText327},
                             {45, gpioListText328, gpioListText329},       {46, gpioListText330, gpioListText331},        {47, gpioListText332, gpioListText333},      {48, gpioListText334, gpioListText335}
};

#elif defined(ARDUINO_ARCH_ESP32)

static const char gpioListText336[] PROGMEM = "0";
static const char gpioListText337[] PROGMEM = "GPIO0";
static const char gpioListText338[] PROGMEM = "2";
static const char gpioListText339[] PROGMEM = "GPIO2";
static const char gpioListText340[] PROGMEM = "4";
static const char gpioListText341[] PROGMEM = "GPIO4";
static const char gpioListText342[] PROGMEM = "5";
static const char gpioListText343[] PROGMEM = "GPIO5";
static const char gpioListText344[] PROGMEM = "12";
static const char gpioListText345[] PROGMEM = "GPIO12";
static const char gpioListText346[] PROGMEM = "13";
static const char gpioListText347[] PROGMEM = "GPIO13";
static const char gpioListText348[] PROGMEM = "14";
static const char gpioListText349[] PROGMEM = "GPIO14";
static const char gpioListText350[] PROGMEM = "15";
static const char gpioListText351[] PROGMEM = "GPIO15";
static const char gpioListText352[] PROGMEM = "18";
static const char gpioListText353[] PROGMEM = "GPIO18";
static const char gpioListText354[] PROGMEM = "19";
static const char gpioListText355[] PROGMEM = "GPIO19";
static const char gpioListText356[] PROGMEM = "21";
static const char gpioListText357[] PROGMEM = "GPIO21";
static const char gpioListText358[] PROGMEM = "22";
static const char gpioListText359[] PROGMEM = "GPIO22";
static const char gpioListText360[] PROGMEM = "23";
static const char gpioListText361[] PROGMEM = "GPIO23";
static const char gpioListText362[] PROGMEM = "25";
static const char gpioListText363[] PROGMEM = "GPIO25";
static const char gpioListText364[] PROGMEM = "26";
static const char gpioListText365[] PROGMEM = "GPIO26";
static const char gpioListText366[] PROGMEM = "27";
static const char gpioListText367[] PROGMEM = "GPIO27";
static const char gpioListText368[] PROGMEM = "32";
static const char gpioListText369[] PROGMEM = "GPIO32";
static const char gpioListText370[] PROGMEM = "33";
static const char gpioListText371[] PROGMEM = "GPIO33";
static const char gpioListText372[] PROGMEM = "16";
static const char gpioListText373[] PROGMEM = "GPIO16";
static const char gpioListText374[] PROGMEM = "3";
static const char gpioListText375[] PROGMEM = "GPIO3";
static const char gpioListText376[] PROGMEM = "1";
static const char gpioListText377[] PROGMEM = "GPIO1";
static const char gpioListText378[] PROGMEM = "17";
static const char gpioListText379[] PROGMEM = "GPIO17";
static const char gpioListText380[] PROGMEM = "34";
static const char gpioListText381[] PROGMEM = "GPIO34 (input only)";
static const char gpioListText382[] PROGMEM = "35";
static const char gpioListText383[] PROGMEM = "GPIO35 (input only)";
static const char gpioListText384[] PROGMEM = "36";
static const char gpioListText385[] PROGMEM = "GPIO36 (input only)";
static const char gpioListText386[] PROGMEM = "37";
static const char gpioListText387[] PROGMEM = "GPIO37 (input only)";
static const char gpioListText388[] PROGMEM = "38";
static const char gpioListText389[] PROGMEM = "GPIO38 (input only)";
static const char gpioListText390[] PROGMEM = "39";
static const char gpioListText391[] PROGMEM = "GPIO39 (input only)";
const GpioInfo gpioList[] PROGMEM = {{0, gpioListText336, gpioListText337},    {1, gpioListText376, gpioListText377},    {2, gpioListText338, gpioListText339},    {3, gpioListText374, gpioListText375},    {4, gpioListText340, gpioListText341},    {5, gpioListText342, gpioListText343},    {12, gpioListText344, gpioListText345},
                             {13, gpioListText346, gpioListText347}, {14, gpioListText348, gpioListText349}, {15, gpioListText350, gpioListText351}, {16, gpioListText372, gpioListText373}, {17, gpioListText378, gpioListText379}, {18, gpioListText352, gpioListText353}, {19, gpioListText354, gpioListText355},
                             {21, gpioListText356, gpioListText357}, {22, gpioListText358, gpioListText359}, {23, gpioListText360, gpioListText361}, {25, gpioListText362, gpioListText363}, {26, gpioListText364, gpioListText365},
                             {27, gpioListText366, gpioListText367}, {32, gpioListText368, gpioListText369}, {33, gpioListText370, gpioListText371}, {34, gpioListText380, gpioListText381}, {35, gpioListText382, gpioListText383},
                             {36, gpioListText384, gpioListText385}, {37, gpioListText386, gpioListText387}, {38, gpioListText388, gpioListText389}, {39, gpioListText390, gpioListText391}
};

#endif

const size_t gpioListSize = sizeof(gpioList) / sizeof(gpioList[0]);
GpioInfo getGpioInfo(size_t index) {
  GpioInfo result{};
  if (index < gpioListSize) memcpy_P(&result, &gpioList[index], sizeof(result));
  return result;
}
