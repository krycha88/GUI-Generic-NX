#pragma once

#if defined(SUPLA_LAN_WT32_ETH01) && defined(SUPLA_LAN_LAN8710A)
#error "Select only one LAN board preset"
#endif

#if defined(SUPLA_LAN_WT32_ETH01) || defined(SUPLA_LAN_LAN8710A)
#ifndef SUPLA_LAN_LAN8720
#define SUPLA_LAN_LAN8720
#endif
#endif

#ifdef SUPLA_LAN_W5500
#ifndef SUPLA_LAN_CS
#define SUPLA_LAN_CS 5
#endif
#ifndef SUPLA_LAN_IRQ
#define SUPLA_LAN_IRQ 4
#endif
#ifndef SUPLA_LAN_RST
#define SUPLA_LAN_RST -1
#endif
#ifndef SUPLA_LAN_SCK
#define SUPLA_LAN_SCK 18
#endif
#ifndef SUPLA_LAN_MISO
#define SUPLA_LAN_MISO 19
#endif
#ifndef SUPLA_LAN_MOSI
#define SUPLA_LAN_MOSI 23
#endif
#endif

#ifdef SUPLA_LAN_LAN8720
#if defined(SUPLA_LAN_PHY_ADDR_0) + defined(SUPLA_LAN_PHY_ADDR_1) > 1
#error "Select only one SUPLA_LAN_PHY_ADDR option"
#endif
#if defined(SUPLA_LAN_PHY_ADDR_0)
#ifdef SUPLA_LAN_PHY_ADDR
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_PHY_ADDR 0
#elif defined(SUPLA_LAN_PHY_ADDR_1)
#ifdef SUPLA_LAN_PHY_ADDR
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_PHY_ADDR 1
#endif

#if defined(SUPLA_LAN_POWER_NONE) + defined(SUPLA_LAN_POWER_GPIO5) + defined(SUPLA_LAN_POWER_GPIO12) + defined(SUPLA_LAN_POWER_GPIO16) > 1
#error "Select only one SUPLA_LAN_POWER option"
#endif
#if defined(SUPLA_LAN_POWER_NONE)
#ifdef SUPLA_LAN_POWER
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_POWER -1
#elif defined(SUPLA_LAN_POWER_GPIO5)
#ifdef SUPLA_LAN_POWER
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_POWER 5
#elif defined(SUPLA_LAN_POWER_GPIO12)
#ifdef SUPLA_LAN_POWER
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_POWER 12
#elif defined(SUPLA_LAN_POWER_GPIO16)
#ifdef SUPLA_LAN_POWER
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_POWER 16
#endif

#if defined(SUPLA_LAN_CLK_GPIO0_IN) + defined(SUPLA_LAN_CLK_GPIO0_OUT) + defined(SUPLA_LAN_CLK_GPIO16_OUT) + defined(SUPLA_LAN_CLK_GPIO17_OUT) > 1
#error "Select only one SUPLA_LAN_CLK_MODE option"
#endif
#if defined(SUPLA_LAN_CLK_GPIO0_IN)
#ifdef SUPLA_LAN_CLK_MODE
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_CLK_MODE ETH_CLOCK_GPIO0_IN
#elif defined(SUPLA_LAN_CLK_GPIO0_OUT)
#ifdef SUPLA_LAN_CLK_MODE
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_CLK_MODE ETH_CLOCK_GPIO0_OUT
#elif defined(SUPLA_LAN_CLK_GPIO16_OUT)
#ifdef SUPLA_LAN_CLK_MODE
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_CLK_MODE ETH_CLOCK_GPIO16_OUT
#elif defined(SUPLA_LAN_CLK_GPIO17_OUT)
#ifdef SUPLA_LAN_CLK_MODE
#error "Do not combine LAN parameter flags with explicit values"
#endif
#define SUPLA_LAN_CLK_MODE ETH_CLOCK_GPIO17_OUT
#endif

#ifdef SUPLA_LAN_WT32_ETH01
#ifndef SUPLA_LAN_PHY_ADDR
#define SUPLA_LAN_PHY_ADDR 1
#endif
#ifndef SUPLA_LAN_POWER
#define SUPLA_LAN_POWER 16
#endif
#elif defined(SUPLA_LAN_LAN8710A)
#ifndef SUPLA_LAN_PHY_ADDR
#define SUPLA_LAN_PHY_ADDR 0
#endif
#ifndef SUPLA_LAN_POWER
#define SUPLA_LAN_POWER 5
#endif
#else
#ifndef SUPLA_LAN_PHY_ADDR
#define SUPLA_LAN_PHY_ADDR 0
#endif
#ifndef SUPLA_LAN_POWER
#define SUPLA_LAN_POWER -1
#endif
#endif
#ifndef SUPLA_LAN_MDC
#define SUPLA_LAN_MDC 23
#endif
#ifndef SUPLA_LAN_MDIO
#define SUPLA_LAN_MDIO 18
#endif
#ifndef SUPLA_LAN_CLK_MODE
#define SUPLA_LAN_CLK_MODE ETH_CLOCK_GPIO0_IN
#endif
#endif


#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_LAN8720)
#include <ETH.h>
static_assert(!((SUPLA_LAN_POWER == 0 && (SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO0_IN || SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO0_OUT)) || (SUPLA_LAN_POWER == 16 && SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO16_OUT) || (SUPLA_LAN_POWER == 17 && SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO17_OUT)),
              "LAN power and clock cannot use the same GPIO");
#endif

namespace Supla {
namespace Html {
static inline const char* lanPinFunction(int gpio) {
  if (gpio < 0) {
    return nullptr;
  }
#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_LAN_W5500)
  if (gpio == SUPLA_LAN_CS) return "LAN W5500 CS";
  if (gpio == SUPLA_LAN_IRQ) return "LAN W5500 IRQ";
  if (gpio == SUPLA_LAN_RST) return "LAN W5500 RST";
  if (gpio == SUPLA_LAN_SCK) return "LAN W5500 SCK";
  if (gpio == SUPLA_LAN_MISO) return "LAN W5500 MISO";
  if (gpio == SUPLA_LAN_MOSI) return "LAN W5500 MOSI";
#elif defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_LAN8720)
  if (gpio == SUPLA_LAN_MDC) return "LAN LAN8720 MDC";
  if (gpio == SUPLA_LAN_MDIO) return "LAN LAN8720 MDIO";
  if (gpio == SUPLA_LAN_POWER) return "LAN LAN8720 POWER";
  const int clockPin = SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO16_OUT ? 16 :
                       SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO17_OUT ? 17 : 0;
  if (gpio == clockPin) return "LAN LAN8720 REF_CLK";
  if (gpio == 19) return "LAN LAN8720 TXD0";
  if (gpio == 22) return "LAN LAN8720 TXD1";
  if (gpio == 21) return "LAN LAN8720 TX_EN";
  if (gpio == 25) return "LAN LAN8720 RXD0";
  if (gpio == 26) return "LAN LAN8720 RXD1";
  if (gpio == 27) return "LAN LAN8720 CRS_DV";
#endif
  return nullptr;
}
}  // namespace Html
}  // namespace Supla
