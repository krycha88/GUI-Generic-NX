// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
namespace Supla {
namespace Storage {
inline void WriteState(unsigned char *, unsigned int) {}
inline bool ReadState(unsigned char *, unsigned int) { return false; }
inline void ScheduleSave(unsigned int) {}
}
}
