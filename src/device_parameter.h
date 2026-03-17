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

    Serial.printf("\n[REQ] GPIO=%d funcId=%d\n", gpio, funcId);

    // --- znajdź funkcję w tabeli ---
    GpioFunction* func = nullptr;
    for (auto& f : gpioFunctions) {
      if (f.index == funcId) {
        func = &f;
        break;
      }
    }

    if (!func) {
      Serial.printf("[ERR] No function for ID=%d\n", funcId);
      return false;
    }

    Serial.printf("[MAP] %s (index=%d base=%d)\n", func->name, func->index, func->base);

    // --- szukaj istniejącego kanału ---
    for (uint8_t i = 0; i < channelCount; i++) {
      if (channels[i].gpio == gpio) {
        Serial.printf("[FOUND] Channel idx=%d supla=%u\n", i, channels[i].suplaChannelNumber);

        // usuwanie
        if (func->type == CHANNEL_NONE) {
          Serial.println("[DO] remove");
          for (uint8_t j = i; j < channelCount - 1; j++) channels[j] = channels[j + 1];
          channelCount--;
          saveChannels();
          return true;
        }

        // aktualizacja (supla NIE zmieniamy)
        Serial.println("[DO] update");
        channels[i].type = func->type;
        channels[i].index = func->index;
        saveChannels();
        return true;
      }
    }

    // --- nowy kanał ---
    if (func->type != CHANNEL_NONE) {
      if (channelCount >= MAX_CHANNELS) {
        Serial.println("[ERR] No slots");
        return false;
      }

      Serial.println("[NEW] create channel");

      channels[channelCount].gpio = gpio;
      channels[channelCount].type = func->type;
      channels[channelCount].index = func->index;
      channels[channelCount].buttonType = 0;

      uint8_t supla = findFreeSuplaChannel(func->base);
      channels[channelCount].suplaChannelNumber = supla;

      Serial.printf("[SUPLA] assigned=%u (base=%d)\n", supla, func->base);

      channelCount++;
      saveChannels();
      return true;
    }

    return true;
  }
};
}  // namespace Html
}  // namespace Supla