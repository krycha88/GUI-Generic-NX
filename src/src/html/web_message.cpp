// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../network/flash_web.h"
#include "web_message.h"
#include "../language/language.h"
#ifdef SUPLA_ZIGBEE
#include "../zigbee/zigbee_bridge.h"
#endif

static constexpr uint16_t DISPLAY_TIME = 2500;
static constexpr uint16_t ERROR_DISPLAY_TIME = 5000;

uint8_t WebMessage::count = 0;
bool WebMessage::waitForRestart = false;
bool WebMessage::restartRequired = false;
char WebMessage::restartUrl[16] = "/";
uint8_t WebMessage::types[WEB_MESSAGE_MAX];
char WebMessage::messages[WEB_MESSAGE_MAX][WEB_MESSAGE_LEN];

enum
{
  TYPE_SUCCESS = 1,
  TYPE_ERROR,
  TYPE_INFO
};

void WebMessage::push(uint8_t type, const char *msg) {
  if (count >= WEB_MESSAGE_MAX)
    return;


  types[count] = type;
  Supla::copyFlash(messages[count], msg, sizeof(messages[count]));

  count++;

}

void WebMessage::success(const char *msg, bool waitForRestart,
                         const char *restartUrl) {
  push(TYPE_SUCCESS, msg);
  WebMessage::waitForRestart = WebMessage::waitForRestart || waitForRestart;
  if (waitForRestart && restartUrl)
    strlcpy(WebMessage::restartUrl, restartUrl, sizeof(WebMessage::restartUrl));
}

void WebMessage::error(const char *msg, bool waitForRestart) {
  push(TYPE_ERROR, msg);
  WebMessage::waitForRestart = WebMessage::waitForRestart || waitForRestart;
}

void WebMessage::info(const char *msg, bool waitForRestart) {
  push(TYPE_INFO, msg);
  WebMessage::waitForRestart = WebMessage::waitForRestart || waitForRestart;
}

void WebMessage::requireRestart() {
  restartRequired = true;
}

void WebMessage::sendRestartNotice(Supla::WebSender *sender) {
#ifdef SUPLA_ZIGBEE
  if (ZigbeeBridge::restartRequired()) requireRestart();
#endif
  if (!restartRequired) return;
  Supla::sendFlash(sender, PSTR("<div class='box' role='status'>"
      "<p>" S_RESTART_REQUIRED "</p>"));
  sendRestartButton(sender);
  Supla::sendFlash(sender, PSTR("</div>"));
}

void WebMessage::sendRestartButton(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<form method='post' action='/'>"));
  sender->sendCsrfField();
  Supla::sendFlash(sender, PSTR("<button type='submit' name='rbt' value='1'>"
      S_RESTART_NOW "</button></form>"
      "<script>document.currentScript.previousElementSibling.addEventListener('submit',async function(e){"
      "e.preventDefault();var form=this,button=form.querySelector('button');"
      "var target=location.pathname+location.search+location.hash;"
      "var data=new URLSearchParams(new FormData(form));data.set('rbt','1');"
      "button.disabled=true;"
      "try{var response=await fetch('/',{method:'POST',body:data});"
      "if(!response.ok)throw new Error();"
      "button.textContent='" S_RESTARTING "';"
      "var retry=async function(){try{var r=await fetch(target,{cache:'no-store'});"
      "if(r.ok){location.replace(target);return;}}catch(err){}setTimeout(retry,2000);};"
      "setTimeout(retry,7000);"
      "}catch(err){button.disabled=false;button.textContent='" S_RETRY_RESTART "';}"
      "});</script>"));
}

void WebMessage::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<script>"
      "(function(){var timer;window.WebMessage={show:function(msg,type){"
      "var el=document.getElementById('saveMsg');"
      "if(!el){"
      "el=document.createElement('div');"
      "el.id='saveMsg';"
      "el.style.position='fixed';"
      "el.style.top='20px';"
      "el.style.right='20px';"
      "el.style.padding='10px 16px';"
      "el.style.borderRadius='6px';"
      "el.style.color='white';"
      "el.style.fontWeight='bold';"
      "el.style.boxShadow='0 2px 8px rgba(0,0,0,0.2)';"
      "el.style.zIndex='9999';"
      "document.body.appendChild(el);"
      "}"
      "el.innerText=msg;"
      "el.style.background=type===1?'#2ecc71':type===2?'#e74c3c':'#3498db';"
      "el.style.display='block';"
      "clearTimeout(timer);"
      "timer=setTimeout(function(){el.style.display='none';},type===2?"));

  char buf[8];
  utoa(ERROR_DISPLAY_TIME, buf, 10);
  sender->send(buf);
  sender->send(":");
  utoa(DISPLAY_TIME, buf, 10);
  sender->send(buf);
  Supla::sendFlash(sender, PSTR(");},error:function(msg){this.show(msg,2);}};})();</script>"));

  if (!count)
    return;

  Supla::sendFlash(sender, PSTR("<script>"
      "document.addEventListener('DOMContentLoaded',function(){"));

  uint16_t displayOffset = 0;
  for (uint8_t i = 0; i < count; i++) {
    Supla::sendFlash(sender, PSTR("setTimeout(function(){"));

    Supla::sendFlash(sender, PSTR("WebMessage.show('"));
    sender->send(messages[i]);
    Supla::sendFlash(sender, PSTR("',"));
    utoa(types[i], buf, 10);
    sender->send(buf);
    Supla::sendFlash(sender, PSTR(");},"));

    utoa(displayOffset, buf, 10);
    sender->send(buf);
    displayOffset += types[i] == TYPE_ERROR ? ERROR_DISPLAY_TIME : DISPLAY_TIME;

    Supla::sendFlash(sender, PSTR(");"));
  }

  if (waitForRestart) {
    Supla::sendFlash(sender, PSTR(
        "var retry=function(){var x=new XMLHttpRequest();"
        "x.open('GET','"));
    sender->send(restartUrl);
    Supla::sendFlash(sender, PSTR("',true);x.onload=function(){if(x.status>=200&&x.status<400)"
        "location.replace('"));
    sender->send(restartUrl);
    Supla::sendFlash(sender, PSTR("');else setTimeout(retry,2000)};"
        "x.onerror=function(){setTimeout(retry,2000)};x.send()};setTimeout(retry,7000);"));
  }

  Supla::sendFlash(sender, PSTR("});</script>"));

  count = 0;
  waitForRestart = false;
  strlcpy(restartUrl, "/", sizeof(restartUrl));
}
