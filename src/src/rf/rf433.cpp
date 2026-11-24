// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef SUPLA_RF433
#include "rf433.h"
#include "rf_input.h"

#include "../device/channel_manager.h"
#include "../device/device_utils.h"
#include "../device/storage.h"
#include "../html/web_message.h"
#include "../language/language.h"
#include "../network/custom_html_element.h"
#include "../network/esp_web_server_auth.h"
#include "../network/flash_web.h"
#ifdef SUPLA_IO_EXPANDER
#include "../io_expander/io_expander.h"
#endif

#include <supla/control/action_trigger.h>
#include <supla/control/button.h>
#include <supla/events.h>
#include <supla/log_wrapper.h>
#include <supla/protocol/protocol_layer.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif
#include <new>

// Keep the optional decoder out of builds that omit RF.
#include "vendor/RCSwitch.inc"

namespace Rf433 {
namespace {

constexpr char kKey[] = "rf433";
constexpr char kRfPage[] = "/rf-buttons";

class RadioButton : public Supla::Control::Button {
 public:
  RadioButton(uint8_t group, uint8_t operation)
      : Button(Supla::Io::IoPin()), group(group), operation(operation) {
    dontUseOnLoadConfig();
  }
  void onInit() override {}
  void onTimer() override {}
  const uint8_t group;
  const uint8_t operation;
};

struct Pins {
  int8_t data = -1;
  int8_t rx = -1;
  int8_t tx = -1;
  bool invalid = false;
};

ButtonRecord buttons[kMaxButtons] = {};
RadioButton *bindings[kMaxButtons] = {};
Supla::Control::ActionTrigger *triggers[kMaxButtons] = {};
uint8_t buttonCount = 0;
bool active = false;
RCSwitch receiver;
Learning learning;
PressFilter<kMaxButtons + 2> presses;
Supla::EspWebServerAuth *web = nullptr;
#ifdef ARDUINO_ARCH_ESP8266
HardwareSerial *uart = nullptr;
SonoffFrame uartFrame;
#endif

bool isRadioFunction(ChannelType type) {
  return type == CHANNEL_RF433_DATA || type == CHANNEL_RF433_RX || type == CHANNEL_RF433_TX;
}

Pins radioPins(const ChannelConfig *channels, uint8_t count) {
  Pins pins;
  for (uint8_t i = 0; i < count; ++i) {
    const auto &channel = channels[i];
    int8_t *pin;
    switch (channel.type) {
      case CHANNEL_RF433_DATA: pin = &pins.data; break;
      case CHANNEL_RF433_RX: pin = &pins.rx; break;
      case CHANNEL_RF433_TX: pin = &pins.tx; break;
      default: continue;
    }
    if (*pin >= 0 || !validGpio(channel.type, channel.gpio)) pins.invalid = true;
    *pin = channel.gpio;
  }
  if ((pins.rx >= 0) != (pins.tx >= 0) || (pins.data >= 0 && pins.rx >= 0))
    pins.invalid = true;
  if (pins.rx >= 0) {
    for (uint8_t i = 0; i < count; ++i) {
      const auto type = channels[i].type;
      if (!isRadioFunction(type) && getFunctionByType(type).hardwareUart)
        pins.invalid = true;
    }
  }
  return pins;
}

bool validOperation(long operation) {
  return operation == BUTTON_FUNCTION_LEGACY
#ifdef SUPLA_ROLLERSHUTTER
         || operation == BUTTON_FUNCTION_ROLLER_UP || operation == BUTTON_FUNCTION_ROLLER_DOWN
#endif
      ;
}

bool persist(const ButtonRecord *list, uint8_t count) {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  if (count) {
    uint8_t blob[kMaxBlob];
    const size_t size = encodeButtons(blob, list, count);
    if (!cfg->setBlob(kKey, reinterpret_cast<const char *>(blob), size)) return false;
  } else if (!cfg->eraseKey(kKey)) {
    return false;
  }
  cfg->saveWithDelay(5000);
  return true;
}

uint8_t findActionChannel() {
  uint8_t number = findLowestFreeSuplaChannel(BASE_BUTTON);
  if (number == kNoChannel) number = findLowestFreeSuplaChannel(BASE_SENSOR_COMMON);
  if (number != kNoChannel) return number;
  for (uint16_t candidate = 0; candidate < SUPLA_CHANNELMAXCOUNT; ++candidate)
    if (isSuplaChannelRangeAvailable(candidate, 1)) return candidate;
  return kNoChannel;
}

Supla::Control::ActionTrigger *triggerFor(uint8_t number) {
  for (auto *trigger : triggers)
    if (trigger && trigger->getChannel()->getChannelNumber() == number) return trigger;
  return nullptr;
}

void initActionTriggers() {
  bool channelNumbersChanged = false;
  for (uint8_t i = 0; i < buttonCount; ++i) {
    auto &button = buttons[i];
    const uint8_t previous = button.channel;
    // Exclude this button's own reservation from the conflict check.
    button.channel = kNoChannel;
    button.channel = isSuplaChannelRangeAvailable(previous, 1) ? previous : findActionChannel();
    channelNumbersChanged |= button.channel != previous;
    if (button.channel == kNoChannel) {
      SUPLA_LOG_ERROR("RF433: no free SUPLA channel for '%s'", button.name);
      continue;
    }
    auto *trigger = new (std::nothrow) Supla::Control::ActionTrigger;
    if (!trigger || !trigger->getChannel()->setChannelNumber(button.channel)) {
      delete trigger;
      SUPLA_LOG_ERROR("RF433: failed to register Action Trigger channel %u",
                      unsigned(button.channel));
      continue;
    }
    trigger->activateAction(Supla::SEND_AT_SHORT_PRESS_x1);
    trigger->getChannel()->setInitialCaption(button.name);
    triggers[i] = trigger;
  }
  if (channelNumbersChanged && !persist(buttons, buttonCount))
    SUPLA_LOG_ERROR("RF433: failed to save Action Trigger channel numbers");
}

RadioButton *binding(const ButtonRecord &button) {
  for (auto *target : bindings)
    if (target && target->group == button.group && target->operation == button.operation)
      return target;
  return nullptr;
}

#ifndef SUPLA_BUTTON
void attachLocalTargets(ChannelManager &manager, RadioButton *button) {
  (void)manager;
  (void)button;
#ifdef SUPLA_RELAY
  for (const auto &entry : manager.relays) {
    const auto &relay = entry.second;
    if (relay.index == button->group && relay.ptr) relay.ptr->attach(button);
  }
#endif
#ifdef SUPLA_ROLLERSHUTTER
  if (button->operation == BUTTON_FUNCTION_ROLLER_UP || button->operation == BUTTON_FUNCTION_ROLLER_DOWN) {
    for (const auto &entry : manager.rollers) {
      const auto &roller = entry.second;
      if (roller.index == button->group && roller.ptr)
        attachRollerButton(roller.ptr, button, button->operation == BUTTON_FUNCTION_ROLLER_UP);
    }
  }
#endif
#ifdef SUPLA_RGBW
  Supla::Control::GroupButtonControlRgbw *lighting = nullptr;
  uint8_t index = 0;
  for (const auto &entry : manager.leds) {
    const auto &led = entry.second;
    if (led.index != button->group || !led.ptr) continue;
    if (!lighting) lighting = new Supla::Control::GroupButtonControlRgbw;
    for (uint8_t i = 0; i < led.pwmCount; ++i) {
      lighting->addToGroup(led.pwm[i]);
      lighting->setButtonControlType(index++, led.ctrlType);
    }
  }
  if (lighting) lighting->attach(button);
#endif
}
#endif

void receive(Code code, uint32_t now, uint16_t gap) {
  auto *button = acceptedButton(presses, learning, buttons, buttonCount, code, now, gap);
  if (!button) return;
  if (auto *trigger = triggerFor(button->channel))
    trigger->handleAction(Supla::ON_CLICK_1, Supla::SEND_AT_SHORT_PRESS_x1);
  if (auto *target = binding(*button)) {
    target->runAction(Supla::CONDITIONAL_ON_PRESS);
    target->runAction(Supla::ON_CLICK_1);
  }
}

bool decodeGpio(Code &code, uint16_t &gap) {
  if (!receiver.available()) return false;
  noInterrupts();
  const bool available = receiver.available();
  code.value = receiver.getReceivedValue();
  const unsigned int bits = receiver.getReceivedBitlength();
  const unsigned int protocol = receiver.getReceivedProtocol();
  const unsigned int pulse = receiver.getReceivedDelay();
  receiver.resetAvailable();
  interrupts();
  if (!available || bits == 0 || bits > 32 || protocol == 0 || protocol > numProto)
    return false;
  code.format = (protocol << 8) | bits;
  const auto &p = proto[protocol - 1];
  unsigned int periods = p.syncFactor.low + p.syncFactor.high;
  for (unsigned int bit = 0; bit < bits; ++bit) {
    const auto &wave = (code.value & (uint32_t(1) << bit)) ? p.one : p.zero;
    periods += wave.low + wave.high;
  }
  // rc-switch can report every other repetition of a frame.
  gap = (2 * periods * pulse + 14999) / 1000;
  if (gap < 65) gap = 65;
  return true;
}

void fieldKey(char (&key)[16], char field, Code code) {
  snprintf(key, sizeof(key), "rf%c%08lx%04x", field,
           static_cast<unsigned long>(code.value), unsigned(code.format));
}

const char *learningMessage() {
  switch (learning.state) {
    case Learning::First: return PSTR(S_RF_FIRST);
    case Learning::Second: return PSTR(S_RF_SECOND);
    case Learning::NoCode: return PSTR(S_RF_NO_CODE);
    case Learning::NoSecond: return PSTR(S_RF_NO_SECOND);
    case Learning::Different: return PSTR(S_RF_DIFFERENT);
    case Learning::Duplicate: return PSTR(S_RF_DUPLICATE);
    case Learning::Ready: return PSTR(S_RF_READY);
    default: return nullptr;
  }
}

void sendButton(Supla::WebSender *sender, const ButtonRecord &button, bool saved) {
  using namespace Supla;
  char key[16];
  auto box = sender->tag("div");
  box.attr("class", "box").close();
  fieldKey(key, 'n', button.code);
  labeledFieldP(sender, key, PSTR(S_RF_NAME), [&]() {
    sender->voidTag("input").attr("type", "text").attr("id", key).attr("name", key)
        .attr("value", button.name).attr("maxlength", kNameBytes);
  });
  fieldKey(key, 'g', button.code);
  labeledFieldP(sender, key, PSTR(S_RF_GROUP), [&]() {
    sender->numberInput(key, {fixed(0, 0), fixed(MAX_CONTROL_GROUPS, 0),
                              fixed(button.group, 0), fixed(1, 0)});
  });
#ifdef SUPLA_ROLLERSHUTTER
  fieldKey(key, 'o', button.code);
  labeledFieldP(sender, key, PSTR(S_RF_ACTION), [&]() {
    sender->selectInput(key, key, [&]() {
      selectOptionP(sender, BUTTON_FUNCTION_LEGACY, PSTR(S_LIGHTING_GROUP_ACTIONS),
                    button.operation == BUTTON_FUNCTION_LEGACY);
      selectOptionP(sender, BUTTON_FUNCTION_ROLLER_UP, PSTR(S_BUTTON_ROLLER_UP),
                    button.operation == BUTTON_FUNCTION_ROLLER_UP);
      selectOptionP(sender, BUTTON_FUNCTION_ROLLER_DOWN, PSTR(S_BUTTON_ROLLER_DOWN),
                    button.operation == BUTTON_FUNCTION_ROLLER_DOWN);
    });
  });
#endif
  if (saved) {
    fieldKey(key, 'd', button.code);
    labeledFieldP(sender, key, PSTR(S_RF_DELETE), [&]() {
      sender->voidTag("input").attr("type", "checkbox").attr("id", key)
          .attr("name", key).attr("value", "1");
    });
  }
}

class RfPage : public Supla::CustomHtmlElement {
 public:
  RfPage() : CustomHtmlElement(kRfPage, Supla::HTML_SECTION_BUTTON_AFTER) {}

