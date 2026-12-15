// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

namespace NxLua {
constexpr char SourcePath[] = "/nx-lua";
constexpr char PreviousPath[] = "/nx-lua.prev";
void registerPage();
void stop();
void iterate();
}
