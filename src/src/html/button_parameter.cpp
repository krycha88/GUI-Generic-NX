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

  // Sprawdzamy, czy w konfiguracji są jakieś przyciski
  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].type == CHANNEL_BUTTON || config.channels[i].type == CHANNEL_BUTTON_INVERTED ||
        config.channels[i].type == CHANNEL_BUTTON_NOPULLUP || config.channels[i].type == CHANNEL_BUTTON_INVERTED_NOPULLUP) {
      anyButton = true;
      break;
    }
  }

  if (!anyButton)
    return;

  sender->sendStatic(PSTR("</div>"));
  sender->tag("div").attr("class", "box").finish();
  sender->tag("h3").body("Button Parameters");

  for (size_t i = 0; i < gpioListSize; i++) {
    const auto g = getGpioInfo(i);

    // Szukamy typ kanału w konfiguracji dla tego GPIO
    ChannelType selectedType = CHANNEL_NONE;
    uint8_t selectedButtonType = 0;

    for (uint8_t j = 0; j < config.channelCount; j++) {
      auto &ch = config.channels[j];
      if (ch.gpio == g.gpio) {
        selectedType = ch.type;
        selectedButtonType = ch.buttonType;
        break;
      }
    }

    // Interesują nas tylko przyciski
    if (selectedType == CHANNEL_BUTTON || selectedType == CHANNEL_BUTTON_INVERTED ||
        selectedType == CHANNEL_BUTTON_NOPULLUP || selectedType == CHANNEL_BUTTON_INVERTED_NOPULLUP) {
      char name[20];
      snprintf(name, sizeof(name), "btnType%d", g.gpio);

      char labelBuf[50];
      snprintf(labelBuf, sizeof(labelBuf), "Button GPIO %d type", g.gpio);
      sender->labeledField(name, labelBuf, [&]() {
        sender->selectInput(name, name, [&]() {
          const char *names[] = {
              "Monostable",
              "Bistable",
              "Motion sensor",
          };
          for (uint8_t k = 0; k < sizeof(names) / sizeof(names[0]); k++) {
            sender->selectOption(k, names[k], k == selectedButtonType);
          }
        });
      });

#if defined(SUPLA_BUTTON) && defined(SUPLA_OLED)
      snprintf(name, sizeof(name), "btnFunc%d", g.gpio);
      snprintf(labelBuf, sizeof(labelBuf), "Button GPIO %d function", g.gpio);
      sender->labeledField(name, labelBuf, [&]() {
        sender->selectInput(name, name, [&]() {
          const auto selectedFunction = getButtonFunction(g.gpio);
          sender->selectOption(BUTTON_FUNCTION_LEGACY, "Existing group actions", selectedFunction == BUTTON_FUNCTION_LEGACY);
          sender->selectOption(BUTTON_FUNCTION_PANEL_MINUS, "Panel: -", selectedFunction == BUTTON_FUNCTION_PANEL_MINUS);
          sender->selectOption(BUTTON_FUNCTION_PANEL_PLUS, "Panel: +", selectedFunction == BUTTON_FUNCTION_PANEL_PLUS);
          sender->selectOption(BUTTON_FUNCTION_PANEL_OK, "Panel: OK (hold 1s: menu)", selectedFunction == BUTTON_FUNCTION_PANEL_OK);
        });
      });
#endif

    }
  }
}

bool ButtonParameter::handleResponse(const char *key, const char *value) {
  if (strncmp(key, "btnFunc", 7) == 0) {
    const int gpio = atoi(key + 7);
    const int function = atoi(value);
    if (function < BUTTON_FUNCTION_LEGACY || function > BUTTON_FUNCTION_PANEL_OK)
      return true;
    for (uint8_t i = 0; i < config.channelCount; i++) {
      const auto &channel = config.channels[i];
      if (channel.gpio == gpio &&
          (channel.type == CHANNEL_BUTTON || channel.type == CHANNEL_BUTTON_INVERTED ||
           channel.type == CHANNEL_BUTTON_NOPULLUP || channel.type == CHANNEL_BUTTON_INVERTED_NOPULLUP)) {
        auto cfg = Supla::Storage::ConfigInstance();
        if (cfg) {
          char configKey[20];
          snprintf(configKey, sizeof(configKey), "btnFunc%d", gpio);
          cfg->setInt32(configKey, function);
          cfg->saveWithDelay(5000);
        }
        break;
      }
    }
    return true;
  }
  if (strncmp(key, "btnType", 7) != 0)
    return false;

  int gpio = atoi(key + 7);
  int btnType = atoi(value);

  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].gpio == gpio) {
      if (config.channels[i].type == CHANNEL_BUTTON || config.channels[i].type == CHANNEL_BUTTON_INVERTED ||
        config.channels[i].type == CHANNEL_BUTTON_NOPULLUP || config.channels[i].type == CHANNEL_BUTTON_INVERTED_NOPULLUP) {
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