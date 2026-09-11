#include "../network/flash_web.h"
#include "web_message.h"

static constexpr uint16_t DISPLAY_TIME = 2500;

uint8_t WebMessage::count = 0;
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
  strlcpy(messages[count], msg, sizeof(messages[count]));

  count++;

}

void WebMessage::success(const char *msg) {
  push(TYPE_SUCCESS, msg);
}

void WebMessage::error(const char *msg) {
  push(TYPE_ERROR, msg);
}

void WebMessage::info(const char *msg) {
  push(TYPE_INFO, msg);
}

void WebMessage::send(Supla::WebSender *sender) {
  if (!count)
    return;

  Supla::sendFlash(sender, PSTR("<script>"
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
      "}"));

  char buf[8];

  for (uint8_t i = 0; i < count; i++) {
    Supla::sendFlash(sender, PSTR("setTimeout(function(){"));

    Supla::sendFlash(sender, PSTR("el.innerText='"));
    sender->send(messages[i]);
    Supla::sendFlash(sender, PSTR("';"));

    switch (types[i]) {
      case TYPE_SUCCESS:
        Supla::sendFlash(sender, PSTR("el.style.background='#2ecc71';"));
        break;

      case TYPE_ERROR:
        Supla::sendFlash(sender, PSTR("el.style.background='#e74c3c';"));
        break;

      default:
        Supla::sendFlash(sender, PSTR("el.style.background='#3498db';"));
        break;
    }

    Supla::sendFlash(sender, PSTR("el.style.display='block';},"));

    utoa(i * DISPLAY_TIME, buf, 10);
    sender->send(buf);

    Supla::sendFlash(sender, PSTR(");"));
  }

  Supla::sendFlash(sender, PSTR("setTimeout(function(){"
      "el.style.display='none';"
      "},"));

  utoa(count * DISPLAY_TIME, buf, 10);
  sender->send(buf);

  Supla::sendFlash(sender, PSTR(");</script>"));

  count = 0;
}