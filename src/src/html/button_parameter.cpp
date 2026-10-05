#include "button_parameter.h"
#include <supla/log_wrapper.h>

#include "../device/gpio_board_profiles.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#ifdef SUPLA_BUTTON
#include "../device/channel_manager.h"
#include <supla/storage/config_tags.h>

extern ChannelManager cm;
#endif
#include "web_message.h"
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017)
#include "../io_expander/io_expander.h"
#endif

namespace Supla {
namespace Html {

static void sendResistorLadderParameters(Supla::WebSender *sender);

bool ButtonParameter::isAvailable() {
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const auto type = config.channels[i].type;
    if (type == CHANNEL_BUTTON || type == CHANNEL_BUTTON_INVERTED || type == CHANNEL_BUTTON_NOPULLUP || type == CHANNEL_BUTTON_INVERTED_NOPULLUP ||
        type == CHANNEL_BUTTON_RESISTOR_LADDER) {
      return true;
    }
  }
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017)
  return Supla::IoExpander::hasButtons();
#else
  return false;
#endif
}

void ButtonParameter::send(Supla::WebSender *sender) {
  bool anyButton = false;
  bool anyNormalButton = false;
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017)
  anyButton = Supla::IoExpander::hasButtons();
#endif

  // Sprawdzamy, czy w konfiguracji są jakieś przyciski
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const auto type = config.channels[i].type;
    if (type == CHANNEL_BUTTON || type == CHANNEL_BUTTON_INVERTED || type == CHANNEL_BUTTON_NOPULLUP || type == CHANNEL_BUTTON_INVERTED_NOPULLUP ||
        type == CHANNEL_BUTTON_RESISTOR_LADDER) {
      anyButton = true;
      if (type != CHANNEL_BUTTON_RESISTOR_LADDER)
        anyNormalButton = true;
    }
  }

  if (!anyButton) {
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017)
    auto box = sender->tag("div");
    box.attr("class", "box").close();
    sender->tag("h3").body("Button Parameters");
    sender->tag("p").body(
        "No buttons configured. Assign the Button function to a PCF8574 or "
        "MCP23017 pin on the I/O Expanders page first.");
    box.end();
#endif
    return;
  }

#if defined(SUPLA_OLED) || defined(SUPLA_ROLLERSHUTTER)
  constexpr bool showButtonFunctions = true;
