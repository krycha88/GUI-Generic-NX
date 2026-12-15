// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "i2c_diagnostics.h"
#include "../network/flash_web.h"
#include "../language/language.h"

#ifdef SUPLA_I2C
#include "../device/channel_manager.h"
#include "../device/mb85rc64ta.h"
#ifdef SUPLA_DS1307
#include "../device/ds1307_clock.h"
#endif
#include "../io_expander/io_expander.h"
#ifdef SUPLA_TMP102
#include "../sensor/TMP102.h"
#endif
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
#ifdef SUPLA_SECOND_I2C
  snprintf(pins, sizeof(pins), "I2C 1 — SDA: GPIO %d, SCL: GPIO %d", cm.sdaPin, cm.sclPin);
#else
  snprintf(pins, sizeof(pins), "SDA: GPIO %d, SCL: GPIO %d", cm.sdaPin, cm.sclPin);
#endif
  sender->tag("p").body(pins);
#ifdef SUPLA_SECOND_I2C
  const uint8_t secondSda = getChannelGpio(CHANNEL_I2C_SDA, 2);
  const uint8_t secondScl = getChannelGpio(CHANNEL_I2C_SCL, 2);
  if (secondSda != 255 && secondScl != 255) {
    snprintf(pins, sizeof(pins), "I2C 2 — SDA: GPIO %u, SCL: GPIO %u", secondSda, secondScl);
    sender->tag("p").body(pins);
  }
#endif
#ifdef SUPLA_DS1307
#ifndef SUPLA_I2C_SENSOR_UI
  sender->tag("p").body(flashText(sender, PSTR(S_DS1307_AUTO_START)));
#endif
  using RtcStatus = Ds1307Clock::Status;
  const char *rtcMessage = PSTR(S_DS1307_NOT_STARTED);
  switch (Ds1307Clock::getStatus()) {
    case RtcStatus::NotStarted: break;
    case RtcStatus::ReadFailed: rtcMessage = PSTR(S_DS1307_READ_FAILED); break;
    case RtcStatus::WaitingForTime: rtcMessage = PSTR(S_DS1307_WAITING); break;
    case RtcStatus::TimeLoaded: rtcMessage = PSTR(S_DS1307_TIME_LOADED); break;
    case RtcStatus::Synced: rtcMessage = PSTR(S_DS1307_SYNCED); break;
    case RtcStatus::WriteFailed: rtcMessage = PSTR(S_DS1307_WRITE_FAILED); break;
  }
  sender->tag("p").body(flashText(sender, rtcMessage));
#endif
  auto form = sender->tag("form");
  form.attr("id", "i2c-scan").attr("method", "post").attr("action", getUrl());
  form.attr("data-primary", cm.sdaPin >= 0 && cm.sclPin >= 0 ? "1" : "0");
#ifdef SUPLA_SECOND_I2C
  form.attr("data-secondary", secondSda != 255 && secondScl != 255 ? "1" : "0");
#endif
  form.close();
  sender->sendCsrfField();
#ifdef SUPLA_SECOND_I2C
  const bool scanUnavailable = (cm.sdaPin < 0 || cm.sclPin < 0) &&
      (secondSda == 255 || secondScl == 255);
#else
  const bool scanUnavailable = cm.sdaPin < 0 || cm.sclPin < 0;
#endif
  sender->tag("button").attr("type", "submit")
      .attrIf("disabled", scanUnavailable).body(flashText(sender, PSTR(S_SCAN_I2C)));
  form.end();
  sender->sendStatic(PSTR("<div id='i2c-result' hidden>"
      "<div id='i2c-addresses'></div></div>"
      "<p id='i2c-error' hidden>" S_I2C_SCAN_FAILED "</p><script>"
      "document.getElementById('i2c-scan').onsubmit=async function(e){e.preventDefault();"
      "let b=this.querySelector('button'),"
      "d=document.getElementById('i2c-addresses'),err=document.getElementById('i2c-error'),"
      "f=new URLSearchParams(new FormData(this)),buses=[];"
      "if(this.dataset.primary==='1')buses.push(0);"
      "if(this.dataset.secondary==='1')buses.push(1);"
      "b.disabled=true;err.hidden=true;d.innerHTML='';"
      "document.getElementById('i2c-result').hidden=false;"
      "try{for(let bus of buses){"
      "let h=document.createElement('h4'),v=document.createElement('div');"
      "v.style.cssText='margin:12px 0;padding:12px;border:1px solid #888;border-radius:6px';"
      "h.textContent='I2C '+(bus+1);v.append(h);d.append(v);"
      "let count=document.createElement('p'),found=0;count.textContent='" S_SCANNING "';v.append(count);"
      "if(bus===1)f.set('i2c_bus','1');else f.delete('i2c_bus');"
      "try{for(let a=8;a<120;a++){f.set('i2c_scan',a);"
      "let r=await fetch(this.action,{method:'POST',body:f});"
      "if(!r.ok)throw Error('HTTP '+r.status+': '+(await r.text()));"
      "if((r.headers.get('Content-Type')||'').indexOf('text/html')!==0)throw Error('Unexpected response');"
      "let t=await r.text();if(t){v.insertAdjacentHTML('beforeend',t);"
      "count.textContent='" S_DETECTED_DEVICES ": '+(++found)}}"
      "count.textContent=found?'" S_SCAN_COMPLETE ". " S_DETECTED_DEVICES ": '+found:'" S_SCAN_COMPLETE ". " S_NO_DEVICES ".';"
      "}catch(e){count.textContent='" S_SCAN_FAILED_BEFORE ": '+found+'. '+e.message;}}"
      "}catch(e){err.hidden=false}finally{b.disabled=false}};</script>"));
  box.end();
}

