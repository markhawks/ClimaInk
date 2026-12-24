// SPDX-License-Identifier: GPL-3.0-or-later
// Air quality index from the concentrations of the weather service, in ug/m3.
//
// The scale is a setting of its own, independent of language and units. Each result carries
// the name of its scale: different indices must never be compared or mixed. The "aqi" field
// of OpenWeatherMap is another index again, from 1 to 5, and is not used.
#pragma once
#include "api_response.h"

namespace climaink
{

enum class AirScale
{
  Eaqi, // European Air Quality Index, European Environment Agency: 6 levels, hourly values
  Caqi  // Common Air Quality Index, older: from 0 to over 100, 5 levels
};

struct AirQuality
{
  bool available = false;
  int level = 0; // from 0, the best
  int value = 0; // EAQI: level from 1 to 6. CAQI: index
};

// Level from 0 to 5 of one hour. Ozone and sulphur dioxide can really be zero.
int eaqiLevel(float pm2_5, float pm10, float no2, float o3, float so2);

// Position of the most recent hour, or -1.
int lastAirHour(const owm_resp_air_pollution_t &air);

AirQuality airQuality(const owm_resp_air_pollution_t &air, AirScale scale);

}
