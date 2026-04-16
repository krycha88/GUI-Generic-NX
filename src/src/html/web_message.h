#pragma once
#include <Arduino.h>
#include <supla/network/web_sender.h>

namespace Supla {
namespace Html {
class WebSender;
}
}  // namespace Supla

#define WEB_MESSAGE_MAX 5
#define WEB_MESSAGE_LEN 64

class WebMessage {
 public:
  static void success(const char *msg);
  static void error(const char *msg);
  static void info(const char *msg);

  static void send(Supla::WebSender *sender);

 private:
  static void push(uint8_t type, const char *msg);

  static uint8_t count;
  static uint8_t types[WEB_MESSAGE_MAX];

  static char messages[WEB_MESSAGE_MAX][WEB_MESSAGE_LEN];
};