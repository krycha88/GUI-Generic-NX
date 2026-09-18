#include "../network/flash_web.h"
#include "../device/gpio_board_profiles.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "web_message.h"
#include "device_parameter.h"
#include "../network/lan_config.h"
#if defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_LAN8720)
#include <ETH.h>
#endif

namespace Supla {
namespace Html {

static const char* lanPinFunction(int gpio) {
  if (gpio < 0) {
    return nullptr;
  }
#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_LAN_W5500)
  if (gpio == SUPLA_LAN_CS) return "LAN W5500 CS";
  if (gpio == SUPLA_LAN_IRQ) return "LAN W5500 IRQ";
  if (gpio == SUPLA_LAN_RST) return "LAN W5500 RST";
  if (gpio == SUPLA_LAN_SCK) return "LAN W5500 SCK";
  if (gpio == SUPLA_LAN_MISO) return "LAN W5500 MISO";
  if (gpio == SUPLA_LAN_MOSI) return "LAN W5500 MOSI";
#elif defined(CONFIG_IDF_TARGET_ESP32) && defined(SUPLA_LAN_LAN8720)
  if (gpio == SUPLA_LAN_MDC) return "LAN LAN8720 MDC";
  if (gpio == SUPLA_LAN_MDIO) return "LAN LAN8720 MDIO";
  if (gpio == SUPLA_LAN_POWER) return "LAN LAN8720 POWER";
  const int clockPin = SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO16_OUT ? 16 :
                       SUPLA_LAN_CLK_MODE == ETH_CLOCK_GPIO17_OUT ? 17 : 0;
  if (gpio == clockPin) return "LAN LAN8720 REF_CLK";
  if (gpio == 19) return "LAN LAN8720 TXD0";
  if (gpio == 22) return "LAN LAN8720 TXD1";
  if (gpio == 21) return "LAN LAN8720 TX_EN";
  if (gpio == 25) return "LAN LAN8720 RXD0";
  if (gpio == 26) return "LAN LAN8720 RXD1";
  if (gpio == 27) return "LAN LAN8720 CRS_DV";
#endif
  return nullptr;
}

static bool sameChannelFamily(ChannelType first, ChannelType second) {
  const bool firstRelay = first == CHANNEL_RELAY || first == CHANNEL_RELAY_INVERTED;
  const bool secondRelay = second == CHANNEL_RELAY || second == CHANNEL_RELAY_INVERTED;
  if (firstRelay || secondRelay)
    return firstRelay && secondRelay;

  const bool firstButton = first == CHANNEL_BUTTON ||
                           first == CHANNEL_BUTTON_INVERTED ||
                           first == CHANNEL_BUTTON_NOPULLUP ||
                           first == CHANNEL_BUTTON_INVERTED_NOPULLUP ||
                           first == CHANNEL_BUTTON_RESISTOR_LADDER;
  const bool secondButton = second == CHANNEL_BUTTON ||
                            second == CHANNEL_BUTTON_INVERTED ||
                            second == CHANNEL_BUTTON_NOPULLUP ||
                            second == CHANNEL_BUTTON_INVERTED_NOPULLUP ||
                            second == CHANNEL_BUTTON_RESISTOR_LADDER;
  if (firstButton || secondButton)
    return firstButton && secondButton;

  return (first == CHANNEL_HVAC) == (second == CHANNEL_HVAC);
}

static bool hasChannelCapacity(ChannelType type) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < config.channelCount; i++) {
    const ChannelType current = config.channels[i].type;
    if (sameChannelFamily(current, type))
      count++;
  }

  if (type == CHANNEL_RELAY || type == CHANNEL_RELAY_INVERTED)
    return count < MAX_RELAY_CHANNELS;
  if (type == CHANNEL_BUTTON || type == CHANNEL_BUTTON_INVERTED ||
      type == CHANNEL_BUTTON_NOPULLUP || type == CHANNEL_BUTTON_INVERTED_NOPULLUP ||
      type == CHANNEL_BUTTON_RESISTOR_LADDER)
    return count < MAX_BUTTON_CHANNELS;
  if (type == CHANNEL_HVAC)
    return count < MAX_HVAC_CHANNELS;
  return true;
}

