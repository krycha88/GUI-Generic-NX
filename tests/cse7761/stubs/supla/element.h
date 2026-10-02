#pragma once
namespace Supla {
class Element {
 public:
  virtual ~Element() {}
  virtual void onInit() {}
  virtual void iterateAlways() {}
  virtual void onSaveState() {}
  virtual void onLoadState() {}
};
}
