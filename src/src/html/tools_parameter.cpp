// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tools_parameter.h"

#include "../network/flash_web.h"
#include "../language/language.h"
#include "../template/template_board.h"

namespace Supla {
namespace Html {

ToolsParameter::ToolsParameter(Supla::EspWebServerAuth *server)
    : Supla::CustomHtmlElement("/tools", HTML_SECTION_BUTTON_AFTER)
#ifdef SUPLA_BACKUP
      , backupRestore(server)
#endif
#ifdef SUPLA_HTTP_UPDATE
      , updateServer(server)
#endif
{
}

void ToolsParameter::send(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type='button' onclick=\"location.href='/tools'\">" S_TOOLS_BUTTON "</button>"));
}

void ToolsParameter::sendCustom(Supla::WebSender *sender) {
  TemplateParameter::send(sender);

#ifdef SUPLA_BACKUP
  backupRestore.sendSection(sender);
#endif

#ifdef SUPLA_HTTP_UPDATE
  updateServer.sendSection(sender);
#endif
}

bool ToolsParameter::handleResponse(const char *key, const char *value) {
  return TemplateParameter::handleResponse(key, value);
}

}  // namespace Html
}  // namespace Supla
