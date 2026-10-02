#pragma once
namespace Supla {
namespace Storage {
inline void WriteState(unsigned char *, unsigned int) {}
inline bool ReadState(unsigned char *, unsigned int) { return false; }
inline void ScheduleSave(unsigned int) {}
}
}
