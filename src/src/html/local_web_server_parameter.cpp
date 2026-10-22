// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "local_web_server_parameter.h"
#include "../language/language.h"

namespace Supla {
namespace Html {

LocalWebServerParameter::LocalWebServerParameter()
    : CustomCheckboxParameter(LocalWebServerTag,
                               S_LOCAL_WEB_SERVER,
                               1) {
}

}  // namespace Html
}  // namespace Supla
