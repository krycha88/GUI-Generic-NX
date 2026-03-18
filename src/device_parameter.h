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
    sender->send(
        "<script>"
        "function toggleGPIO(id){"
        "var f=document.getElementById('func'+id);"
        "var n=document.getElementById('num'+id);"
        "if(f && n){"
        "n.style.display = f.options[f.selectedIndex].dataset.hasnum==='1' ? 'inline-block':'none';"
        "}"
        "var showI2C=false;"
        "document.querySelectorAll('select[id^=\"func\"]').forEach(function(s){"
        "if(s.value==='608' || s.value==='640'){ showI2C=true; }"
        "});"
        "var sec=document.getElementById('i2cSection');"
        "if(sec){ sec.style.display = showI2C ? 'block':'none'; }"
        "}"
        "</script>");

    for (auto& g : gpioList) {
      int selectedFunc = -1;
      int selectedNumber = 1;

      // szukanie aktualnej konfiguracji
      for (uint8_t i = 0; i < channelCount; i++) {
        auto& ch = channels[i];
        if (ch.gpio == g.gpio) {
          selectedFunc = ch.index;
          selectedNumber = ch.group;
          break;
        }
      }

      sender->send("<div class=\"form-field\" style=\"display:flex;align-items:center;margin-bottom:8px;\">");

      // --- LABEL Z STAŁĄ SZEROKOŚCIĄ ---
      sender->send("<label for=\"");
      sender->send(g.gpioStr);
      sender->send("\" style=\"width:160px;display:inline-block;\">");
      sender->send(g.label);
      sender->send("</label>");

      // --- SELECT FUNKCJI ---
      sender->send("<select style=\"width:160px;\" name=\"");
      sender->send(g.gpioStr);
      sender->send("\" id=\"func");
      sender->send(g.gpioStr);
      sender->send("\" onchange=\"toggleGPIO('");
      sender->send(g.gpioStr);
      sender->send("')\">");

      bool selectedHasNumber = false;

      for (auto& f : gpioFunctions) {
        if (selectedFunc == f.index)
          selectedHasNumber = f.hasNumber;

        char buf[8];
        snprintf(buf, sizeof(buf), "%d", f.index);

        sender->send("<option value=\"");
        sender->send(buf);
        sender->send("\"");

        if (selectedFunc == f.index)
          sender->send(" selected");

        // oznaczamy w <option> czy ma numer — dla JS
        sender->send(" data-hasnum=\"");
        sender->send(f.hasNumber ? "1" : "0");
        sender->send("\">");

        sender->send(f.name);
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

      for (int n = 1; n <= 5; n++) {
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
  }

  bool handleResponse(const char* key, const char* value) {
    // ------------------------
    // OBSŁUGA numXX (numer 1..5)
    // ------------------------
    if (strncmp(key, "num", 3) == 0) {
      int gpio = atoi(key + 3);  // num16 → 16
      int number = atoi(value);  // "2"   → 2

      Serial.printf("[NUM] GPIO=%d number=%d\n", gpio, number);

      for (uint8_t i = 0; i < channelCount; i++) {
        if (channels[i].gpio == gpio) {
          channels[i].group = number;
          saveChannels();
          return true;
        }
      }
      return true;
    }

    // ------------------------
    // FUNKCJA GŁÓWNA
    // ------------------------
    int gpio = atoi(key);
    int funcIndex = atoi(value);

    Serial.printf("[FUNC] GPIO=%d typeID=%d\n", gpio, funcIndex);

    // znajdź funkcję
    GpioFunction* func = nullptr;
    for (auto& f : gpioFunctions)
      if (f.index == funcIndex)
        func = &f;

    if (!func)
      return false;

    // USUWANIE
    if (func->type == CHANNEL_NONE) {
      for (uint8_t i = 0; i < channelCount; i++) {
        if (channels[i].gpio == gpio) {
          for (uint8_t j = i; j < channelCount - 1; j++) channels[j] = channels[j + 1];
          channelCount--;
          saveChannels();
          return true;
        }
      }
      return true;
    }

    // AKTUALIZACJA
    for (uint8_t i = 0; i < channelCount; i++) {
      if (channels[i].gpio == gpio) {
        channels[i].type = func->type;
        channels[i].index = func->index;
        saveChannels();
        return true;
      }
    }

    // NOWY
    if (channelCount >= MAX_CHANNELS)
      return false;

    channels[channelCount].gpio = gpio;
    channels[channelCount].type = func->type;
    channels[channelCount].index = func->index;
    channels[channelCount].group = 1;  // domyślnie 1
    channels[channelCount].buttonType = 0;

    uint8_t supla = findFreeSuplaChannel(func->base);
    channels[channelCount].suplaChannelNumber = supla;

    channelCount++;
    saveChannels();
    return true;
  }
};
}  // namespace Html
}  // namespace Supla