  MenuGroup getMenuGroup() const override { return MenuGroup::Hardware; }

  void send(Supla::WebSender *sender) override {
    sender->tag("a").attr("href", getUrl()).attr("class", "wide-link")
        .body(Supla::flashText(sender, PSTR("RF 433 MHz")));
  }

  void sendCustom(Supla::WebSender *sender) override {
    using namespace Supla;
    auto panel = sender->tag("div");
    panel.attr("class", "box").close();
    sender->tag("h3").body(flashText(sender, PSTR(S_RF_BUTTONS)));
    if (const auto *message = active ? learningMessage() : PSTR(S_RF_GPIO_CONFIG))
      sender->tag("p").body(flashText(sender, message));
    if (learning.state == Learning::Duplicate) {
      const int index = findButton(learning.candidate, buttons, buttonCount);
      if (index >= 0) sender->tag("p").body(buttons[index].name);
    }
    if (buttonCount == kMaxButtons)
      sender->tag("p").body(flashText(sender, PSTR(S_RF_FULL)));
    if (active && learning.active()) {
      char script[300];
      snprintf_P(script, sizeof(script), PSTR(
          "<script>setInterval(()=>fetch('/rf-learning',{cache:'no-store'}).then(r=>r.ok?r.text():null)"
          ".then(s=>{if(s!==null&&s!=='%u')location.reload()}).catch(()=>{}),700)</script>"),
          unsigned(learning.state));
      sender->send(script);
    } else if (active) {
      auto form = sender->tag("form");
      form.attr("method", "POST").attr("action", getUrl()).close();
      sender->sendCsrfField();
      sender->tag("button").attr("type", "submit").attr("name", "rfLearn").attr("value", "1")
          .body(flashText(sender, PSTR(S_RF_ADD)));
    }
    panel.end();
    const bool ready = learning.state == Learning::Ready && buttonCount < kMaxButtons;
    if (active && !learning.active() && (ready || buttonCount > 0)) {
      auto form = sender->tag("form");
      form.attr("method", "POST").attr("action", getUrl()).close();
      sender->sendCsrfField();
      if (ready)
        sendButton(sender, ButtonRecord{learning.candidate, 0, BUTTON_FUNCTION_LEGACY, "", kNoChannel}, false);
      for (uint8_t i = 0; i < buttonCount; ++i) sendButton(sender, buttons[i], true);
      sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
    }
    sender->tag("a").attr("href", "/gpio").attr("class", "wide-link")
        .body(flashText(sender, PSTR(S_GPIO_FUNCTIONS)));
  }

