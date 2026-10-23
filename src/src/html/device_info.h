// SPDX-FileCopyrightText: AC SOFTWARE SP. Z O.O.
// SPDX-FileCopyrightText: 2026 Goral64
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <supla/network/html/device_info.h>

namespace Supla {
namespace Html {

// DeviceInfo from supla-device with translated labels.
class CustomDeviceInfo : public DeviceInfo {
 public:
  explicit CustomDeviceInfo(SuplaDeviceClass *sdc) : DeviceInfo(sdc) {}
  void send(Supla::WebSender *sender) override;
};

}  // namespace Html
}  // namespace Supla
