// SPDX-FileCopyrightText: 2026 Goral64
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Web UI language, selected at build time with -D UI_LANGUAGE=<code>
// (en, pl, de, fr, es, it, cs). Without the flag the UI is in English.
// A text missing in a translation falls back to en.h, so new texts only
// have to be added to en.h.
#ifndef UI_LANGUAGE
#define UI_LANGUAGE en
#endif

#define UI_LANGUAGE_STR(x) #x
#define UI_LANGUAGE_FILE(x) UI_LANGUAGE_STR(x.h)

#if !__has_include(UI_LANGUAGE_FILE(UI_LANGUAGE))
#error "Unknown UI_LANGUAGE; use a bare code without quotes, e.g. -D UI_LANGUAGE=pl"
#endif

#include UI_LANGUAGE_FILE(UI_LANGUAGE)
#include "en.h"
