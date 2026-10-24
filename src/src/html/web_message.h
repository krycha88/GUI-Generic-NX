// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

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
  static void success(const char *msg, bool waitForRestart = false,
                      const char *restartUrl = "/");
  static void error(const char *msg, bool waitForRestart = false);
  static void info(const char *msg, bool waitForRestart = false);

  static void send(Supla::WebSender *sender);
  static void requireRestart();
  static void sendRestartNotice(Supla::WebSender *sender);
  static void sendRestartButton(Supla::WebSender *sender);

 private:
  static void push(uint8_t type, const char *msg);

  static uint8_t count;
  static bool waitForRestart;
  static bool restartRequired;
  static char restartUrl[16];
  static uint8_t types[WEB_MESSAGE_MAX];

  static char messages[WEB_MESSAGE_MAX][WEB_MESSAGE_LEN];
};