  void onProcessingEnd() override {
    if (!active) return;
    auto *server = web->getServerPtr();
    if (!server->hasArg("csrf") || !web->isCsrfTokenValid(server->arg("csrf").c_str()))
      return;
    if (server->hasArg("rfLearn")) {
      learning.start(millis());
      return;
    }

    ButtonRecord next[kMaxButtons];
    uint8_t count = 0;
    bool changed = false;
    bool needsRestart = false;
    bool added = false;
    const bool ready = learning.state == Learning::Ready && buttonCount < kMaxButtons;
    for (uint8_t i = 0; i < buttonCount + ready; ++i) {
      const bool candidate = i == buttonCount;
      const ButtonRecord old = candidate
          ? ButtonRecord{learning.candidate, 0, BUTTON_FUNCTION_LEGACY, "", kNoChannel}
          : buttons[i];
      char key[16];
      fieldKey(key, 'd', old.code);
      if (!candidate && server->hasArg(key)) {
        changed = true;
        needsRestart = true;
        continue;
      }
      auto &button = next[count];
      button = old;
      fieldKey(key, 'n', old.code);
      if (server->hasArg(key)) {
        const auto name = server->arg(key);
        if (name.length() == 0 || name.length() > kNameBytes || strlen(name.c_str()) != name.length()) {
          WebMessage::error(PSTR(S_RF_INVALID_NAME));
          return;
        }
        memcpy(button.name, name.c_str(), name.length() + 1);
      } else if (candidate) {
        continue;
      }
      fieldKey(key, 'g', old.code);
      if (server->hasArg(key)) {
        const auto arg = server->arg(key);
        char *end;
        const long group = strtol(arg.c_str(), &end, 10);
        if (end == arg.c_str() || *end || group < 0 || group > MAX_CONTROL_GROUPS) return;
        button.group = group;
      }
      fieldKey(key, 'o', old.code);
      if (server->hasArg(key)) {
        const auto arg = server->arg(key);
        char *end;
        const long operation = strtol(arg.c_str(), &end, 10);
        if (end == arg.c_str() || *end || !validOperation(operation)) return;
        button.operation = operation;
      }
      const bool reassign = button.group != old.group || button.operation != old.operation;
      if (candidate) {
        button.channel = findActionChannel();
        if (button.channel == kNoChannel) {
          WebMessage::error(PSTR(S_ERR_NO_FREE_CHANNEL));
          return;
        }
      }
      changed |= candidate || reassign || strcmp(button.name, old.name) != 0;
      needsRestart |= candidate || (reassign && button.group && !binding(button));
      added |= candidate;
      ++count;
    }
    if (!changed) return;
    if (!persist(next, count)) {
      WebMessage::error(PSTR(S_RF_SAVE_ERROR));
      return;
    }
    memcpy(buttons, next, count * sizeof(ButtonRecord));
    buttonCount = count;
    for (uint8_t i = 0; i < buttonCount; ++i) {
      const auto &button = buttons[i];
      if (auto *trigger = triggerFor(button.channel)) {
        auto *channel = trigger->getChannel();
        const auto *caption = channel->getInitialCaption();
        if (!caption || strcmp(caption, button.name) != 0) {
          channel->setInitialCaption(button.name);
          for (auto *protocol = Supla::Protocol::ProtocolLayer::first();
               protocol; protocol = protocol->next()) {
            protocol->setInitialCaption(button.channel, button.name);
          }
        }
      }
    }
    if (added) learning.state = Learning::Idle;
    if (needsRestart) WebMessage::requireRestart();
    WebMessage::success(PSTR(S_DATA_SAVED));
  }
};

}  // namespace

void load() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  uint8_t blob[kMaxBlob];
  const int size = cfg->getBlobSize(kKey);
  if (size <= 0 || size > int(sizeof(blob)) ||
      !cfg->getBlob(kKey, reinterpret_cast<char *>(blob), size))
    return;
  buttonCount = decodeButtons(blob, size, buttons, MAX_CONTROL_GROUPS);
}