bool I2cDiagnostics::handlePost(Supla::EspWebServer *server) {
  auto srv = server->getServerPtr();
  const unsigned int address = ::stringToUInt(srv->arg("i2c_scan").c_str());
  uint8_t bus = 0;
  unsigned int expectedArgs = 2;
#ifdef SUPLA_SECOND_I2C
  if (srv->hasArg("i2c_bus")) {
    if (srv->arg("i2c_bus") != "0" && srv->arg("i2c_bus") != "1") {
      srv->send(400, "text/plain", "Invalid I2C bus");
      return true;
    }
    bus = srv->arg("i2c_bus") == "1" ? 1 : 0;
    ++expectedArgs;
  }
#endif
  if (srv->args() != expectedArgs || srv->argName(0) != "csrf" ||
      !server->isCsrfTokenValid(srv->arg(0).c_str()) || address < 0x08 || address > 0x77) {
    srv->send(400, "text/plain", "Invalid scan request");
    return true;
  }
  int sda = cm.sdaPin, scl = cm.sclPin;
  TwoWire *wire = &Wire;
#ifdef SUPLA_SECOND_I2C
  if (bus == 1) {
    sda = getChannelGpio(CHANNEL_I2C_SDA, 2);
    scl = getChannelGpio(CHANNEL_I2C_SCL, 2);
    wire = &Wire1;
  }
#endif
  if (sda < 0 || scl < 0 || sda == 255 || scl == 255) {
    srv->send(503, "text/plain", "I2C is not configured");
    return true;
  }
  uint8_t result;
  bool fram = false;
#ifdef SUPLA_TMP102
  bool tmp102 = false;
#endif
  {
    Supla::AutoLock lock(SuplaDevice.getTimerAccessMutex());
#ifdef SUPLA_SECOND_I2C
    if (bus == 1 && !wire->begin(sda, scl)) {
      srv->send(503, "text/plain", "I2C 2 is unavailable");
      return true;
    }
#endif
    wire->beginTransmission(static_cast<uint8_t>(address));
    result = wire->endTransmission();
    if (result == 0 && address >= 0x50 && address <= 0x57)
      fram = isMb85rc64ta(*wire, address);
#ifdef SUPLA_TMP102
    if (result == 0 && address >= 0x48 && address <= 0x4B)
      tmp102 = Supla::Sensor::TMP102::detect(wire, address);
#endif
  }
  if (result != 0 && result != 2) {
    char error[80];
    SUPLA_WEB_SNPRINTF(error, sizeof(error), S_I2C_TX_ERROR_FMT,
             bus + 1, address, result);
    srv->send(503, "text/plain", error);
    return true;
  }
  Supla::EspSender sender(srv);
  if (result != 0) return true;
  const char *name = nullptr;
#ifdef SUPLA_IO_EXPANDER
  name = Supla::IoExpander::configuredDeviceName(address, bus);
#endif
#ifdef SUPLA_DS1307
  using RtcStatus = Ds1307Clock::Status;
  const auto rtcStatus = Ds1307Clock::getStatus();
  if (!name && bus == 0 && address == 0x68 &&
      rtcStatus != RtcStatus::NotStarted && rtcStatus != RtcStatus::ReadFailed) {
    name = "DS1307";
  }
#endif
#ifdef SUPLA_I2C_SENSOR_UI
  for (uint8_t i = 0; !name && i < MAX_I2C_SENSORS; ++i) {
    if (!config.i2cSensors[i].enabled) continue;
#ifdef SUPLA_TMP102
    if (config.i2cSensors[i].type == I2C_SENSOR_TMP102) continue;
#endif
    const auto location = getI2CSensorLocation(config.i2cSensors[i].type);
    if (location.bus != bus + 1 || location.address != address) continue;
    for (uint8_t j = 0; j < i2cSensorListCount; ++j) {
      if (config.i2cSensors[i].type == i2cSensorList[j].type) {
        name = i2cSensorList[j].label;
        break;
      }
    }
  }
#endif
#ifdef SUPLA_TMP102
  if (!name && tmp102) name = "TMP102";
#endif
  if (!name && fram) name = "FRAM 64 kbit (MB85RC64TA)";
  if (!name && address == 0x70) name = "PCA9685 LED All Call (?)";
  char text[96];
  snprintf(text, sizeof(text), "0x%02X — %s", address, name ? name : S_UNKNOWN);
  sender.tag("div").body(text);
  return true;
}

}  // namespace Html
}  // namespace Supla
#endif
