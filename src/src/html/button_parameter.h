// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/web_sender.h>
#include <supla/tools.h>

namespace Supla {
namespace Html {

class ButtonParameter {
 public:
  static bool isAvailable();
  static void send(Supla::WebSender *sender);
  static bool handleResponse(const char *key, const char *value);
  static void onProcessingEnd();
};

}  // namespace Html
}  // namespace Supla