#endif

  if (anyNormalButton) {
    auto box = sender->tag("div");
    box.attr("class", "box").close();
    sender->tag("h3").body("Button Parameters");

    for (size_t i = 0; i < gpioListSize; i++) {
      const auto g = getGpioInfo(i);

      // Szukamy typ kanału w konfiguracji dla tego GPIO
      ::ChannelType selectedType = CHANNEL_NONE;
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
      if (selectedType == CHANNEL_BUTTON || selectedType == CHANNEL_BUTTON_INVERTED || selectedType == CHANNEL_BUTTON_NOPULLUP ||
          selectedType == CHANNEL_BUTTON_INVERTED_NOPULLUP) {
        auto buttonSettings = sender->tag("div");
        buttonSettings.attr("class", "button-settings");
        buttonSettings.attr("style", "margin:0 -10px;padding:0 10px").close();

        char labelBuf[64];
        snprintf(labelBuf, sizeof(labelBuf), "GPIO %d", g.gpio);
        sender->tag("h4").body(labelBuf);

        const bool useConfigMode = (selectedButtonType & BUTTON_CONFIG_DISABLED) == 0;
        selectedButtonType &= BUTTON_TYPE_MASK;
        char name[20];

        snprintf(name, sizeof(name), "btnLevel%d", g.gpio);
        sender->labeledField(
            name, "Active state",
            [&]() {
              sender->selectInput(name, name, [&]() {
                sender->selectOption(0, "Active LOW", !channelIsInverted(selectedType));
                sender->selectOption(1, "Active HIGH", channelIsInverted(selectedType));
              });
            },
            "form-field button-settings-field");

        snprintf(name, sizeof(name), "btnPullup%d", g.gpio);
        sender->labeledField(
            name, "Internal pull-up",
            [&]() {
              sender->selectInput(name, name, [&]() {
                sender->selectOption(1, "Enabled", channelUsesPullup(selectedType));
                sender->selectOption(0, "Disabled", !channelUsesPullup(selectedType));
              });
            },
            "form-field button-settings-field");

        snprintf(name, sizeof(name), "btnType%d", g.gpio);

        sender->labeledField(
            name, "Type",
            [&]() {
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
            },
            "form-field button-settings-field");

#ifdef SUPLA_BUTTON
#if defined(SUPLA_OLED) || defined(SUPLA_ROLLERSHUTTER)
        if (showButtonFunctions) {
          snprintf(name, sizeof(name), "btnFunc%d", g.gpio);
          sender->labeledField(
              name, "Function",
              [&]() {
                sender->selectInput(name, name, [&]() {
                  const auto selectedFunction = getButtonFunction(g.gpio);
                  sender->selectOption(BUTTON_FUNCTION_LEGACY, "Lighting group actions", selectedFunction == BUTTON_FUNCTION_LEGACY);
#ifdef SUPLA_ROLLERSHUTTER
                  sender->selectOption(BUTTON_FUNCTION_ROLLER_UP, "Roller shutter: Up", selectedFunction == BUTTON_FUNCTION_ROLLER_UP);
                  sender->selectOption(BUTTON_FUNCTION_ROLLER_DOWN, "Roller shutter: Down", selectedFunction == BUTTON_FUNCTION_ROLLER_DOWN);
#endif
#ifdef SUPLA_OLED
                  sender->selectOption(BUTTON_FUNCTION_PANEL_MINUS, "OLED: Minus", selectedFunction == BUTTON_FUNCTION_PANEL_MINUS);
                  sender->selectOption(BUTTON_FUNCTION_PANEL_PLUS, "OLED: Plus", selectedFunction == BUTTON_FUNCTION_PANEL_PLUS);
                  sender->selectOption(BUTTON_FUNCTION_PANEL_OK, "OLED: Menu / OK (hold 1s: menu)", selectedFunction == BUTTON_FUNCTION_PANEL_OK);
#endif
                });
              },
              "form-field button-settings-field");
        }
#endif
        const auto selectedFunction = getButtonFunction(g.gpio);
        bool panelButton = false;
#ifdef SUPLA_OLED
        panelButton = selectedFunction >= BUTTON_FUNCTION_PANEL_MINUS && selectedFunction <= BUTTON_FUNCTION_PANEL_OK;
#endif
        if (!panelButton) {
          snprintf(name, sizeof(name), "btnConfig%d", g.gpio);
          sender->labeledField(
              name, "Config mode",
              [&]() {
                sender->selectInput(name, name, [&]() {
                  sender->selectOption(1, "Enabled", useConfigMode);
                  sender->selectOption(0, "Disabled", !useConfigMode);
                });
              },
              "form-field button-settings-field");
        }
#endif
        buttonSettings.end();
      }
    }

    box.end();
  }

#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017)
  Supla::IoExpander::sendButtonParameters(sender);
#endif

  sendResistorLadderParameters(sender);
}

static void sendResistorLadderParameters(Supla::WebSender *sender) {
  bool anyResistorLadder = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    if (config.channels[i].type == CHANNEL_BUTTON_RESISTOR_LADDER) {
      anyResistorLadder = true;
      break;
    }
  }

  if (!anyResistorLadder)
    return;

#if defined(SUPLA_OLED) || defined(SUPLA_ROLLERSHUTTER)
  constexpr bool showButtonFunctions = true;
