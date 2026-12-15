// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later


#include <Arduino.h>
#if defined(ESP32)
#include "esp_heap_caps.h"
#endif

#include <supla/network/html_element.h>
#include "../device/meter_state_eeprom.h"
#include "../network/flash_web.h"
#include "../language/language.h"

namespace Supla {
namespace Html {
class FreeMemoryDisplay : public Supla::HtmlElement {
 public:
  FreeMemoryDisplay() : HtmlElement(HTML_SECTION_DEVICE_INFO) {
  }

  void send(Supla::WebSender* sender) {
    sender->send("<span>");
    char buffer[32];
#if defined(ESP32)
    const auto sendHeap = [&](const char *name, uint32_t caps) {
      const auto freeBytes = heap_caps_get_free_size(caps);
      const auto largest = heap_caps_get_largest_free_block(caps);
      Supla::sendFlash(sender, PSTR("<br>" S_FREE_MEMORY " "));
      sender->send(name);
      SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), ": %lu " S_BYTES,
                         static_cast<unsigned long>(freeBytes));
      sender->send(buffer);
      Supla::sendFlash(sender, PSTR("<br>" S_LARGEST_FREE_BLOCK " "));
      sender->send(name);
      SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), ": %lu " S_BYTES,
                         static_cast<unsigned long>(largest));
      sender->send(buffer);
    };
    sendHeap("DRAM", MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    constexpr auto externalHeap = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    if (heap_caps_get_total_size(externalHeap)) sendHeap("PSRAM", externalHeap);
#else
    Supla::sendFlash(sender, PSTR("<br>" S_FREE_MEMORY ":"));
    uint32_t freeHeap = ESP.getFreeHeap();
    SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), " %lu " S_BYTES,
             static_cast<unsigned long>(freeHeap));
    sender->send(buffer);

#if defined(ARDUINO_ARCH_ESP8266)
    Supla::sendFlash(sender, PSTR("<br>" S_LARGEST_FREE_BLOCK ":"));
    SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), " %u " S_BYTES,
             static_cast<unsigned int>(ESP.getMaxFreeBlockSize()));
    sender->send(buffer);

    Supla::sendFlash(sender, PSTR("<br>" S_HEAP_FRAGMENTATION ":"));
    snprintf(buffer, sizeof(buffer), " %u%%",
             static_cast<unsigned int>(ESP.getHeapFragmentation()));
    sender->send(buffer);
#endif
#endif

#ifdef SUPLA_LOCAL_METER_STATE
    Supla::sendFlash(sender, PSTR("<br>" S_EEPROM_WRITE_COUNT ": "));
    SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), "%lu",
             static_cast<unsigned long>(eeprom.getWriteCount()));
    sender->send(buffer);
#endif

    sender->send("</span>");
  }
};

}  // namespace Html
}  // namespace Supla
