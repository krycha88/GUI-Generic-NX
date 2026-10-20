// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../device/device_types.h"

#ifdef SUPLA_DISTANCE_SENSOR
#include <math.h>
#include <stddef.h>
#include "../network/custom_html_element.h"

namespace Supla {
namespace Sensor {
class GeneralPurposeMeasurement;
}
}

namespace Ultrasonic {

struct __attribute__((packed)) Settings {
#ifdef SUPLA_ULTRASONIC
  uint8_t model = 0;
#else
  uint8_t model = 2;
#endif
  uint8_t mode = 0;
  uint16_t minDistance = 200;
#ifdef SUPLA_ULTRASONIC
  uint16_t maxDistance = 40000;
#else
  uint16_t maxDistance = 20000;
#endif
  uint16_t intervalMs = 1000;
#ifdef SUPLA_ULTRASONIC
  uint16_t tankEmpty = 40000;
#else
  uint16_t tankEmpty = 20000;
#endif
  uint16_t tankFull = 200;
};

static_assert(sizeof(Settings) == 12, "Invalid ultrasonic settings size");

inline size_t settingsSize(const Settings &s) {
  return s.mode ? sizeof(Settings) : offsetof(Settings, tankEmpty);
}

inline bool validSettings(const Settings &s) {
  const uint16_t lower = s.model == 1 ? 2000 : 200;
  const uint16_t upper = s.model == 2 ? 20000 : s.model == 1 ? 60000 : 40000;
#ifndef SUPLA_ULTRASONIC
  if (s.model != 2) return false;
#endif
#ifndef SUPLA_VL53L0X
  if (s.model == 2) return false;
#endif
  return s.model <= 2 && s.mode <= 1 && s.intervalMs > 0 &&
         s.minDistance >= 200 && s.minDistance < s.maxDistance && s.maxDistance >= lower &&
         s.maxDistance <= upper && (!s.mode ||
         (s.tankEmpty > s.tankFull && s.tankFull >= s.minDistance && s.tankFull >= lower &&
          s.tankEmpty <= s.maxDistance));
}

inline double distanceValue(double cm, const Settings &s) {
  if (isnan(cm) || !s.mode) return cm;
  const double percent = 100.0 * (s.tankEmpty - cm * 100.0) / (s.tankEmpty - s.tankFull);
  return percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

#ifdef SUPLA_ULTRASONIC
constexpr const char *configKey = "us_v4";
void load();
const Settings &getSettings();
bool isConfigured();
Supla::Sensor::GeneralPurposeMeasurement *measurement();
bool save(Settings settings, bool enabled);
#endif
}

#ifdef SUPLA_VL53L0X
namespace Vl53l0x {
void loadSettings();
const Ultrasonic::Settings &getSettings();
Supla::Sensor::GeneralPurposeMeasurement *measurement();
bool saveSettings(Ultrasonic::Settings settings);
}
#endif

namespace Supla {
namespace Html {

class UltrasonicParameter : public Supla::CustomHtmlElement {
 public:
  explicit UltrasonicParameter(bool vl53l0x = false);
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  const Ultrasonic::Settings &settings() const;
  Supla::Sensor::GeneralPurposeMeasurement *measurement() const;
  const bool vl53l0x;
  Ultrasonic::Settings pending;
  uint16_t fields = 0;
  bool enabled = false;
  bool invalid = false;
  int64_t correction = 0;
  bool correctionSet = false;
};

}
}

#endif
