// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(SUPLA_LUA) && (defined(ARDUINO_ARCH_ESP32) || defined(NX_LUA_HOST_TEST))
#include "lua_build_config.h"
#define LUA_CORE
#define LUA_LIB
#include "vendor/lapi_impl.h"
#include "vendor/lcode_impl.h"
#include "vendor/lctype_impl.h"
#include "vendor/ldebug_impl.h"
#include "vendor/ldo_impl.h"
#include "vendor/ldump_impl.h"
#include "vendor/lfunc_impl.h"
#include "vendor/lgc_impl.h"
#include "vendor/llex_impl.h"
#include "vendor/lmem_impl.h"
#include "vendor/lobject_impl.h"
#include "vendor/lopcodes_impl.h"
#include "vendor/lparser_impl.h"
#include "vendor/lstate_impl.h"
#include "vendor/lstring_impl.h"
#include "vendor/ltable_impl.h"
#include "vendor/ltm_impl.h"
#include "vendor/lundump_impl.h"
#include "vendor/lvm_impl.h"
#include "vendor/lzio_impl.h"
#include "vendor/lauxlib_impl.h"
#endif
