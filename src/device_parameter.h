#pragma once
#include "device_config.h"
#include "storage.h"

#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include <supla/tools.h>

namespace Supla {
namespace Html {

class DeviceParameter : public Supla::HtmlElement {
 public:
  DeviceParameter() : HtmlElement(HTML_SECTION_FORM) {
  }

  void send(Supla::WebSender* sender) {
    sender->send("<h3>GPIO Functions</h3>");

    for (auto& g : gpioList) {
      int selectedFunction = -1;

      // sprawdź jaka funkcja jest przypisana do GPIO
      for (uint8_t i = 0; i < channelCount; i++) {
        auto& ch = channels[i];

        if (ch.gpio == g.gpio) {
          selectedFunction = ch.index;
          break;
        }
      }

      //::ChannelType selectedType = CHANNEL_NONE;

      sender->send("<div class=\"form-field\">");

      sender->sendLabelFor(g.gpioStr, g.label);

      sender->send("<select");
      sender->sendNameAndId(g.gpioStr);
      sender->send(">");

      for (auto& f : gpioFunctions) {
        // if (selectedFunction == f.index)
        // selectedType = f.type;

        char idBuf[8];
        snprintf(idBuf, sizeof(idBuf), "%d", f.index);

        sender->send("<option value=\"");
        sender->send(idBuf);
        sender->send("\"");

        sender->send(selected(selectedFunction == f.index));

        sender->send(">");
        sender->send(f.name);
        sender->send("</option>");
      }

      sender->send("</select>");
      sender->send("</div>");
    }
  }

  bool handleResponse(const char* key, const char* value) {
    int gpio = atoi(key);
    int funcId = atoi(value);

    GpioFunction* func = nullptr;

    for (auto& f : gpioFunctions) {
      if (f.index == funcId) {
        func = &f;
        break;
      }
    }

    if (!func) {
      Serial.printf("Unknown function ID: %d\n", funcId);
      return false;
    }

    // --- SZUKAJ ISTNIEJĄCEGO KANAŁU ---
    for (uint8_t i = 0; i < channelCount; i++) {
      if (channels[i].gpio == gpio) {
        // USUWANIE FUNKCJI
        if (func->type == CHANNEL_NONE) {
          for (uint8_t j = i; j < channelCount - 1; j++) channels[j] = channels[j + 1];

          channelCount--;
          saveChannels();
          Serial.printf("Channel removed GPIO %d\n", gpio);
          return true;
        }

        // BLOKADA: rodzina musi być ta sama
        if (getFamily(channels[i].type) != func->family) {
          Serial.printf("FAMILY BLOCK: cannot change %d → %d\n", channels[i].type, func->type);
          return false;
        }

        // BLOKADA: grupa musi być ta sama
        if (channels[i].index != func->index && func->group != 0 && func->group != gpioFunctions[i].group) {
          Serial.println("GROUP BLOCK: groups differ");
          return false;
        }

        // --- AKTUALIZACJA ---
        channels[i].type = func->type;
        channels[i].index = func->index;

        // suplaChannel must follow the same function group
        channels[i].suplaChannelNumber = calcSuplaChannel(func);

        saveChannels();

        Serial.printf("Updated channel GPIO %d → Supla %u\n", gpio, channels[i].suplaChannelNumber);

        return true;
      }
    }

    // --- NOWY KANAŁ ---
    if (func->type != CHANNEL_NONE) {
      if (channelCount < MAX_CHANNELS) {
        channels[channelCount].gpio = gpio;
        channels[channelCount].type = func->type;
        channels[channelCount].index = func->index;
        channels[channelCount].buttonType = 0;
        channels[channelCount].suplaChannelNumber = calcSuplaChannel(func);

        channelCount++;

        saveChannels();

        Serial.printf("New channel GPIO %d → Supla %u\n", gpio, channels[channelCount - 1].suplaChannelNumber);

        return true;
      }

      Serial.println("No channel slots left!");
      return false;
    }

    return true;
  }
};
}  // namespace Html
}  // namespace Supla