DeviceParameter::DeviceParameter() : Supla::HtmlElement(HTML_SECTION_PROTOCOL) {
}

void DeviceParameter::send(Supla::WebSender* sender) {
  Supla::sendFlash(sender, PSTR("<style>.box .form-field:first-of-type { border-top: 0; }</style>"));
  Supla::sendFlash(sender, PSTR("<div class=\"box\">"));
Supla::sendFlash(sender, PSTR("<script>"
    "function updateUI(){"

    // --- NUM ---
    "document.querySelectorAll('select[id^=\"func\"]').forEach(function(s){"
    "var id=s.id.replace('func','');"
    "var n=document.getElementById('num'+id);"
    "if(n){"
    "n.style.display=s.options[s.selectedIndex].dataset.hasnum==='1'?'inline-block':'none';"
    "}"
    "});"

    // --- I2C ---
    "var showI2C=Array.from(document.querySelectorAll('select[id^=\"func\"]'))"
    ".some(function(s){"
    "var o=s.options[s.selectedIndex];"
    "return o&&(o.textContent.trim()==='I2C SCL'||o.textContent.trim()==='I2C SDA');"
    "});"

    "var sec=document.getElementById('i2cSection');"
    "if(sec){"
    "sec.style.display=showI2C?'block':'none';"
    "}"

    // --- OLED ---
    "var oled=null;"
    "var oledSec=document.getElementById('oledSection');"

    "var oledLabel=Array.from(document.querySelectorAll('#i2cSection label'))"
    ".find(function(label){"
    "return label.textContent.trim().toUpperCase()==='OLED';"
    "});"

    "if(oledLabel){"
    "var oledName=oledLabel.getAttribute('for');"
    "if(oledName){"
    "oled=document.querySelector('input[type=\"checkbox\"][name=\"'+oledName+'\"]');"
    "}"
    "}"

    "if(oled&&oledSec){"
    "oledSec.style.display=oled.checked?'block':'none';"
    "}"

    "}"

    // --- init ---
    "function initUI(){"
    "updateUI();"

    "document.querySelectorAll('select[id^=\"func\"]').forEach(function(s){"
    "s.removeEventListener('change',updateUI);"
    "s.addEventListener('change',updateUI);"
    "});"

    // --- OLED onchange ---
    "var oledLabel=Array.from(document.querySelectorAll('#i2cSection label'))"
    ".find(function(label){"
    "return label.textContent.trim().toUpperCase()==='OLED';"
    "});"

    "if(oledLabel){"
    "var oledName=oledLabel.getAttribute('for');"
    "var oled=document.querySelector('input[type=\"checkbox\"][name=\"'+oledName+'\"]');"
    "if(oled){"
    "oled.removeEventListener('change',updateUI);"
    "oled.addEventListener('change',updateUI);"
    "}"
    "}"

    "}"

    "if(document.readyState==='loading'){"
    "document.addEventListener('DOMContentLoaded',initUI);"
    "}else{"
    "initUI();"
    "}"

    "</script>"));
  Supla::sendFlash(sender, PSTR("<h3>GPIO Functions</h3>"));

  for (size_t i = 0; i < gpioListSize; i++) {
    const auto g = getGpioInfo(i);

    const char* lanFunction = lanPinFunction(g.gpio);
    if (lanFunction) {
      Supla::sendFlash(sender, PSTR("<div class=\"form-field\"><label>"));
      Supla::sendFlash(sender, g.label);
      Supla::sendFlash(sender, PSTR("</label><select disabled aria-label=\"LAN pin\"><option selected>"));
      sender->send(lanFunction);
      Supla::sendFlash(sender, PSTR("</option></select>"));
      for (uint8_t j = 0; j < config.channelCount; j++) {
        if (config.channels[j].gpio == g.gpio && config.channels[j].type != CHANNEL_NONE) {
          Supla::sendFlash(sender, PSTR("<span>Conflict: saved function uses this LAN pin.</span>"));
          break;
        }
      }
      Supla::sendFlash(sender, PSTR("</div>"));
      continue;
    }

    ChannelType selectedType = CHANNEL_NONE;
    uint8_t selectedNumber = 1;
    int16_t suplaCh = -1;

    // szukanie aktualnej konfiguracji
    for (uint8_t j = 0; j < config.channelCount; j++) {
      auto& ch = config.channels[j];
      if (ch.gpio == g.gpio) {
        selectedType = ch.type;
        selectedNumber = ch.group;
        suplaCh = ch.suplaChannelNumber;
        break;
      }
    }

    Supla::sendFlash(sender, PSTR("<div class=\"form-field\" style=\"display:flex;align-items:center;padding:4px 0 4px 10px;min-height:50px;\">"));

    Supla::sendFlash(sender, PSTR("<label for=\""));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" style=\"width:160px;display:inline-block;\">"));
    Supla::sendFlash(sender, g.label);

    if (suplaCh >= 0 && suplaCh != 0xFF) {
      Supla::sendFlash(sender, PSTR(" ["));
      sender->send(suplaCh);
      Supla::sendFlash(sender, PSTR("]"));
    }
    Supla::sendFlash(sender, PSTR("</label>"));

    // --- SELECT FUNKCJI ---
    Supla::sendFlash(sender, PSTR("<select style=\"width:225px;\" name=\""));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" id=\"func"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" onchange=\"toggleGPIO('"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("')\">"));

    bool selectedHasNumber = false;

    // iteracja po gpioFunctions po typie
    for (uint8_t k = 0; k < gpioFunctionsCount; k++) {
      const auto f = getGpioFunction(k);
      if (f.type == selectedType)
        selectedHasNumber = f.hasNumber;

      char buf[4];
      snprintf(buf, sizeof(buf), "%u", f.type);  // używamy ChannelType jako value

      Supla::sendFlash(sender, PSTR("<option value=\""));
      sender->send(buf);
      Supla::sendFlash(sender, PSTR("\""));

      if (f.type == selectedType)
        Supla::sendFlash(sender, PSTR(" selected"));

      Supla::sendFlash(sender, PSTR(" data-hasnum=\""));
      sender->send(f.hasNumber ? "1" : "0");
      Supla::sendFlash(sender, PSTR("\">"));

      Supla::sendFlash(sender, f.name);
      Supla::sendFlash(sender, PSTR("</option>"));
    }

    Supla::sendFlash(sender, PSTR("</select>"));

    // --- SELECT NUMERU ---
    Supla::sendFlash(sender, PSTR("<select name=\"num"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" id=\"num"));
    Supla::sendFlash(sender, g.gpioStr);
    Supla::sendFlash(sender, PSTR("\" style=\"width:60px;margin-left:10px;"));

    if (!selectedHasNumber)
      Supla::sendFlash(sender, PSTR("display:none;"));

    Supla::sendFlash(sender, PSTR("\">"));

    for (uint8_t n = 1; n <= 10; n++) {
      char buf[4];
      snprintf(buf, sizeof(buf), "%d", n);

      Supla::sendFlash(sender, PSTR("<option value=\""));
      sender->send(buf);
      Supla::sendFlash(sender, PSTR("\""));

      if (selectedNumber == n)
        Supla::sendFlash(sender, PSTR(" selected"));

      Supla::sendFlash(sender, PSTR(">"));
      sender->send(buf);
      Supla::sendFlash(sender, PSTR("</option>"));
    }

    Supla::sendFlash(sender, PSTR("</select>"));
    Supla::sendFlash(sender, PSTR("</div>"));
  }

  Supla::sendFlash(sender, PSTR("</div>"));
  WebMessage::send(sender);
}

