#pragma once

#ifdef SUPLA_LAN_WT32_ETH01
#ifndef SUPLA_LAN_LAN8720
#define SUPLA_LAN_LAN8720
#endif
#endif

#ifdef SUPLA_LAN_W5500
#define SUPLA_LAN_CS 5
#define SUPLA_LAN_IRQ 4
#define SUPLA_LAN_RST -1
#define SUPLA_LAN_SCK 18
#define SUPLA_LAN_MISO 19
#define SUPLA_LAN_MOSI 23
#endif

#ifdef SUPLA_LAN_LAN8720
#ifdef SUPLA_LAN_WT32_ETH01
#define SUPLA_LAN_PHY_ADDR 1
#define SUPLA_LAN_POWER 16
#else
#define SUPLA_LAN_PHY_ADDR 0
#define SUPLA_LAN_POWER -1
#endif
#define SUPLA_LAN_MDC 23
#define SUPLA_LAN_MDIO 18
#define SUPLA_LAN_CLK_MODE ETH_CLOCK_GPIO0_IN
#endif

#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_LAN8720)
#include <ETH.h>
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
