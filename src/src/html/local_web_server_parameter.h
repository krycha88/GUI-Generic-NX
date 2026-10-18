// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/html/custom_checkbox_parameter.h>

namespace Supla {
namespace Html {

constexpr char LocalWebServerTag[] = "local_web_server";

class LocalWebServerParameter : public CustomCheckboxParameter {
 public:
  LocalWebServerParameter();
};

}  // namespace Html
}  // namespace Supla