bool DeviceParameter::handleResponse(const char* key, const char* value) {
  // ==========================================================
  // GRUPY (key zaczyna się od "num")
  // ==========================================================
  if (strncmp(key, "num", 3) == 0) {
    int16_t gpio = strcmp(key + 3, "A0") == 0 ? 17 : atoi(key + 3);
    if (lanPinFunction(gpio)) {
      WebMessage::error("GPIO reserved for LAN");
      return true;
    }
    int16_t number = atoi(value);

    for (uint8_t i = 0; i < config.channelCount; i++) {
      auto& ch = config.channels[i];
      if (ch.gpio == gpio) {
        ch.group = number;

        auto f = getFunctionByType(ch.type);
        if (f.name && f.grouped) {
          ch.suplaChannelNumber = assignGroupedSuplaChannel(number, f.base);
        }

        saveChannels();
        Serial.printf("[GROUP] GPIO=%d group=%d supla=%d\n", gpio, number, ch.suplaChannelNumber);
        return true;
      }
    }
    return true;
  }

  // ==========================================================
  // WALIDACJA GPIO (musi zaczynać się od cyfry)
  // ==========================================================
  if (!isdigit(key[0]) && strcmp(key, "A0") != 0) {
    return false;
  }

  int16_t gpio = strcmp(key, "A0") == 0 ? 17 : atoi(key);
  ChannelType funcType = static_cast<ChannelType>(atoi(value));
  if (lanPinFunction(gpio) && funcType != CHANNEL_NONE) {
    WebMessage::error("GPIO reserved for LAN");
    return true;
  }

  // ==========================================================
  // USUWANIE KANAŁU (CHANNEL_NONE)
  // ==========================================================
  if (funcType == CHANNEL_NONE) {
    for (uint8_t i = 0; i < config.channelCount; i++) {
      auto& ch = config.channels[i];
      if (ch.gpio == gpio) {
        for (uint8_t j = i; j < config.channelCount - 1; j++) {
          config.channels[j] = config.channels[j + 1];
        }

        auto& last = config.channels[config.channelCount - 1];
        last.gpio = -1;
        last.suplaChannelNumber = 0xFF;

        config.channelCount--;
        saveChannels();
        Serial.printf("[REMOVE] GPIO=%d removed\n", gpio);
        return true;
      }
    }
    return true;
  }

  // ==========================================================
  // ZNAJDŹ FUNKCJĘ
  // ==========================================================
  GpioFunction newFunc = getFunctionByType(funcType);
  if (!newFunc.name) {
    Serial.printf("[ERROR] Function %d not found\n", funcType);
    return false;
  }

  // ==========================================================
  // AKTUALIZACJA ISTNIEJĄCEGO GPIO
  // ==========================================================
  for (uint8_t i = 0; i < config.channelCount; i++) {
    auto& ch = config.channels[i];
    if (ch.gpio == gpio) {
      auto oldFunc = getFunctionByType(ch.type);

      if (!sameChannelFamily(ch.type, newFunc.type) &&
          !hasChannelCapacity(newFunc.type)) {
        return false;
      }

      ch.type = newFunc.type;

      if (newFunc.grouped) {
        ch.suplaChannelNumber = assignGroupedSuplaChannel(ch.group, newFunc.base);
      }
      else {
        if (!oldFunc.name || oldFunc.base != newFunc.base) {
          ch.suplaChannelNumber = findLowestFreeSuplaChannel(newFunc.base);
        }
      }

      saveChannels();
      Serial.printf("[UPDATE] GPIO=%d type=%d group=%d supla=%d\n", gpio, ch.type, ch.group, ch.suplaChannelNumber);
      return true;
    }
  }

  // ==========================================================
  // DODANIE NOWEGO GPIO
  // ==========================================================
  if (config.channelCount >= MAX_CHANNELS) {
    return false;
  }

  if (!hasChannelCapacity(newFunc.type)) {
    return false;
  }

  auto& newCh = config.channels[config.channelCount];
  newCh.gpio = gpio;
  newCh.type = newFunc.type;
  newCh.group = 1;
  newCh.buttonType = 0;

  if (newFunc.grouped) {
    newCh.suplaChannelNumber = assignGroupedSuplaChannel(1, newFunc.base);
  }
  else {
    newCh.suplaChannelNumber = findLowestFreeSuplaChannel(newFunc.base);
  }

  config.channelCount++;
  saveChannels();
  Serial.printf("[NEW] GPIO=%d type=%d group=%d supla=%d\n", gpio, newCh.type, newCh.group, newCh.suplaChannelNumber);

  return true;
}

}  // namespace Html
}  // namespace Supla
