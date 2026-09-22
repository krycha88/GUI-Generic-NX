#include "typed_state.h"

#include <math.h>
#include <string.h>

namespace Supla {
namespace TypedState {
namespace {
const Field *fields = nullptr;
Store *backend = nullptr;
}

Field::Field(uint32_t id, Kind kind, Wire wire)
    : id(id), kind(kind), wire(wire), next(fields) {
  fields = this;
}

uint16_t Field::size() const {
  switch (wire) {
    case Wire::U8: return 1;
    case Wire::U32: return 4;
    case Wire::I16: return 2;
    case Wire::F64: return 8;
  }
  return 0;
}

bool Field::valid(const void *value) const {
  if (!value || !size()) return false;
  if (wire == Wire::F64) {
    double number;
    static_assert(sizeof(number) == 8, "Typed calibration requires binary64");
    memcpy(&number, value, sizeof(number));
    return isfinite(number) && number > 0;
  }
  return true;
}

void install(Store *value) { backend = value; }
Store *store() { return backend; }
bool active() { return backend != nullptr; }
const Field *find(uint32_t id) {
  const Field *found = nullptr;
  for (auto field = fields; field; field = field->next) {
    if (field->id != id) continue;
    if (found) return nullptr;
    found = field;
  }
  return found;
}

bool read(const Field &field, int instance, void *value, size_t size) {
  return backend && instance >= 0 && instance <= UINT16_MAX &&
         size == field.size() && backend->read(field, instance, value, size);
}

bool write(const Field &field, int instance, const void *value, size_t size) {
  if (!backend) return false;
  if (instance < 0 || instance > UINT16_MAX || size != field.size() ||
      !field.valid(value) || find(field.id) != &field) {
    backend->reject();
    return false;
  }
  return backend->write(field, instance, value, size);
}
}  // namespace TypedState
}  // namespace Supla
