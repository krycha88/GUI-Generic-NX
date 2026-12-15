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
  Supla::sendFlash(sender, PSTR("<h2>" S_TOOLS_BUTTON "</h2>"));
  Supla::sendPageTabs(sender, {
      {"import", PSTR(S_TPL_IMPORT_TAB)},
      {"export", PSTR(S_TPL_EXPORT_TAB)},
#ifdef SUPLA_BACKUP
      {"backup", PSTR(S_BACKUP_TAB)},
#endif
#ifdef SUPLA_HTTP_UPDATE
      {"update", PSTR(S_FW_UPDATE)},
#endif
  });
  TemplateParameter::send(sender);

#ifdef SUPLA_BACKUP
  Supla::sendFlash(sender, PSTR("<div data-nx-page='backup' hidden>"));
  backupRestore.sendSection(sender);
  Supla::sendFlash(sender, PSTR("</div>"));
#endif

#ifdef SUPLA_HTTP_UPDATE
  Supla::sendFlash(sender, PSTR("<div data-nx-page='update' hidden>"));
  updateServer.sendSection(sender);
  Supla::sendFlash(sender, PSTR("</div>"));
#endif
}

bool ToolsParameter::handleResponse(const char *key, const char *value) {
  return TemplateParameter::handleResponse(key, value);
}

}  // namespace Html
}  // namespace Supla
