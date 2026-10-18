// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "i2c_diagnostics.h"

#ifdef SUPLA_I2C
#include "../device/channel_manager.h"
#include "../io_expander/io_expander.h"
#include <SuplaDevice.h>
#include <Wire.h>
#include <supla/auto_lock.h>
#include <supla/network/esp_web_server.h>
#include <supla/tools.h>

extern ChannelManager cm;

namespace Supla {
namespace Html {

I2cDiagnostics::I2cDiagnostics() : Supla::CustomHtmlElement("/i2c-diagnostics", HTML_SECTION_BUTTON_AFTER) {
}

void I2cDiagnostics::send(Supla::WebSender *sender) {
  sender->tag("a").attr("href", getUrl()).attr("class", "wide-link").body("I2C Diagnostics");
}

void I2cDiagnostics::sendCustom(Supla::WebSender *sender) {
  auto box = sender->tag("div");
  box.attr("class", "box").close();
  sender->tag("h3").body("I2C Diagnostics");
  char pins[48];
  snprintf(pins, sizeof(pins), "SDA: GPIO %d, SCL: GPIO %d", cm.sdaPin, cm.sclPin);
  sender->tag("p").body(pins);
  auto form = sender->tag("form");
  form.attr("id", "i2c-scan").attr("method", "post").attr("action", getUrl()).close();
  sender->sendCsrfField();
  sender->tag("button").attr("type", "submit")
      .attrIf("disabled", cm.sdaPin < 0 || cm.sclPin < 0).body("Scan I2C");
  form.end();
  sender->sendStatic(PSTR("<div id='i2c-result' hidden>"
      "<p>Detected devices: <span id='i2c-count'>0</span></p><div id='i2c-addresses'></div></div>"
      "<p id='i2c-error' hidden>I2C scan failed.</p><script>"
      "document.getElementById('i2c-scan').onsubmit=async function(e){e.preventDefault();"
      "let b=this.querySelector('button'),n=document.getElementById('i2c-count'),"
      "d=document.getElementById('i2c-addresses'),err=document.getElementById('i2c-error'),c=0,"
      "f=new URLSearchParams(new FormData(this));"
      "b.disabled=true;err.hidden=true;d.innerHTML='';n.textContent='0';"
      "document.getElementById('i2c-result').hidden=false;"
      "try{for(let a=8;a<120;a++){f.set('i2c_scan',a);"
      "let r=await fetch(this.action,{method:'POST',body:f});"
      "if(!r.ok||(r.headers.get('Content-Type')||'').indexOf('text/html')!==0)throw Error();"
      "let t=await r.text();if(t){d.insertAdjacentHTML('beforeend',t);n.textContent=++c}}"
      "}catch(e){err.hidden=false}finally{b.disabled=false}};</script>"));
  box.end();
}

bool I2cDiagnostics::handlePost(Supla::EspWebServer *server) {
  auto srv = server->getServerPtr();
  const unsigned int address = ::stringToUInt(srv->arg("i2c_scan").c_str());
  if (srv->args() != 2 || srv->argName(0) != "csrf" ||
      !server->isCsrfTokenValid(srv->arg(0).c_str()) || address < 0x08 || address > 0x77) {
    srv->send(400, "text/plain", "Invalid scan request");
    return true;
  }
  if (cm.sdaPin < 0 || cm.sclPin < 0) {
    srv->send(503, "text/plain", "I2C is not configured");
    return true;
  }
  uint8_t result;
  {
    Supla::AutoLock lock(SuplaDevice.getTimerAccessMutex());
    Wire.beginTransmission(static_cast<uint8_t>(address));
    result = Wire.endTransmission();
  }
  if (result != 0 && result != 2) {
    srv->send(503, "text/plain", "I2C scan failed");
    return true;
  }
  Supla::EspSender sender(srv);
  if (result != 0) return true;
  const char *name = nullptr;
#ifdef SUPLA_IO_EXPANDER
  name = Supla::IoExpander::configuredDeviceName(address);
#endif
#ifdef SUPLA_I2C_SENSOR_UI
  for (uint8_t i = 0; !name && i < MAX_I2C_SENSORS; ++i) {
    if (!config.i2cSensors[i].enabled) continue;
    for (uint8_t j = 0; j < i2cSensorListCount; ++j) {
      if (config.i2cSensors[i].type == i2cSensorList[j].type && address == i2cSensorList[j].address) {
        name = i2cSensorList[j].label;
        break;
      }
    }
  }
#endif
  char text[96];
  snprintf(text, sizeof(text), "0x%02X — %s", address, name ? name : "Unknown");
  sender.tag("div").body(text);
  return true;
}

}  // namespace Html
}  // namespace Supla
#endif