#endif

  auto box = sender->tag("div");
  box.attr("class", "box").close();
  sender->tag("h3").body("Resistor Ladder Parameters");

  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &ch = config.channels[i];
    if (ch.type != CHANNEL_BUTTON_RESISTOR_LADDER)
      continue;

    char name[24];
    char labelBuf[80];
    char gpioLabel[24];
    snprintf(gpioLabel, sizeof(gpioLabel), "%d", ch.gpio);
    for (size_t gpioIndex = 0; gpioIndex < gpioListSize; ++gpioIndex) {
      const auto gpioInfo = getGpioInfo(gpioIndex);
      if (gpioInfo.gpio == ch.gpio) {
        strncpy_P(gpioLabel, gpioInfo.label, sizeof(gpioLabel));
        gpioLabel[sizeof(gpioLabel) - 1] = '\0';
        break;
      }
    }
    snprintf(name, sizeof(name), "ladderCount%d", ch.gpio);
    snprintf(labelBuf, sizeof(labelBuf), "Resistor ladder %s button count", gpioLabel);
    sender->labeledField(name, labelBuf, [&]() {
      sender->numberInput(
          name, {Supla::fixed(1, 0), Supla::fixed(MAX_LADDER_BUTTONS, 0), Supla::fixed(getLadderButtonCount(ch.gpio), 0), Supla::fixed(1, 0)});
    });

    bool firstLadderButton = true;
    for (uint8_t button = 1; button <= getLadderButtonCount(ch.gpio); ++button) {
      auto buttonSettings = sender->tag("div");
      buttonSettings.attr("class", "button-settings");
      buttonSettings.attr("style", firstLadderButton ? "margin:0 -10px;padding:0 10px" : "border-top:1px solid #00d150;margin:0 -10px;padding:0 10px")
          .close();
      const auto buttonConfig = getLadderButtonConfig(ch.gpio, button);
      const bool useConfigMode = (buttonConfig.type & BUTTON_CONFIG_DISABLED) == 0;
      const uint8_t buttonType = buttonConfig.type & BUTTON_TYPE_MASK;
      const uint8_t buttonGroup = buttonConfig.group >= 1 && buttonConfig.group <= MAX_CONTROL_GROUPS ? buttonConfig.group : ch.group;
      snprintf(name, sizeof(name), "ladderValue%d_%u", ch.gpio, button);
      snprintf(labelBuf, sizeof(labelBuf), "%s button %u value", gpioLabel, button);
      sender->labeledField(
          name, labelBuf,
          [&]() {
            sender->numberInput(name, {Supla::fixed(0, 0), Supla::fixed(4095, 0), Supla::fixed(buttonConfig.targetValue, 0), Supla::fixed(1, 0)});
          },
          "form-field button-settings-field");
      snprintf(name, sizeof(name), "ladderTol%d_%u", ch.gpio, button);
      snprintf(labelBuf, sizeof(labelBuf), "%s button %u tolerance", gpioLabel, button);
      sender->labeledField(
          name, labelBuf,
          [&]() {
            sender->numberInput(name, {Supla::fixed(0, 0), Supla::fixed(4095, 0), Supla::fixed(buttonConfig.tolerance, 0), Supla::fixed(1, 0)});
          },
          "form-field button-settings-field");
      snprintf(name, sizeof(name), "ladderType%d_%u", ch.gpio, button);
      snprintf(labelBuf, sizeof(labelBuf), "%s button %u type", gpioLabel, button);
      sender->labeledField(
          name, labelBuf,
          [&]() {
            sender->selectInput(name, name, [&]() {
              const char *names[] = {"Monostable", "Bistable", "Motion sensor"};
              for (uint8_t type = 0; type < 3; ++type) sender->selectOption(type, names[type], type == buttonType);
            });
          },
          "form-field button-settings-field");
      snprintf(name, sizeof(name), "ladderGroup%d_%u", ch.gpio, button);
      snprintf(labelBuf, sizeof(labelBuf), "%s button %u control group", gpioLabel, button);
      sender->labeledField(
          name, labelBuf,
          [&]() {
            sender->selectInput(name, name, [&]() {
              for (uint8_t group = 1; group <= MAX_CONTROL_GROUPS; ++group) {
                char groupName[4];
                snprintf(groupName, sizeof(groupName), "%u", group);
                sender->selectOption(group, groupName, group == buttonGroup);
              }
            });
          },
          "form-field button-settings-field");
#ifdef SUPLA_BUTTON
#if defined(SUPLA_OLED) || defined(SUPLA_ROLLERSHUTTER)
      if (showButtonFunctions) {
        snprintf(name, sizeof(name), "ladderFunc%d_%u", ch.gpio, button);
        snprintf(labelBuf, sizeof(labelBuf), "%s button %u function", gpioLabel, button);
        sender->labeledField(
            name, labelBuf,
            [&]() {
              sender->selectInput(name, name, [&]() {
                const auto selectedFunction = static_cast<ButtonFunction>(buttonConfig.function);
                sender->selectOption(BUTTON_FUNCTION_LEGACY, "Lighting group actions", selectedFunction == BUTTON_FUNCTION_LEGACY);
#ifdef SUPLA_ROLLERSHUTTER
                sender->selectOption(BUTTON_FUNCTION_ROLLER_UP, "Roller shutter: Up", selectedFunction == BUTTON_FUNCTION_ROLLER_UP);
                sender->selectOption(BUTTON_FUNCTION_ROLLER_DOWN, "Roller shutter: Down", selectedFunction == BUTTON_FUNCTION_ROLLER_DOWN);
#endif
#ifdef SUPLA_OLED
                sender->selectOption(BUTTON_FUNCTION_PANEL_MINUS, "OLED: Minus", selectedFunction == BUTTON_FUNCTION_PANEL_MINUS);
                sender->selectOption(BUTTON_FUNCTION_PANEL_PLUS, "OLED: Plus", selectedFunction == BUTTON_FUNCTION_PANEL_PLUS);
                sender->selectOption(BUTTON_FUNCTION_PANEL_OK, "OLED: Menu / OK (hold 1s: menu)", selectedFunction == BUTTON_FUNCTION_PANEL_OK);
#endif
              });
            },
            "form-field button-settings-field");
      }
#endif
      const auto selectedFunction = static_cast<ButtonFunction>(buttonConfig.function);
      bool panelButton = false;
#ifdef SUPLA_OLED
      panelButton = selectedFunction >= BUTTON_FUNCTION_PANEL_MINUS && selectedFunction <= BUTTON_FUNCTION_PANEL_OK;
#endif
      if (!panelButton) {
        snprintf(name, sizeof(name), "ladderConfig%d_%u", ch.gpio, button);
        snprintf(labelBuf, sizeof(labelBuf), "%s button %u configuration mode access", gpioLabel, button);
        sender->labeledField(
            name, labelBuf,
            [&]() {
              sender->selectInput(name, name, [&]() {
                sender->selectOption(1, "Enabled", useConfigMode);
                sender->selectOption(0, "Disabled", !useConfigMode);
              });
            },
            "form-field button-settings-field");
      }
#endif
      buttonSettings.end();
      firstLadderButton = false;
    }
  }
  box.end();
}

