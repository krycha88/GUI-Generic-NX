#pragma once

#include <stddef.h>
#include <stdint.h>

namespace Supla {
namespace TypedState {

enum class Kind : uint8_t { User = 1, Calibration = 3 };
enum class Wire : uint8_t { U8 = 1, U32 = 2, I16 = 3, F64 = 4 };

struct Field {
  Field(uint32_t id, Kind kind, Wire wire);
  uint32_t id;
  Kind kind;
  Wire wire;
  const Field *next;
  uint16_t size() const;
  bool valid(const void *value) const;
};

class Store {
 public:
  virtual ~Store() = default;
  virtual bool beginSave() = 0;
  virtual bool endSave() = 0;
  virtual bool read(const Field &, uint16_t instance, void *, size_t) = 0;
  virtual bool write(const Field &, uint16_t instance, const void *, size_t) = 0;
  virtual void reject() = 0;
};

void install(Store *store);
Store *store();
const Field *find(uint32_t id);
bool active();
bool read(const Field &, int instance, void *, size_t);
bool write(const Field &, int instance, const void *, size_t);

}  // namespace TypedState
}  // namespace Supla
