// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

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
