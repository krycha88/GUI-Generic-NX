#pragma once
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include <supla/tools.h>
#include "storage.h"
#include "device_config.h"
#include "GpioBoardProfiles.h"

namespace Supla {
namespace Html {

class ButtonParameter : public Supla::HtmlElement {
 public:
  ButtonParameter() : HtmlElement(HTML_SECTION_FORM) {
  }

  void send(Supla::WebSender* sender) {
    bool anyButton = false;

    for (uint8_t i = 0; i < channelCount; i++) {
      if (channels[i].type == CHANNEL_BUTTON || channels[i].type == CHANNEL_BUTTON_INVERTED) {
        anyButton = true;
        break;
      }
    }

    if (anyButton) {
      sender->send("</div>");
      sender->send("<div class=\"box\">");
      sender->send("<h3>Button Parameters</h3>");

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

        ::ChannelType selectedType = CHANNEL_NONE;

        // znajdź typ funkcji dla tego indexu
        for (auto& f : gpioFunctions) {
          if (f.index == selectedFunction) {
            selectedType = f.type;
            break;
          }
        }

        // jeśli to przycisk, pokaż dodatkowy select
        if (selectedType == CHANNEL_BUTTON || selectedType == CHANNEL_BUTTON_INVERTED) {
          char name[20];
          snprintf(name, sizeof(name), "btnType%d", g.gpio);

          sender->send("<div class=\"form-field\">");

          // label z numerem GPIO
          char labelBuf[50];
          snprintf(labelBuf, sizeof(labelBuf), "Button GPIO %d type", g.gpio);
          sender->sendLabelFor(name, labelBuf);

          sender->send("<select");
          sender->sendNameAndId(name);
          sender->send(">");

          // znajdź obecny buttonType
          uint8_t selectedButtonType = 0;
          for (uint8_t i = 0; i < channelCount; i++) {
            if (channels[i].gpio == g.gpio) {
              selectedButtonType = channels[i].buttonType;
              break;
            }
          }

          // const char* names[] = {"Monostable", "Bistable", "Motion sensor", "Central control"};
          const char* names[] = {"Monostable", "Bistable", "Motion sensor"};

          for (uint8_t i = 0; i < (sizeof(names) / sizeof(names[0])); i++) {
            sender->send("<option value=\"");
            char buf[4];
            snprintf(buf, sizeof(buf), "%d", i);
            sender->send(buf);
            sender->send("\"");

            if (i == selectedButtonType)
              sender->send(" selected");

            sender->send(">");
            sender->send(names[i]);
            sender->send("</option>");
          }

          sender->send("</select>");
          sender->send("</div>");
        }
      }
    }
  }

  bool handleResponse(const char* key, const char* value) {
    // 🔹 obsługa buttonType tylko
    if (strncmp(key, "btnType", 7) == 0) {
      int gpio = atoi(key + 7);   // odczyt numeru GPIO z "btnTypeX"
      int btnType = atoi(value);  // odczyt wartości selecta

      // znajdź kanał o tym GPIO
      for (uint8_t i = 0; i < channelCount; i++) {
        if (channels[i].gpio == gpio) {
          // ustaw tylko jeśli kanał jest BUTTON
          if (channels[i].type == CHANNEL_BUTTON || channels[i].type == CHANNEL_BUTTON) {
            if (btnType <= 3) {
              channels[i].buttonType = btnType;  // bezpieczne wartości 0-3
            }
            else {
              channels[i].buttonType = 0;  // domyślnie Monostable
            }

            saveChannels();  // zapis do pamięci
            Serial.printf("Button type GPIO %d -> %d\n", gpio, channels[i].buttonType);
          }
          return true;
        }
      }

      // jeśli kanał nie istnieje lub nie jest BUTTON
      return true;
    }

    // jeśli to nie btnType, nic nie robimy tutaj
    return false;
  }
};
}  // namespace Html
}  // namespace Supla