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

    // szukamy, czy kanał już istnieje
    for (uint8_t i = 0; i < channelCount; i++) {
      if (channels[i].gpio == gpio) {
        // jeśli funkcja = NONE, usuń kanał
        if (func->type == CHANNEL_NONE) {
          for (uint8_t j = i; j < channelCount - 1; j++) {
            channels[j] = channels[j + 1];
          }
          channelCount--;
          saveChannels();
          Serial.printf("Removed channel GPIO %u\n", gpio);
          return true;
        }

        // aktualizuj istniejący kanał
        channels[i].type = func->type;
        channels[i].index = func->index;

        // jeśli przycisk, zachowaj buttonType lub ustaw domyślnie 0
        if (func->type == CHANNEL_BUTTON && channels[i].buttonType > 3)
          channels[i].buttonType = 0;

        saveChannels();
        Serial.printf("Updated channel: GPIO %u -> type %u, index %u\n", gpio, func->type, func->index);
        return true;
      }
    }

    // dodaj nowy kanał jeśli funkcja != NONE
    if (func->type != CHANNEL_NONE) {
      if (channelCount < MAX_CHANNELS) {
        channels[channelCount].gpio = gpio;
        channels[channelCount].type = func->type;
        channels[channelCount].index = func->index;
        channels[channelCount].buttonType = (func->type == CHANNEL_BUTTON) ? 0 : 0;
        channelCount++;
        saveChannels();
        Serial.printf("Added new channel: GPIO %u -> type %u, index %u\n", gpio, func->type, func->index);
        return true;
      }
      else {
        Serial.println("No space to add new channel!");
        return false;
      }
    }

    return true;
  }
};
}  // namespace Html
}  // namespace Supla