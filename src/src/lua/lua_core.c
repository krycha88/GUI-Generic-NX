// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(SUPLA_LUA) && (defined(ARDUINO_ARCH_ESP32) || defined(NX_LUA_HOST_TEST))
#include "lua_build_config.h"
#define LUA_CORE
#define LUA_LIB
#include "vendor/lapi.inc"
#include "vendor/lcode.inc"
#include "vendor/lctype.inc"
#include "vendor/ldebug.inc"
#include "vendor/ldo.inc"
#include "vendor/ldump.inc"
#include "vendor/lfunc.inc"
#include "vendor/lgc.inc"
#include "vendor/llex.inc"
#include "vendor/lmem.inc"
#include "vendor/lobject.inc"
#include "vendor/lopcodes.inc"
#include "vendor/lparser.inc"
#include "vendor/lstate.inc"
#include "vendor/lstring.inc"
#include "vendor/ltable.inc"
#include "vendor/ltm.inc"
#include "vendor/lundump.inc"
#include "vendor/lvm.inc"
#include "vendor/lzio.inc"
#include "vendor/lauxlib.inc"
#endif
