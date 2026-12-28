// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "button_parameter.h"
#ifdef SUPLA_BUTTON_LOCKS
#include <supla-common/proto.h>
#endif
#include <supla/log_wrapper.h>

#include "../device/gpio_board_profiles.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#if defined(SUPLA_DISPLAY) || defined(SUPLA_ROLLERSHUTTER)
#define SUPLA_BUTTON_FUNCTIONS
#endif
#ifdef SUPLA_BUTTON
#include "../device/channel_manager.h"
#include <supla/storage/config_tags.h>

extern ChannelManager cm;
#endif
#include "web_message.h"
#include "../language/language.h"
#include "../network/flash_web.h"

namespace Supla {
namespace Html {

#ifdef SUPLA_DISPLAY
#ifdef SUPLA_OLED
static const char kPanelMinus[] PROGMEM = "OLED: " S_PANEL_MINUS;
static const char kPanelPlus[] PROGMEM = "OLED: " S_PANEL_PLUS;
static const char kPanelOk[] PROGMEM = "OLED: " S_PANEL_OK;
#else
static const char kPanelMinus[] PROGMEM = "TFT: " S_PANEL_MINUS;
static const char kPanelPlus[] PROGMEM = "TFT: " S_PANEL_PLUS;
static const char kPanelOk[] PROGMEM = "TFT: " S_PANEL_OK;
#endif
#endif

static void sendResistorLadderParameters(Supla::WebSender *sender);

#ifdef SUPLA_BUTTON_LOCKS
static ButtonLockForm buttonLocks;

void ButtonLockForm::begin() {
  failed = !selection.load();
  if (failed) WebMessage::error(PSTR(S_BUTTON_LOCK_READ_ERROR));
}

void ButtonLockForm::sendChoice(Supla::WebSender *sender, const char *name, uint8_t channel, const char *label) {
  if (failed || channel >= SUPLA_CHANNELMAXCOUNT) return;
  const bool selected = selection.contains(channel);
  auto choice = [&]() {
    sender->selectInput(name, name, [&]() {
      selectOptionP(sender, 0, PSTR(S_NO), !selected);
      selectOptionP(sender, 1, PSTR(S_YES), selected);
    });
  };
  if (label) sender->labeledField(name, label, choice, "form-field button-settings-field");
  else labeledFieldP(sender, name, PSTR(S_BUTTON_LOCK_INCLUDE), choice, "form-field button-settings-field");
}

void ButtonLockForm::update(uint8_t channel, const char *value) {
  if (!pending) {
    pending = true;
    failed = !selection.load();
  }
  if (channel >= SUPLA_CHANNELMAXCOUNT || (strcmp(value, "0") && strcmp(value, "1"))) failed = true;
  if (failed || selection.contains(channel) == (value[0] == '1')) return;
  selection.set(channel, value[0] == '1');
  changed = true;
}

bool ButtonLockForm::finish(bool valid) {
  const bool saveFailed = valid && pending && (failed || (changed && !selection.save()));
  if (saveFailed) WebMessage::error(PSTR(S_SAVE_FAILED));
  else if (valid && changed) WebMessage::requireRestart();
  pending = changed = failed = false;
  return valid && !saveFailed;
}
#endif

bool ButtonParameter::isAvailable() {
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const auto type = config.channels[i].type;
    if (type == CHANNEL_BUTTON || type == CHANNEL_BUTTON_RESISTOR_LADDER) {
      return true;
    }
  }
  return false;
}

void ButtonParameter::send(Supla::WebSender *sender) {
  bool anyButton = false;
  bool anyNormalButton = false;

  // Sprawdzamy, czy w konfiguracji są jakieś przyciski
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const auto type = config.channels[i].type;
    if (type == CHANNEL_BUTTON || type == CHANNEL_BUTTON_RESISTOR_LADDER) {
      anyButton = true;
      if (type != CHANNEL_BUTTON_RESISTOR_LADDER)
        anyNormalButton = true;
    }
  }

