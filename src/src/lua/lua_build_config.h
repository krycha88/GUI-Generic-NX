// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <limits.h>

// Keep the Lua C and C++ ABI identical with newlib's strict C++ headers.
#if !defined(LLONG_MAX) && defined(__LONG_LONG_MAX__)
#define LLONG_MAX __LONG_LONG_MAX__
#define LLONG_MIN (-LLONG_MAX - 1LL)
#define ULLONG_MAX (2ULL * LLONG_MAX + 1ULL)
#endif

#define LUAI_MAXCCALLS 32