bool isChannelUsed(uint8_t number) {
  if (number == kNoChannel) return false;
  for (uint8_t i = 0; i < buttonCount; ++i)
    if (buttons[i].channel == number) return true;
  return false;
}

bool validGpio(ChannelType type, int gpio) {
  if (!isRadioFunction(type)) return true;
#ifdef ARDUINO_ARCH_ESP8266
  return type != CHANNEL_RF433_DATA ||
         (gpio >= 0 && gpio <= 15 && gpio != 1 && gpio != 3 && (gpio < 6 || gpio > 11));
#else
  return type == CHANNEL_RF433_DATA && gpio >= 0 && gpio < GPIO_NUM_MAX &&
         GPIO_IS_VALID_GPIO(gpio) && gpio != RX && gpio != TX;
#endif
}

bool validateConfiguration(const ChannelConfig *channels, uint8_t count) {
  if (!radioPins(channels, count).invalid) return true;
  WebMessage::error(PSTR(S_RF_GPIO_CONFIG));
  return false;
}

bool configured() {
  const auto pins = radioPins(config.channels, config.channelCount);
  return !pins.invalid && (pins.data >= 0 || pins.rx >= 0);
}

void startSerialConsole() {
#ifdef ARDUINO_ARCH_ESP8266
  const auto pins = radioPins(config.channels, config.channelCount);
  if (pins.invalid || pins.rx < 0) Serial.begin(115200);
#endif
}

