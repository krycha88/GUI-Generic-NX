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
    Supla::sendFlash(sender, PSTR("<br>" S_FREE_MEMORY ":"));

    // Pobranie wolnej pamięci
    uint32_t freeHeap = ESP.getFreeHeap();

    char buffer[32];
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

#if defined(ESP32)
    // Dodatkowo można wyświetlić DRAM/PSRAM jeśli ESP32
    uint32_t dram = heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
    SUPLA_WEB_SNPRINTF(buffer, sizeof(buffer), " (DRAM: %lu " S_BYTES ")",
             static_cast<unsigned long>(dram));
    sender->send(buffer);
#endif

#ifdef SUPLA_LOCAL_METER_STATE
    Supla::sendFlash(sender, PSTR("<br>" S_EEPROM_WRITE_INTERVAL ": "));
    const int seconds = eeprom.getWriteIntervalSeconds();
    if (seconds < 0) {
      sender->send("&mdash;");
    } else {
      sender->send(seconds);
      sender->send(" s");
    }
#endif

    sender->send("</span>");
  }
};

}  // namespace Html
}  // namespace Supla
