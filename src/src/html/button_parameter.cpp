#include "button_parameter.h"

#include "../device/gpio_board_profiles.h"
#include "../device/device_config.h"
#include "../device/storage.h"


namespace Supla {
namespace Html {

ButtonParameter::ButtonParameter() : Supla::HtmlElement(HTML_SECTION_FORM) {
}

void ButtonParameter::send(Supla::WebSender *sender) {
  bool anyButton = false;

  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].type == CHANNEL_BUTTON || config.channels[i].type == CHANNEL_BUTTON_INVERTED) {
      anyButton = true;
      break;
    }
  }

  if (!anyButton)
    return;

  sender->send("</div>");
  sender->send("<div class=\"box\">");
  sender->send("<h3>Button Parameters</h3>");

  for (size_t i = 0; i < gpioListSize; i++) {
    auto &g = gpioList[i];
    int selectedFunction = -1;

    for (uint8_t i = 0; i < config.channelCount; i++) {
      auto &ch = config.channels[i];
      if (ch.gpio == g.gpio) {
        selectedFunction = ch.functionId;
        break;
      }
    }

    ChannelType selectedType = CHANNEL_NONE;

    for (int i = 0; i < gpioFunctionsCount; i++) {
      auto &f = gpioFunctions[i];

      if (f.functionId == selectedFunction) {
        selectedType = f.type;
        break;
      }
    }

    if (selectedType == CHANNEL_BUTTON || selectedType == CHANNEL_BUTTON_INVERTED) {
      char name[20];
      snprintf(name, sizeof(name), "btnType%d", g.gpio);

      sender->send("<div class=\"form-field\">");

      char labelBuf[50];
      snprintf(labelBuf, sizeof(labelBuf), "Button GPIO %d type", g.gpio);
      sender->sendLabelFor(name, labelBuf);

      sender->send("<select");
      sender->sendNameAndId(name);
      sender->send(">");

      uint8_t selectedButtonType = 0;
      for (uint8_t i = 0; i < config.channelCount; i++) {
        if (config.channels[i].gpio == g.gpio) {
          selectedButtonType = config.channels[i].buttonType;
          break;
        }
      }

      const char *names[] = {
          "Monostable",
          "Bistable",
          "Motion sensor",
      };

      for (uint8_t i = 0; i < (sizeof(names) / sizeof(names[0])); i++) {
        sender->send("<option value=\"");
        sender->send(String(i).c_str());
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

bool ButtonParameter::handleResponse(const char *key, const char *value) {
  if (strncmp(key, "btnType", 7) != 0)
    return false;

  int gpio = atoi(key + 7);
  int btnType = atoi(value);

  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].gpio == gpio) {
      if (config.channels[i].type == CHANNEL_BUTTON || config.channels[i].type == CHANNEL_BUTTON_INVERTED) {
        if (btnType <= 3)
          config.channels[i].buttonType = btnType;
        else
          config.channels[i].buttonType = 0;

        saveChannels();
        Serial.printf("Button type GPIO %d -> %d\n", gpio, config.channels[i].buttonType);
      }

      return true;
    }
  }

  return true;
}

}  // namespace Html
}  // namespace Supla