// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_types.h"
#ifdef SUPLA_BUTTON_LOCKS
#include "../device/storage.h"
#endif
#include <supla/network/web_sender.h>
#include <supla/tools.h>

namespace Supla {
namespace Html {

#ifdef SUPLA_BUTTON_LOCKS
class ButtonLockForm {
 public:
  void begin();
  void sendChoice(Supla::WebSender *sender, const char *name, uint8_t channel, const char *label = nullptr);
  void update(uint8_t channel, const char *value);
  bool finish(bool valid);

 private:
  ButtonLockSelection selection;
  bool pending = false;
  bool changed = false;
  bool failed = false;
};
#endif

class ButtonParameter {
 public:
  static bool isAvailable();
  static void send(Supla::WebSender *sender);
  static bool handleResponse(const char *key, const char *value);
  static void onProcessingEnd();
};

}  // namespace Html
}  // namespace Supla
