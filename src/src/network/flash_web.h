// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <Arduino.h>
#include <initializer_list>
#include <supla/network/web_sender.h>

namespace Supla {
inline void sendFlash(WebSender* sender, const char* text) {
#ifdef ARDUINO_ARCH_ESP8266
  char chunk[64];
  const size_t length = strlen_P(text);
  for (size_t offset = 0; offset < length; offset += sizeof(chunk)) {
    const size_t count = (length - offset < sizeof(chunk)) ? length - offset : sizeof(chunk);
    memcpy_P(chunk, text + offset, count);
    sender->send(chunk, count);
  }
#else
  sender->send(text);
#endif
}

// Variants of WebSender helpers for text kept in flash (PSTR/PROGMEM), so that
// UI texts do not occupy RAM on ESP8266. The generated HTML is the same.
inline auto flashText(WebSender* sender, const char* text) {
  return [sender, text]() { sender->sendStatic(text, static_cast<size_t>(-1), true); };
}

struct PageTab {
  const char* id;
  const char* label;
};

inline void sendPageTabs(WebSender* sender, std::initializer_list<PageTab> tabs) {
  sendFlash(sender, PSTR(
      "<style>#nx-tabs{display:flex;flex-wrap:wrap;gap:4px;padding:5px}"
      "#nx-tabs button{flex:1;margin:0;min-height:44px;padding:8px 4px;font-size:14px;"
      "box-shadow:none;border-radius:7px;text-transform:none;font-weight:bold;"
      "background:white;color:#174e36;border:0}"
      "#nx-tabs button[aria-pressed=true]{background:#102e21;color:white}"
      "#nx-tabs[hidden],#nx-tabs button[hidden],[data-nx-page][hidden]{display:none!important}</style>"));
  sender->tag("div").attr("id", "nx-tabs").attr("class", "box").body([&]() {
    for (const auto& tab : tabs) {
      if (!tab.label) continue;
      sender->tag("button").attr("type", "button").attr("data-tab", tab.id)
          .attr("onclick", "nxShowTab(this.dataset.tab)").body(flashText(sender, tab.label));
    }
  });
  sendFlash(sender, PSTR(
      "<script>function nxSyncPanels(root,id){"
      "for(const p of root.querySelectorAll('[data-nx-page]'))p.hidden=!p.dataset.nxPage.split(' ').includes(id)}"
      "function nxShowTab(id){"
      "document.getElementById('nx-tabs').dataset.active=id;"
      "for(const b of document.querySelectorAll('#nx-tabs button'))b.setAttribute('aria-pressed',b.dataset.tab===id);"
      "nxSyncPanels(document,id);"
      "document.dispatchEvent(new CustomEvent('nx-tab',{detail:id}))}"
      "document.addEventListener('DOMContentLoaded',function(){"
      "const bar=document.getElementById('nx-tabs');"
      "for(const b of bar.children)b.hidden=!document.querySelector('[data-nx-page~='+b.dataset.tab+']');"
      "const tabs=bar.querySelectorAll('button:not([hidden])');bar.hidden=tabs.length<2;"
      "if(tabs.length)nxShowTab(bar.dataset.initial||tabs[0].dataset.tab)});"
      "document.addEventListener('invalid',function(e){"
      "const p=e.target.closest('[data-nx-page][hidden]');if(p)nxShowTab(p.dataset.nxPage.split(' ')[0])},true)</script>"));
}

inline void labelForP(WebSender* sender, const char* id, const char* text) {
  auto label = sender->tag("label");
  label.attr("for", id ? id : "");
  label.body(flashText(sender, text));
}

template <typename Fn>
void labeledFieldP(WebSender* sender, const char* id, const char* text, Fn&& fn,
                   const char* className = "form-field") {
  sender->formField([&]() {
    labelForP(sender, id, text);
    fn();
  }, className);
}

inline void selectOptionP(WebSender* sender, const char* value, const char* text,
                          bool selected = false) {
  auto option = sender->tag("option");
  option.attr("value", value ? value : "");
  option.attrIf("selected", selected);
  option.body(flashText(sender, text));
}

inline void selectOptionP(WebSender* sender, int value, const char* text,
                          bool selected = false) {
  char valueBuf[12];
  snprintf(valueBuf, sizeof(valueBuf), "%d", value);
  selectOptionP(sender, valueBuf, text, selected);
}

// Copies a flash or RAM string; returns the copied length.
inline size_t copyFlash(char* dest, const char* src, size_t size) {
  if (size == 0) return 0;
  strncpy_P(dest, src, size - 1);
  dest[size - 1] = '\0';
  return strlen(dest);
}
}  // namespace Supla