  if (!anyButton) {
    return;
  }
#ifdef SUPLA_BUTTON_LOCKS
  buttonLocks.begin();
#endif

  if (anyNormalButton) {
    auto box = sender->tag("div");
    box.attr("class", "box io-group-source").close();
    sender->tag("h3").body(flashText(sender, PSTR(S_BUTTON_PARAMETERS)));

    for (uint8_t group = 0; group <= MAX_CONTROL_GROUPS; ++group) for (size_t i = 0; i < gpioListSize; i++) {
      const auto g = getGpioInfo(i);

      // Szukamy typ kanału w konfiguracji dla tego GPIO
      const ChannelConfig *selected = nullptr;

      for (uint8_t j = 0; j < config.channelCount; j++) {
        auto &ch = config.channels[j];
        if (ch.gpio == g.gpio && ch.group == group) {
          selected = &ch;
          break;
        }
      }

      // Interesują nas tylko przyciski
      if (selected && selected->type == CHANNEL_BUTTON) {
        auto buttonSettings = sender->tag("div");
        buttonSettings.attr("class", "button-settings").attr("data-io-group", group);
        char anchor[24];
        snprintf(anchor, sizeof(anchor), "gpio-%d", g.gpio);
        buttonSettings.attr("id", anchor);
        buttonSettings.attr("style", "margin:0 -10px;padding:0 10px").close();

        char labelBuf[64];
        snprintf(labelBuf, sizeof(labelBuf), "GPIO %d", g.gpio);
        sender->tag("h5").body(labelBuf);

        const bool useConfigMode = (selected->buttonType & BUTTON_CONFIG_DISABLED) == 0;
        const uint8_t selectedButtonType = selected->buttonType & BUTTON_TYPE_MASK;
        char name[20];

        snprintf(name, sizeof(name), "btnLevel%d", g.gpio);
        labeledFieldP(sender,
            name, PSTR(S_ACTIVE_STATE),
            [&]() {
              sender->selectInput(name, name, [&]() {
                selectOptionP(sender, 0, PSTR(S_ACTIVE_LOW), !selected->isInverted());
                selectOptionP(sender, 1, PSTR(S_ACTIVE_HIGH), selected->isInverted());
              });
            },
            "form-field button-settings-field");

        snprintf(name, sizeof(name), "btnPullup%d", g.gpio);
        labeledFieldP(sender,
            name, PSTR(S_INTERNAL_PULLUP),
            [&]() {
              sender->selectInput(name, name, [&]() {
                selectOptionP(sender, 1, PSTR(S_ENABLED), selected->usesPullup());
                selectOptionP(sender, 0, PSTR(S_DISABLED), !selected->usesPullup());
              });
            },
            "form-field button-settings-field");

#ifdef SUPLA_BUTTON
        const auto selectedFunction = getButtonFunction(g.gpio);
#endif
#ifdef SUPLA_STAIRCASE_BUTTON
        const bool staircase = selectedFunction == BUTTON_FUNCTION_STAIRCASE;
#else
        constexpr bool staircase = false;
#endif
        snprintf(name, sizeof(name), "btnType%d", g.gpio);
        if (!staircase) labeledFieldP(sender,
            name, PSTR(S_TYPE),
            [&]() {
              sender->selectInput(name, name, [&]() {
                const char *names[] = {
                    PSTR(S_MONOSTABLE),
                    PSTR(S_BISTABLE),
                    PSTR(S_MOTION_SENSOR),
                };
                for (uint8_t k = 0; k < sizeof(names) / sizeof(names[0]); k++) {
                  selectOptionP(sender, k, names[k], k == selectedButtonType);
                }
              });
            },
            "form-field button-settings-field");

#ifdef SUPLA_BUTTON
#if defined(SUPLA_BUTTON_FUNCTIONS) || defined(SUPLA_STAIRCASE_BUTTON)
#ifdef SUPLA_BUTTON_FUNCTIONS
        constexpr bool showButtonFunctions = true;
#else
        const bool showButtonFunctions = group || staircase;
#endif
        if (showButtonFunctions) {
          snprintf(name, sizeof(name), "btnFunc%d", g.gpio);
          labeledFieldP(sender,
              name, PSTR(S_FUNCTION),
              [&]() {
                sender->selectInput(name, name, [&]() {
                  selectOptionP(sender, BUTTON_FUNCTION_LEGACY, PSTR(S_LIGHTING_GROUP_ACTIONS), selectedFunction == BUTTON_FUNCTION_LEGACY);
#ifdef SUPLA_STAIRCASE_BUTTON
                  if (group || staircase)
                    selectOptionP(sender, BUTTON_FUNCTION_STAIRCASE, PSTR(S_BUTTON_STAIRCASE), staircase);
#endif
#ifdef SUPLA_ROLLERSHUTTER
                  selectOptionP(sender, BUTTON_FUNCTION_ROLLER_UP, PSTR(S_BUTTON_ROLLER_UP), selectedFunction == BUTTON_FUNCTION_ROLLER_UP);
                  selectOptionP(sender, BUTTON_FUNCTION_ROLLER_DOWN, PSTR(S_BUTTON_ROLLER_DOWN), selectedFunction == BUTTON_FUNCTION_ROLLER_DOWN);
#endif
#ifdef SUPLA_DISPLAY
                  selectOptionP(sender, BUTTON_FUNCTION_PANEL_MINUS, kPanelMinus, selectedFunction == BUTTON_FUNCTION_PANEL_MINUS);
                  selectOptionP(sender, BUTTON_FUNCTION_PANEL_PLUS, kPanelPlus, selectedFunction == BUTTON_FUNCTION_PANEL_PLUS);
                  selectOptionP(sender, BUTTON_FUNCTION_PANEL_OK, kPanelOk, selectedFunction == BUTTON_FUNCTION_PANEL_OK);
#endif
                });
              },
              "form-field button-settings-field");
        }
#endif
#ifdef SUPLA_BUTTON_LOCKS
        if (group && selectedButtonType == 0 && selectedFunction == BUTTON_FUNCTION_LEGACY) {
          snprintf(name, sizeof(name), "btnLock%d", g.gpio);
          buttonLocks.sendChoice(sender, name, selected->suplaChannelNumber);
        }
#endif
        bool panelButton = false;
#ifdef SUPLA_DISPLAY
        panelButton = selectedFunction >= BUTTON_FUNCTION_PANEL_MINUS && selectedFunction <= BUTTON_FUNCTION_PANEL_OK;
#endif
        if (!panelButton && !staircase) {
          snprintf(name, sizeof(name), "btnConfig%d", g.gpio);
          labeledFieldP(sender,
              name, PSTR(S_CONFIG_MODE),
              [&]() {
                sender->selectInput(name, name, [&]() {
                  selectOptionP(sender, 1, PSTR(S_ENABLED), useConfigMode);
                  selectOptionP(sender, 0, PSTR(S_DISABLED), !useConfigMode);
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

#ifdef SUPLA_BUTTON_FUNCTIONS
  constexpr bool showButtonFunctions = true;
#endif

  auto box = sender->tag("div");
  box.attr("class", "box").close();
  sender->tag("h3").body(flashText(sender, PSTR(S_RESISTOR_LADDER_PARAMETERS)));

  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &ch = config.channels[i];
    if (ch.type != CHANNEL_BUTTON_RESISTOR_LADDER)
      continue;

    char name[24];
    char labelBuf[80];
    char gpioLabel[24];
    snprintf(name, sizeof(name), "gpio-%d", ch.gpio);
    sender->tag("span").attr("id", name).body("");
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
    SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_COUNT_FMT, gpioLabel);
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
      SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_VALUE_FMT, gpioLabel, button);
      sender->labeledField(
          name, labelBuf,
          [&]() {
            sender->numberInput(name, {Supla::fixed(0, 0), Supla::fixed(4095, 0), Supla::fixed(buttonConfig.targetValue, 0), Supla::fixed(1, 0)});
          },
          "form-field button-settings-field");
      snprintf(name, sizeof(name), "ladderTol%d_%u", ch.gpio, button);
      SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_TOLERANCE_FMT, gpioLabel, button);
      sender->labeledField(
          name, labelBuf,
          [&]() {
            sender->numberInput(name, {Supla::fixed(0, 0), Supla::fixed(4095, 0), Supla::fixed(buttonConfig.tolerance, 0), Supla::fixed(1, 0)});
          },
          "form-field button-settings-field");
      snprintf(name, sizeof(name), "ladderType%d_%u", ch.gpio, button);
      SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_TYPE_FMT, gpioLabel, button);
      sender->labeledField(
          name, labelBuf,
          [&]() {
            sender->selectInput(name, name, [&]() {
              const char *names[] = {PSTR(S_MONOSTABLE), PSTR(S_BISTABLE), PSTR(S_MOTION_SENSOR)};
              for (uint8_t type = 0; type < 3; ++type) selectOptionP(sender, type, names[type], type == buttonType);
            });
          },
          "form-field button-settings-field");
      snprintf(name, sizeof(name), "ladderGroup%d_%u", ch.gpio, button);
      SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_GROUP_FMT, gpioLabel, button);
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
#ifdef SUPLA_BUTTON_FUNCTIONS
      if (showButtonFunctions) {
        snprintf(name, sizeof(name), "ladderFunc%d_%u", ch.gpio, button);
        SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_FUNCTION_FMT, gpioLabel, button);
        sender->labeledField(
            name, labelBuf,
            [&]() {
              sender->selectInput(name, name, [&]() {
                const auto selectedFunction = static_cast<ButtonFunction>(buttonConfig.function);
                selectOptionP(sender, BUTTON_FUNCTION_LEGACY, PSTR(S_LIGHTING_GROUP_ACTIONS), selectedFunction == BUTTON_FUNCTION_LEGACY);
#ifdef SUPLA_ROLLERSHUTTER
                selectOptionP(sender, BUTTON_FUNCTION_ROLLER_UP, PSTR(S_BUTTON_ROLLER_UP), selectedFunction == BUTTON_FUNCTION_ROLLER_UP);
                selectOptionP(sender, BUTTON_FUNCTION_ROLLER_DOWN, PSTR(S_BUTTON_ROLLER_DOWN), selectedFunction == BUTTON_FUNCTION_ROLLER_DOWN);
#endif
#ifdef SUPLA_DISPLAY
                selectOptionP(sender, BUTTON_FUNCTION_PANEL_MINUS, kPanelMinus, selectedFunction == BUTTON_FUNCTION_PANEL_MINUS);
                selectOptionP(sender, BUTTON_FUNCTION_PANEL_PLUS, kPanelPlus, selectedFunction == BUTTON_FUNCTION_PANEL_PLUS);
                selectOptionP(sender, BUTTON_FUNCTION_PANEL_OK, kPanelOk, selectedFunction == BUTTON_FUNCTION_PANEL_OK);
#endif
              });
            },
            "form-field button-settings-field");
      }
#endif
      const auto selectedFunction = static_cast<ButtonFunction>(buttonConfig.function);
#ifdef SUPLA_BUTTON_LOCKS
      if (buttonGroup && buttonType == 0 && selectedFunction == BUTTON_FUNCTION_LEGACY) {
        snprintf(name, sizeof(name), "ladderLock%d_%u", ch.gpio, button);
        SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_LOCK_FMT, gpioLabel, button);
        buttonLocks.sendChoice(sender, name, ch.suplaChannelNumber + button - 1, labelBuf);
      }
#endif
      bool panelButton = false;
#ifdef SUPLA_DISPLAY
      panelButton = selectedFunction >= BUTTON_FUNCTION_PANEL_MINUS && selectedFunction <= BUTTON_FUNCTION_PANEL_OK;
#endif
      if (!panelButton) {
        snprintf(name, sizeof(name), "ladderConfig%d_%u", ch.gpio, button);
        SUPLA_WEB_SNPRINTF(labelBuf, sizeof(labelBuf), S_LADDER_BUTTON_CONFIG_FMT, gpioLabel, button);
        sender->labeledField(
            name, labelBuf,
            [&]() {
              sender->selectInput(name, name, [&]() {
                selectOptionP(sender, 1, PSTR(S_ENABLED), useConfigMode);
                selectOptionP(sender, 0, PSTR(S_DISABLED), !useConfigMode);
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
#ifdef SUPLA_BUTTON_LOCKS
  char extra;
  const bool gpioLock = sscanf(key, "btnLock%d%c", &gpio, &extra) == 1;
  if (gpioLock || sscanf(key, "ladderLock%d_%u%c", &gpio, &button, &extra) == 2) {
    for (uint8_t i = 0; i < config.channelCount; ++i) {
      const auto &channel = config.channels[i];
      if (channel.gpio != gpio) continue;
      if (gpioLock && channel.type == CHANNEL_BUTTON)
        buttonLocks.update(channel.suplaChannelNumber, value);
      else if (!gpioLock && channel.type == CHANNEL_BUTTON_RESISTOR_LADDER && button && button <= getLadderButtonCount(gpio))
        buttonLocks.update(channel.suplaChannelNumber + button - 1, value);
      else continue;
      break;
    }
    return true;
  }
#endif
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
      if (channel.gpio != gpio || channel.type != CHANNEL_BUTTON)
        continue;
      if ((isLevel && atoi(value) != 0) || (!isLevel && atoi(value) == 0))
        channel.flags |= isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP;
      else
        channel.flags &= ~(isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP);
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
        if (ladderField == LADDER_FUNCTION) {
          if (button == 0 || button > getLadderButtonCount(gpio)) return true;
          return setButtonFunctionByChannel(config.channels[i].suplaChannelNumber + button - 1, input);
        }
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
      auto &channel = config.channels[i];
      if (channel.gpio == gpio && channel.type == CHANNEL_BUTTON) {
#ifdef SUPLA_STAIRCASE_BUTTON
        const auto previous = getButtonFunction(gpio);
#endif
        const bool saved = setButtonFunctionByChannel(channel.suplaChannelNumber, function);
#ifdef SUPLA_STAIRCASE_BUTTON
        if (saved && previous != function && (previous == BUTTON_FUNCTION_STAIRCASE || function == BUTTON_FUNCTION_STAIRCASE))
          WebMessage::requireRestart();
#endif
        return saved;
      }
    }
    return true;
  }
  if (strncmp(key, "btnConfig", 9) == 0) {
    const int gpio = atoi(key + 9);
    const bool useConfigMode = atoi(value) != 0;
    for (uint8_t i = 0; i < config.channelCount; i++) {
      auto &channel = config.channels[i];
      if (channel.gpio == gpio && channel.type == CHANNEL_BUTTON) {
        if (useConfigMode)
          channel.buttonType &= ~BUTTON_CONFIG_DISABLED;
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
      if (config.channels[i].type == CHANNEL_BUTTON) {
        if (btnType >= 0 && btnType <= 2)
          config.channels[i].buttonType = (config.channels[i].buttonType & ~BUTTON_TYPE_MASK) | btnType;
        else
          config.channels[i].buttonType &= ~BUTTON_TYPE_MASK;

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
  return handleButtonParameterResponse(key, value);
}

void ButtonParameter::onProcessingEnd() {
#ifdef SUPLA_BUTTON_LOCKS
  buttonLocks.finish(true);
#endif
}

}  // namespace Html
}  // namespace Supla
