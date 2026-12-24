// SPDX-License-Identifier: GPL-3.0-or-later
// Neutral weather data: no code, unit or structure of a weather service leaves its provider.
// See docs/ARCHITECTURE.md.
#pragma once
#include <cmath>
#include <cstdint>
#include "api_response.h"

namespace climaink
{

enum class Provider : uint8_t { None, OpenMeteo, OpenWeatherMap }; // the number is saved

// The meaning, not the code of a service. The renderer chooses the icon.
enum class Condition : uint8_t
{
  Unknown, Clear, MostlyClear, PartlyCloudy, Overcast, Fog, Drizzle, FreezingRain,
  Rain, Showers, Sleet, Snow, SnowShowers, Thunderstorm, Hail, Dust, Squall, Tornado
};

enum class FetchStatus : uint8_t
{
  Ok, NoNetwork, Timeout, Unauthorized, LimitReached, ServerError, BadRequest, Incomplete
};

// NAN or 0 seconds: the service did not provide the value. Never a zero instead.
// Celsius, %, hPa at sea level, m/s, mm of water, metres, ug/m3, Unix time in UTC.
struct Conditions
{
  int64_t time = 0;
  float temperature = NAN, feelsLike = NAN, humidity = NAN, pressure = NAN;
  float clouds = NAN, windSpeed = NAN, windGust = NAN, windDirection = NAN;
  float uvIndex = NAN, visibility = NAN;
  float precipitationProbability = NAN, rain = NAN, snowWater = NAN;
  Condition condition = Condition::Unknown;
  int8_t daylight = -1; // 1 day, 0 night, -1 unknown
};

struct Day
{
  int64_t time = 0, sunrise = 0, sunset = 0; // time: any moment of the local day
  float minimum = NAN, maximum = NAN, precipitationProbability = NAN;
  float rain = NAN, snowWater = NAN, uvIndex = NAN, windSpeed = NAN;
  Condition condition = Condition::Unknown;
};

struct Forecast
{
  static constexpr int HOURS = 48, DAYS = 8;
  // Without these the answer is refused: 12 hours of graph 12 hours after the download, and
  // 5 days after midnight.
  static constexpr int MINIMUM_HOURS = 26, MINIMUM_DAYS = 6;
  int64_t received = 0; // the age of the data is calculated from here
  Provider source = Provider::None;
  Conditions current, hours[HOURS]; // consecutive, all with a temperature
  Day days[DAYS];                   // consecutive, all with minimum and maximum
  uint8_t hourCount = 0, dayCount = 0;
};

struct AirHour
{
  int64_t time = 0;
  float pm2_5 = NAN, pm10 = NAN, no2 = NAN, o3 = NAN, so2 = NAN, co = NAN;
};

struct AirData // the index is calculated by ClimaInk, never by the service
{
  static constexpr int HOURS = 24;
  int64_t received = 0;
  Provider source = Provider::None;
  AirHour hours[HOURS]; // from the oldest
  uint8_t hourCount = 0;
};

const char *providerName(Provider provider); // short text, also the attribution
const char *statusName(FetchStatus status);
const char *conditionName(Condition condition);

// The rule for every provider: false if an essential value is missing.
bool isComplete(const Forecast &forecast);
bool isComplete(const AirData &air);

// OpenWeatherMap to neutral. Its parser turns a missing value into 0: only the impossible
// zeros (kelvin, humidity, pressure) can be recognized.
void fromOneCall(const owm_resp_onecall_t &source, int64_t received, Forecast &result);
void fromAirPollution(const owm_resp_air_pollution_t &source, int64_t received,
                      AirData &result);

// Neutral to the structures of the original renderer, which stays close to upstream. Missing
// values follow its rules (0), except the wind speed (NAN). There are no moon data, so at
// night the icons are without moon.
void toOneCall(const Forecast &source, owm_resp_onecall_t &result);
void toAirPollution(const AirData &source, owm_resp_air_pollution_t &result);

}