static bool handleButtonParameterResponse(const char *key, const char *value) {
  int gpio = 0;
  unsigned int button = 0;
  enum LadderField
  {
    LADDER_NONE,
    LADDER_COUNT,
    LADDER_VALUE,
    LADDER_TOLERANCE,
    LADDER_TYPE,
    LADDER_GROUP,
    LADDER_FUNCTION,
    LADDER_CONFIG
  } ladderField = LADDER_NONE;
  int minValue = 0;
  int maxValue = 0;
  if (strncmp(key, "btnLevel", 8) == 0 || strncmp(key, "btnPullup", 9) == 0) {
    const bool isLevel = key[3] == 'L';
    gpio = atoi(key + (isLevel ? 8 : 9));
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      auto &channel = config.channels[i];
      if (channel.gpio != gpio || channelBase(channel.type) != CHANNEL_BUTTON)
        continue;
      uint8_t flags = static_cast<uint8_t>(channel.type) & ~CHANNEL_TYPE_MASK;
      if ((isLevel && atoi(value) != 0) || (!isLevel && atoi(value) == 0))
        flags |= isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP;
      else
        flags &= ~(isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP);
      channel.type = makeChannelType(CHANNEL_BUTTON, flags);
      saveChannels();
      return true;
    }
    return true;
  }
  if (sscanf(key, "ladderCount%d", &gpio) == 1) {
    ladderField = LADDER_COUNT;
    minValue = 1;
    maxValue = MAX_LADDER_BUTTONS;
  }
  else if (sscanf(key, "ladderValue%d_%u", &gpio, &button) == 2) {
    ladderField = LADDER_VALUE;
    minValue = 0;
    maxValue = 4095;
  }
  else if (sscanf(key, "ladderTol%d_%u", &gpio, &button) == 2) {
    ladderField = LADDER_TOLERANCE;
    minValue = 0;
    maxValue = 4095;
  }
  else if (sscanf(key, "ladderType%d_%u", &gpio, &button) == 2) {
    ladderField = LADDER_TYPE;
    minValue = 0;
    maxValue = 2;
  }
  else if (sscanf(key, "ladderGroup%d_%u", &gpio, &button) == 2) {
    ladderField = LADDER_GROUP;
    minValue = 1;
    maxValue = MAX_CONTROL_GROUPS;
  }
  else if (sscanf(key, "ladderFunc%d_%u", &gpio, &button) == 2) {
    ladderField = LADDER_FUNCTION;
    minValue = BUTTON_FUNCTION_LEGACY;
    maxValue = BUTTON_FUNCTION_PANEL_OK;
  }
  else if (sscanf(key, "ladderConfig%d_%u", &gpio, &button) == 2) {
    ladderField = LADDER_CONFIG;
    minValue = 0;
    maxValue = 1;
  }
  if (ladderField != LADDER_NONE) {
    if (button > MAX_LADDER_BUTTONS)
      return true;
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      if (config.channels[i].gpio == gpio && config.channels[i].type == CHANNEL_BUTTON_RESISTOR_LADDER) {
        int input = atoi(value);
        if (input < minValue)
          input = minValue;
        if (input > maxValue)
          input = maxValue;
        if (ladderField == LADDER_FUNCTION && !isButtonFunctionValid(input))
          return true;
        if (ladderField == LADDER_COUNT)
          setLadderButtonCount(gpio, input);
        else {
          auto buttonConfig = getLadderButtonConfig(gpio, button);
          if (ladderField == LADDER_VALUE)
            buttonConfig.targetValue = input;
          if (ladderField == LADDER_TOLERANCE)
            buttonConfig.tolerance = input;
          if (ladderField == LADDER_TYPE)
            buttonConfig.type = (buttonConfig.type & BUTTON_CONFIG_DISABLED) | input;
          if (ladderField == LADDER_GROUP)
            buttonConfig.group = input;
          if (ladderField == LADDER_FUNCTION)
            buttonConfig.function = input;
          if (ladderField == LADDER_CONFIG) {
            if (input)
              buttonConfig.type &= BUTTON_TYPE_MASK;
            else
              buttonConfig.type |= BUTTON_CONFIG_DISABLED;
          }
          setLadderButtonConfig(gpio, button, buttonConfig);
        }
        return true;
      }
    }
    return true;
  }
  if (strncmp(key, "btnFunc", 7) == 0) {
    const int gpio = atoi(key + 7);
    const int function = atoi(value);
    if (!isButtonFunctionValid(function))
      return true;
    for (uint8_t i = 0; i < config.channelCount; i++) {
      const auto &channel = config.channels[i];
      if (channel.gpio == gpio && (channel.type == CHANNEL_BUTTON || channel.type == CHANNEL_BUTTON_INVERTED ||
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
  if (strncmp(key, "btnConfig", 9) == 0) {
    const int gpio = atoi(key + 9);
    const bool useConfigMode = atoi(value) != 0;
    for (uint8_t i = 0; i < config.channelCount; i++) {
      auto &channel = config.channels[i];
      if (channel.gpio == gpio && (channel.type == CHANNEL_BUTTON || channel.type == CHANNEL_BUTTON_INVERTED ||
                                   channel.type == CHANNEL_BUTTON_NOPULLUP || channel.type == CHANNEL_BUTTON_INVERTED_NOPULLUP)) {
        if (useConfigMode)
          channel.buttonType &= BUTTON_TYPE_MASK;
        else
          channel.buttonType |= BUTTON_CONFIG_DISABLED;
        saveChannels();
        break;
      }
    }
    return true;
  }
  if (strncmp(key, "btnType", 7) != 0)
    return false;

  gpio = atoi(key + 7);
  int btnType = atoi(value);

  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].gpio == gpio) {
      if (config.channels[i].type == CHANNEL_BUTTON || config.channels[i].type == CHANNEL_BUTTON_INVERTED ||
          config.channels[i].type == CHANNEL_BUTTON_NOPULLUP || config.channels[i].type == CHANNEL_BUTTON_INVERTED_NOPULLUP) {
        if (btnType >= 0 && btnType <= 2)
          config.channels[i].buttonType = (config.channels[i].buttonType & BUTTON_CONFIG_DISABLED) | btnType;
        else
          config.channels[i].buttonType &= BUTTON_CONFIG_DISABLED;

        saveChannels();
#ifdef SUPLA_BUTTON
        auto *btn = cm.getButtonByChannelNumber(config.channels[i].suplaChannelNumber);
        auto *cfg = Supla::Storage::ConfigInstance();
        if (btn && cfg) {
          char configKey[SUPLA_CONFIG_MAX_KEY_SIZE] = {};
          Supla::Config::generateKey(configKey, btn->getButtonNumber(), Supla::ConfigTag::BtnTypeTag);
          const uint8_t buttonType = config.channels[i].buttonType & BUTTON_TYPE_MASK;
          int32_t storedType = 0;
          if (!cfg->getInt32(configKey, &storedType) || storedType != buttonType) {
            cfg->setInt32(configKey, buttonType);
            cfg->saveWithDelay(500);
          }
        }
#endif
        SUPLA_LOG_DEBUG("Button type GPIO %d -> %d", gpio, config.channels[i].buttonType);
      }

      return true;
    }
  }

  return true;
}

bool ButtonParameter::handleResponse(const char *key, const char *value) {
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017)
  if (Supla::IoExpander::handleButtonParameter(key, value)) return true;
#endif
  return handleButtonParameterResponse(key, value);
}

void ButtonParameter::onProcessingEnd() {
#if defined(SUPLA_PCF8574) || defined(SUPLA_MCP23017)
  if (!Supla::IoExpander::saveButtonParameters())
    WebMessage::error("Could not save expander button parameters");
#endif
}

}  // namespace Html
}  // namespace Supla
