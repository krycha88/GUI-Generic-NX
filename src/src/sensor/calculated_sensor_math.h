// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_CALCULATED_SENSORS
#include <math.h>

namespace CalculatedSensorMath {

// Magnus approximation over water, Alduchov and Eskridge (1996):
// a = 17.625, b = 243.04 C, valid from -40 to 50 C.
inline bool dewPoint(double temperature, double humidity, double &result) {
  if (!isfinite(temperature) || !isfinite(humidity) || temperature < -40.0 ||
      temperature > 50.0 || humidity <= 0.0 || humidity > 100.0)
    return false;
  if (humidity == 100.0) {
    result = temperature;
    return true;
  }
  const double gamma = log(humidity / 100.0) +
                       17.625 * temperature / (243.04 + temperature);
  const double dew = 243.04 * gamma / (17.625 - gamma);
  if (!isfinite(dew) || dew < -40.0 || dew > 50.0) return false;
  result = dew;
  return true;
}

// US National Weather Service heat index: input/output in Celsius, RH in %.
inline bool heatIndex(double temperature, double humidity, double &result) {
  if (!isfinite(temperature) || !isfinite(humidity) || temperature < -40.0 ||
      temperature > 50.0 || humidity < 0.0 || humidity > 100.0)
    return false;
  const double t = temperature * 1.8 + 32.0;
  double hi = 0.5 * (t + 61.0 + (t - 68.0) * 1.2 + humidity * 0.094);
  hi = (hi + t) * 0.5;
  if (hi >= 80.0) {
    const double r = humidity;
    hi = -42.379 + 2.04901523 * t + 10.14333127 * r -
         0.22475541 * t * r - 0.00683783 * t * t -
         0.05481717 * r * r + 0.00122874 * t * t * r +
         0.00085282 * t * r * r - 0.00000199 * t * t * r * r;
    if (r < 13.0 && t >= 80.0 && t <= 112.0)
      hi -= (13.0 - r) / 4.0 * sqrt((17.0 - fabs(t - 95.0)) / 17.0);
    else if (r > 85.0 && t >= 80.0 && t <= 87.0)
      hi += (r - 85.0) / 10.0 * (87.0 - t) / 5.0;
  }
  const double celsius = (hi - 32.0) / 1.8;
  if (!isfinite(celsius)) return false;
  result = celsius;
  return true;
}

}  // namespace CalculatedSensorMath
#endif  // SUPLA_CALCULATED_SENSORS
