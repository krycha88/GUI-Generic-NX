#include "../device/gpio_board_profiles.h"
#include "../device/device_config.h"
#include "../device/storage.h"
#include "web_message.h"
#include "device_parameter.h"

namespace Supla {
namespace Html {

DeviceParameter::DeviceParameter() : Supla::HtmlElement(HTML_SECTION_NETWORK) {
}

void DeviceParameter::send(Supla::WebSender* sender) {
  sender->send("<style>.box .form-field:first-of-type { border-top: 0; }</style>");

  sender->send(
      "<script>"
      "function updateUI(){"

      // --- NUM ---
      "document.querySelectorAll('select[id^=\"func\"]').forEach(function(s){"
      "var id = s.id.replace('func','');"
      "var n = document.getElementById('num'+id);"
      "if(n){"
      "n.style.display = s.options[s.selectedIndex].dataset.hasnum==='1' ? 'inline-block':'none';"
      "}"
      "});"

      // --- I2C ---
      "var showI2C = Array.from(document.querySelectorAll('select[id^=\"func\"]'))"
      ".some(s => s.value==='13' || s.value==='14');"

      "var sec = document.getElementById('i2cSection');"
      "if(sec){ sec.style.display = showI2C ? 'block':'none'; }"

      // --- OLED ---
      "var oled = document.querySelector('input[name=\"i2c_3\"][type=\"checkbox\"]');"
      "var oledSec = document.getElementById('oledSection');"
      "if(oled && oledSec){"
      "oledSec.style.display = oled.checked ? 'block':'none';"
      "}"

      "}"

      // --- init + onchange ---
      "document.addEventListener('DOMContentLoaded', function(){"
      "updateUI();"

      "document.querySelectorAll('select[id^=\"func\"]').forEach(function(s){"
      "s.addEventListener('change', updateUI);"
      "});"

      "var oled = document.querySelector('input[name=\"i2c_3\"][type=\"checkbox\"]');"
      "if(oled){ oled.addEventListener('change', updateUI); }"

      "});"

      "</script>");
  sender->send("<h3>GPIO Functions</h3>");

  for (size_t i = 0; i < gpioListSize; i++) {
    auto& g = gpioList[i];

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

    sender->send("<div class=\"form-field\" style=\"display:flex;align-items:center;padding:4px 0 4px 10px;min-height:50px;\">");

    sender->send("<label for=\"");
    sender->send(g.gpioStr);
    sender->send("\" style=\"width:160px;display:inline-block;\">");
    sender->send(g.label);

    if (suplaCh >= 0 && suplaCh != 0xFF) {
      sender->send(" [");
      sender->send(suplaCh);
      sender->send("]");
    }
    sender->send("</label>");

    // --- SELECT FUNKCJI ---
    sender->send("<select style=\"width:225px;\" name=\"");
    sender->send(g.gpioStr);
    sender->send("\" id=\"func");
    sender->send(g.gpioStr);
    sender->send("\" onchange=\"toggleGPIO('");
    sender->send(g.gpioStr);
    sender->send("')\">");

    bool selectedHasNumber = false;

    // iteracja po gpioFunctions po typie
    for (uint8_t k = 0; k < gpioFunctionsCount; k++) {
      auto* f = &gpioFunctions[k];
      if (f->type == selectedType)
        selectedHasNumber = f->hasNumber;

      char buf[4];
      snprintf(buf, sizeof(buf), "%u", f->type);  // używamy ChannelType jako value

      sender->send("<option value=\"");
      sender->send(buf);
      sender->send("\"");

      if (f->type == selectedType)
        sender->send(" selected");

      sender->send(" data-hasnum=\"");
      sender->send(f->hasNumber ? "1" : "0");
      sender->send("\">");

      sender->send(f->name);
      sender->send("</option>");
    }

    sender->send("</select>");

    // --- SELECT NUMERU ---
    sender->send("<select name=\"num");
    sender->send(g.gpioStr);
    sender->send("\" id=\"num");
    sender->send(g.gpioStr);
    sender->send("\" style=\"width:60px;margin-left:10px;");

    if (!selectedHasNumber)
      sender->send("display:none;");

    sender->send("\">");

    for (uint8_t n = 1; n <= 5; n++) {
      char buf[4];
      snprintf(buf, sizeof(buf), "%d", n);

      sender->send("<option value=\"");
      sender->send(buf);
      sender->send("\"");

      if (selectedNumber == n)
        sender->send(" selected");

      sender->send(">");
      sender->send(buf);
      sender->send("</option>");
    }

    sender->send("</select>");
    sender->send("</div>");
  }

  sender->send("</div>");
  sender->send("<div class=\"box\">");
  WebMessage::send(sender);
}

bool DeviceParameter::handleResponse(const char* key, const char* value) {
  if (strncmp(key, "num", 3) == 0) {
    int16_t gpio = atoi(key + 3);
    int16_t number = atoi(value);

    for (uint8_t i = 0; i < config.channelCount; i++) {
      if (config.channels[i].gpio == gpio) {
        config.channels[i].group = number;

        // jeśli funkcja grupowana → przelicz SUPLA
        auto* f = getFunctionByType(config.channels[i].type);
        if (f && f->grouped) {
          config.channels[i].suplaChannelNumber = assignGroupedSuplaChannel(number, f->base);
        }

        saveChannels();

        Serial.printf("[GROUP] GPIO=%d group=%d supla=%d\n", gpio, number, config.channels[i].suplaChannelNumber);

        return true;
      }
    }
    return true;
  }

  // ==========================================================
  // WALIDACJA GPIO (musi zaczynać się od cyfry)
  // ==========================================================
  if (!isdigit(key[0])) {
    return false;
  }

  int16_t gpio = atoi(key);
  ChannelType funcType = static_cast<ChannelType>(atoi(value));

  // ==========================================================
  // NONE → USUWANIE KANAŁU
  // ==========================================================
  if (funcType == CHANNEL_NONE) {
    for (uint8_t i = 0; i < config.channelCount; i++) {
      if (config.channels[i].gpio == gpio) {
        // przesunięcie tablicy w lewo
        for (uint8_t j = i; j < config.channelCount - 1; j++) {
          config.channels[j] = config.channels[j + 1];
        }

        config.channelCount--;
        config.channels[config.channelCount].gpio = -1;
        config.channels[config.channelCount].suplaChannelNumber = 0xFF;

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
  GpioFunction* newFunc = getFunctionByType(funcType);
  if (!newFunc) {
    Serial.printf("[ERROR] Function %d not found\n", funcType);
    return false;
  }

  // ==========================================================
  // AKTUALIZACJA ISTNIEJĄCEGO GPIO
  // ==========================================================
  for (uint8_t i = 0; i < config.channelCount; i++) {
    if (config.channels[i].gpio == gpio) {
      auto* oldFunc = getFunctionByType(config.channels[i].type);

      config.channels[i].type = newFunc->type;

      if (newFunc->grouped) {
        // grupowane → zawsze wg grupy
        config.channels[i].suplaChannelNumber = assignGroupedSuplaChannel(config.channels[i].group, newFunc->base);
      }
      else {
        // niegrupowane
        if (!oldFunc || oldFunc->base != newFunc->base) {
          config.channels[i].suplaChannelNumber = findLowestFreeSuplaChannel(newFunc->base);
        }
        // jeśli base ten sam → zachowaj SUPLA
      }

      saveChannels();

      Serial.printf("[UPDATE] GPIO=%d type=%d group=%d supla=%d\n", gpio, newFunc->type, config.channels[i].group,
                    config.channels[i].suplaChannelNumber);

      return true;
    }
  }

  // ==========================================================
  // DODANIE NOWEGO GPIO
  // ==========================================================
  if (config.channelCount >= MAX_CHANNELS) {
    return false;
  }

  auto& ch = config.channels[config.channelCount];

  ch.gpio = gpio;
  ch.type = newFunc->type;
  ch.group = 1;
  ch.buttonType = 0;

  if (newFunc->grouped) {
    ch.suplaChannelNumber = assignGroupedSuplaChannel(1, newFunc->base);
  }
  else {
    ch.suplaChannelNumber = findLowestFreeSuplaChannel(newFunc->base);
  }

  config.channelCount++;
  saveChannels();

  Serial.printf("[NEW] GPIO=%d type=%d group=%d supla=%d\n", gpio, ch.type, ch.group, ch.suplaChannelNumber);

  return true;
}

}  // namespace Html
}  // namespace Supla