void begin(ChannelManager &manager, Supla::EspWebServerAuth &server) {
  web = &server;
  static RfPage page;
  initActionTriggers();
  const auto pins = radioPins(config.channels, config.channelCount);
  if (pins.invalid) {
    SUPLA_LOG_WARNING("RF433: invalid GPIO assignment");
    return;
  }
  if (pins.data >= 0) {
    pinMode(pins.data, INPUT);
    receiver.enableReceive(digitalPinToInterrupt(pins.data));
    active = true;
  }
#ifdef ARDUINO_ARCH_ESP8266
  else if (pins.rx >= 0) {
    const int logLevel = supla_log_get_level();
    supla_log_set_level(-1);
    uart = DeviceUtils::requestHardwareSerial(
        CHANNEL_RF433_RX, pins.rx, pins.tx, 19200, SERIAL_8N1);
    active = uart != nullptr;
    if (!active) {
      Serial.begin(115200);
      supla_log_set_level(logLevel);
      SUPLA_LOG_WARNING("RF433: UART0 unavailable for RX GPIO%d, TX GPIO%d", pins.rx, pins.tx);
    }
#if defined(DEBUG_ESP_PORT) && !defined(NDEBUG)
    else {
      Serial.setDebugOutput(false);
    }
#endif
  }
#endif
  if (!active) return;
  uint8_t count = 0;
  for (uint8_t i = 0; i < buttonCount; ++i) {
    const auto &button = buttons[i];
    auto *trigger = triggers[i];
    if (!trigger || !button.group || !validOperation(button.operation) || binding(button)) continue;
    auto *target = new (std::nothrow) RadioButton(button.group, button.operation);
    if (!target) break;
    bindings[count++] = target;
#ifdef SUPLA_BUTTON
    manager.attachButtonToTargets(button.group, button.operation, target, trigger);
#else
    attachLocalTargets(manager, target);
#endif
#ifdef SUPLA_IO_EXPANDER
    Supla::IoExpander::attachButtonToTargets(button.group, button.operation, target, trigger);
#endif
    // The protocol stores the related channel plus one. Zero keeps the AT standalone.
    static_cast<Supla::AtChannel *>(trigger->getChannel())->setRelatedChannel(kNoChannel);
  }
  web->getServerPtr()->on("/rf-learning", HTTP_GET, []() {
    if (!web->checkAuth()) return;
    char state[4];
    snprintf(state, sizeof(state), "%u", unsigned(learning.state));
    web->getServerPtr()->send(200, "text/plain", state);
  });
}

void loop() {
  if (!active) return;
  const uint32_t now = millis();
  learning.tick(now);
  Code code;
#ifdef ARDUINO_ARCH_ESP8266
  if (uart) {
    for (uint8_t i = 0; i < 64 && uart->available(); ++i) {
      if (uartFrame.feed(uart->read(), now, code)) {
        const uint8_t ack[] = {0xAA, 0xA0, 0x55};
        uart->write(ack, sizeof(ack));
        receive(code, now, 120);
      }
    }
    return;
  }
#endif
  uint16_t gap;
  if (decodeGpio(code, gap)) receive(code, now, gap);
}

}  // namespace Rf433
#endif
