
#include "template_board.h"

#include "../device/device_config.h"
#include "../device/gpio_board_profiles.h"
#include "../device/storage.h"

#include <Arduino.h>
#include <ArduinoJson.h>

namespace Supla {
namespace Html {
TemplateParameter::TemplateParameter() : Supla::HtmlElement(HTML_SECTION_FORM) {
}

int TemplateParameter::getOrCreateTemplateGroup(int groupKey) {
  for (uint8_t i = 0; i < tplGroupCount; i++) {
    if (tplGroups[i].gpioJSON == groupKey) {
      return tplGroups[i].group;
    }
  }

  int newGroup = tplGroupCount + 1;
  tplGroups[tplGroupCount++] = {groupKey, newGroup};
  return newGroup;
}

uint8_t TemplateParameter::getGPIO(uint8_t gpio) {
#ifdef ARDUINO_ARCH_ESP8266
  if (gpio == 6 || gpio == 7)
    gpio = gpio + 3;
  else if (gpio >= 8)
    gpio = gpio + 4;
#elif ARDUINO_ARCH_ESP32
  if (gpio == 6 || gpio == 7)
    gpio = gpio + 3;
  else if (gpio >= 8 && gpio <= 23)
    gpio = gpio + 4;
  else if (gpio == 24)
    gpio = 6;
  else if (gpio == 25)
    gpio = 7;
  else if (gpio == 26)
    gpio = 8;
  else if (gpio == 27)
    gpio = 11;
  else if (gpio >= 28)
    gpio = gpio + 4;
#endif

  return gpio;
}

GpioFunction *TemplateParameter::mapTemplateToFunction(int id) {
  switch (id) {
    case NewRelay1:
    case NewRelay2:
    case NewRelay3:
    case NewRelay4:
    case NewRelay5:
    case NewRelay6:
    case NewRelay7:
    case NewRelay8:
    case NewRelay1i:
    case NewRelay2i:
    case NewRelay3i:
    case NewRelay4i:
    case NewRelay5i:
    case NewRelay6i:
    case NewRelay7i:
    case NewRelay8i:
      return getFunctionByType(CHANNEL_RELAY);

    case NewButton1:
    case NewButton2:
    case NewButton3:
    case NewButton4:
    case NewSwitch1:
    case NewSwitch2:
    case NewSwitch3:
    case NewSwitch4:
    case NewSwitch5:
    case NewSwitch6:
    case NewSwitch7:
    case NewSwitch8:
      return getFunctionByType(CHANNEL_BUTTON);

    case NewButton1n:
    case NewButton2n:
    case NewButton3n:
    case NewButton4n:
    case NewSwitch1n:
    case NewSwitch2n:
    case NewSwitch3n:
    case NewSwitch4n:
    case NewSwitch5n:
    case NewSwitch6n:
    case NewSwitch7n:
      return getFunctionByType(CHANNEL_BUTTON_INVERTED);

    case NewLed1:
    case NewLed2:
    case NewLed3:
    case NewLed4:
    case NewLedLink:
      return getFunctionByType(CHANNEL_LED);

    case NewLed1i:
    case NewLed2i:
    case NewLed3i:
    case NewLed4i:
    case NewLedLinki:
      return getFunctionByType(CHANNEL_LED_INVERTED);

    case NewDS18x20:
      return getFunctionByType(CHANNEL_DS18X20);

    case NewSI7021:
      return getFunctionByType(CHANNEL_DHT22);

    case NewI2CSCL:
    case NewI2CSCL2:
      return getFunctionByType(CHANNEL_I2C_SCL);

    case NewI2CSDA:
    case NewI2CSDA2:
      return getFunctionByType(CHANNEL_I2C_SDA);
  }

  return nullptr;
}

void TemplateParameter::applyTemplateToChannels(String board) {
  DynamicJsonDocument doc(1024);
  auto error = deserializeJson(doc, board);

  if (error) {
    Serial.print("[TPL] JSON parse error: ");
    Serial.println(error.f_str());
    return;
  }

  JsonArray GPIO = doc["GPIO"];
  if (GPIO.isNull() || GPIO.size() == 0) {
    Serial.println("[TPL] JSON GPIO array missing or empty");
    return;
  }

  // ---------------- DETECT OLD TEMPLATE ----------------
  bool oldVersion = false;

#ifdef ARDUINO_ARCH_ESP8266
  // Stare ESP8266 templates Tasmoty mają zawsze 13 elementów
  if (GPIO.size() == 13) {
    oldVersion = true;
    Serial.println("[TPL] OLD VERSION detected");
  }
#endif

  // ---------------- RESET ----------------
  config.channelCount = 0;
  tplGroupCount = 0;

  // ---------------- LOOP ----------------
  for (size_t i = 0; i < GPIO.size(); i++) {
    int gpioJSON = GPIO[i].as<int>();
    int gpio = getGPIO(i);  // mapowanie indeksu GPIO

    // -------- CONVERT OLD → NEW --------
#ifdef ARDUINO_ARCH_ESP8266
    if (oldVersion) {
      gpioJSON = convertOldToNew(gpioJSON);  // <<< KLUCZOWE
    }
#endif

    // -------- MAP ONLY NEW VALUES --------
    GpioFunction *func = mapTemplateToFunction(gpioJSON);
    if (!func) {
      Serial.printf("[TPL] Unmapped GPIO JSON=%d (raw slot=%d)\n", gpioJSON, i);
      continue;
    }

    if (config.channelCount >= MAX_CHANNELS)
      break;

    // ---------------- GROUP ----------------
    int group = 1;
    if (func->grouped) {
      group = getOrCreateTemplateGroup(gpioJSON);
    }

    // ---------------- CREATE CHANNEL ----------------
    config.channels[config.channelCount].gpio = gpio;
    config.channels[config.channelCount].type = func->type;
    config.channels[config.channelCount].functionId = func->functionId;
    config.channels[config.channelCount].group = group;
    config.channels[config.channelCount].buttonType = 0;

    // ---------------- SUPLA CHANNEL ----------------
    if (func->grouped) {
      config.channels[config.channelCount].suplaChannelNumber = assignGroupedSuplaChannel(group, func->base);
    }
    else {
      config.channels[config.channelCount].suplaChannelNumber = findLowestFreeSuplaChannel(func->base);
    }

    Serial.printf("[TPL] GPIO=%d JSON=%d TYPE=%d GROUP=%d SUPLA=%d\n", gpio, gpioJSON, func->type, group, config.channels[config.channelCount].suplaChannelNumber);

    config.channelCount++;
  }

  saveChannels();

  Serial.printf("[TPL] DONE, channels=%d groups=%d\n", config.channelCount, tplGroupCount);
}

int TemplateParameter::convertOldToNew(int oldId) {
  switch (oldId) {
    // ========== NONE ==========
    case None:
      return NewNone;

    // ========== BUTTON ==========
    case Button1:  // 17
      return NewButton1;
    case Button2:  // 18
      return NewButton2;
    case Button3:  // 19
      return NewButton3;
    case Button4:  // 20
      return NewButton4;

    // ========== BUTTON INVERTED ==========
    case Button1n:  // 90
      return NewButton1n;
    case Button2n:
      return NewButton2n;
    case Button3n:
      return NewButton3n;
    case Button4n:
      return NewButton4n;

    // ========== SWITCH ==========
    case Switch1:  // 9
      return NewSwitch1;
    case Switch2:  // 10
      return NewSwitch2;
    case Switch3:  // 11
      return NewSwitch3;
    case Switch4:  // 12
      return NewSwitch4;
    case Switch5:
      return NewSwitch5;
    case Switch6:
      return NewSwitch6;
    case Switch7:
      return NewSwitch7;
    case Switch8:
      return NewSwitch8;

    // ========== SWITCH INVERTED ==========
    case Switch1n:  // 82
      return NewSwitch1n;
    case Switch2n:
      return NewSwitch2n;
    case Switch3n:
      return NewSwitch3n;
    case Switch4n:
      return NewSwitch4n;
    case Switch5n:
      return NewSwitch5n;
    case Switch6n:
      return NewSwitch6n;
    case Switch7n:
      return NewSwitch7n;

    // ========== RELAYS ==========
    case Relay1:  // 21
      return NewRelay1;
    case Relay2:
      return NewRelay2;
    case Relay3:
      return NewRelay3;
    case Relay4:
      return NewRelay4;

    // ========== RELAYS INVERTED ==========
    case Relay1i:  // 29
      return NewRelay1i;
    case Relay2i:
      return NewRelay2i;
    case Relay3i:
      return NewRelay3i;
    case Relay4i:
      return NewRelay4i;

    // ========== LED ==========
    case Led1:  // 52
      return NewLed1;
    case Led2:
      return NewLed2;
    case Led3:
      return NewLed3;
    case Led4:
      return NewLed4;

    // ========== LED INVERTED ==========
    case Led1i:  // 56
      return NewLed1i;
    case Led2i:
      return NewLed2i;
    case Led3i:
      return NewLed3i;
    case Led4i:
      return NewLed4i;

    // ========== SPECIAL LED ==========
    case LedLink:  // 157
      return NewLedLink;
    case LedLinki:  // 158
      return NewLedLinki;

    // ========== I2C ==========
    case I2CSCL:  // 5
      return NewI2CSCL;
    case I2CSDA:  // 6
      return NewI2CSDA;

    // ========== SENSORS ==========
    case DS18x20:  // 4
      return NewDS18x20;
    case SI7021:  // 3
      return NewSI7021;

    // ========== ENERGY METERS ==========
    case HLWBLSELi:  // 131
      return NewHLWBLSELi;
    case HLWBLCF1:  // 132
      return NewHLWBLCF1;
    case HLW8012CF:
      return NewHLW8012CF;
    case BL0937CF:
      return NewBL0937CF;

    // ========== UART ENERGY ==========
    case CSE7766Tx:  // 145
      return NewCSE7766Tx;
    case CSE7766Rx:  // 146
      return NewCSE7766Rx;

    // ========== IRQ ENERGY ==========
    case ADE7953_IRQ:  // 156
      return NewADE7953_IRQ;

    // ========== BINARY ==========
    case Binary1:  // 217
      return NewBinary1;
    case Binary2:
      return NewBinary2;
    case Binary3:
      return NewBinary3;
    case Binary4:
      return NewBinary4;

    // ========== USERS ==========
    case Users:  // 255
      return NewUsers;

    default:
      return oldId;  // już NEW
  }
}

void TemplateParameter::send(Supla::WebSender *sender) {
  sender->send("<div class=\"box\">");
  sender->send("<h3>Template Tasmota</h3>");

  sender->send(
      "<p style='margin:4px 0 8px 0;'>Templates list: "
      "<a href=\"https://templates.blakadder.com/\" "
      "target=\"_blank\" "
      "style=\"color:#007bff; text-decoration:underline;\">"
      "https://templates.blakadder.com/"
      "</a></p>");

  sender->send(
      "<textarea "
      "id=\"applyTemplateToChannels\" "
      "name=\"applyTemplateToChannels\" "
      "rows=\"6\" "
      "style=\"width:100%; font-family:monospace;\" "
      "placeholder='Example: {\"NAME\":\"Sonoff Basic R2\",\"GPIO\":[...]}'>");

  sender->send("</textarea>");
  // sender->send("</div>"); // box
}
bool TemplateParameter::handleResponse(const char *key, const char *value) {
  if (strcmp(key, "applyTemplateToChannels") != 0)
    return false;

  if (!value || strlen(value) == 0)
    return true;  // nic nie robimy, puste

  Serial.printf("[TEMPLATE] Applying channels template:\n%s\n", value);

  // Tutaj wywołujesz swoją funkcję do mapowania JSON/text → kanały
  applyTemplateToChannels(value);

  return true;
}

}  // namespace Html
}  // namespace Supla