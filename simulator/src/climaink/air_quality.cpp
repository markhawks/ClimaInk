// SPDX-License-Identifier: GPL-3.0-or-later
#include "air_quality.h"
#include <aqi.h>
#include <algorithm>

namespace climaink
{

// Upper limits of the first five levels, hourly concentrations. Sources and date in
// docs/UI_DESIGN.md. A value between two bands, such as 5.4, belongs to the worse one.
static int levelOf(float value, const int (&limits)[5])
{
  int level = 0;
  while (level < 5 && value > limits[level]) ++level;
  return level;
}

int eaqiLevel(float pm2_5, float pm10, float no2, float o3, float so2)
{
  static constexpr int PM2_5[5] = {5, 15, 50, 90, 140};
  static constexpr int PM10[5] = {15, 45, 120, 195, 270};
  static constexpr int NO2[5] = {10, 25, 60, 100, 150};
  static constexpr int O3[5] = {60, 100, 120, 160, 180};
  static constexpr int SO2[5] = {20, 40, 125, 190, 275};
  // The worst pollutant decides.
  return std::max({levelOf(pm2_5, PM2_5), levelOf(pm10, PM10), levelOf(no2, NO2),
                   levelOf(o3, O3), levelOf(so2, SO2)});
}

int lastAirHour(const owm_resp_air_pollution_t &air)
{
  int last = -1;
  for (int i = 0; i < OWM_NUM_AIR_POLLUTION; ++i)
    if (air.dt[i] > 0 && (last < 0 || air.dt[i] > air.dt[last])) last = i;
  return last;
}

AirQuality airQuality(const owm_resp_air_pollution_t &air, AirScale scale)
{
  AirQuality result;
  const int hour = lastAirHour(air);
  if (hour < 0) return result;
  const owm_components_t &c = air.components;
  // The firmware parser turns a missing value into zero. Without particles or nitrogen
  // dioxide the index could look better than it is: declare it not available.
  if (!(c.pm2_5[hour] > 0 && c.pm10[hour] > 0 && c.no2[hour] > 0 && c.o3[hour] >= 0 &&
        c.so2[hour] >= 0))
    return result;

  result.available = true;
  if (scale == AirScale::Eaqi)
  {
    result.level = eaqiLevel(c.pm2_5[hour], c.pm10[hour], c.no2[hour], c.o3[hour],
                             c.so2[hour]);
    result.value = result.level + 1;
    return result;
  }
  result.value = calc_aqi(EUROPEAN_UNION_CAQI, c.co, c.nh3, c.no, c.no2, c.o3, NULL, c.so2,
                          c.pm10, c.pm2_5);
  result.level = result.value <= 25 ? 0 : result.value <= 50 ? 1 : result.value <= 75 ? 2
                 : result.value <= 100 ? 3 : 4;
  return result;
}

}
