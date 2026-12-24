// SPDX-License-Identifier: GPL-3.0-or-later
#include "weather.h"
#include <algorithm>

namespace climaink
{

namespace
{
constexpr float KELVIN = 273.15f;
constexpr int64_t HOUR = 3600, DAY = 24 * HOUR;

float celsius(float kelvin) { return kelvin > 0 ? kelvin - KELVIN : NAN; }
float kelvin(float celsius) { return std::isnan(celsius) ? 0 : celsius + KELVIN; }
float notZero(float value) { return value > 0 ? value : NAN; }
float orZero(float value) { return std::isnan(value) ? 0 : value; }
int rounded(float value) { return std::isnan(value) ? 0 : int(std::lround(value)); }

Condition fromId(int id)
{
  if (id == 511) return Condition::FreezingRain;
  if (id >= 611 && id <= 616) return Condition::Sleet;
  if (id == 731 || id == 751 || id == 761 || id == 762) return Condition::Dust;
  if (id == 771) return Condition::Squall;
  if (id == 781) return Condition::Tornado;
  if (id == 800) return Condition::Clear;
  if (id == 801) return Condition::MostlyClear;
  if (id == 802 || id == 803) return Condition::PartlyCloudy;
  if (id == 804) return Condition::Overcast;
  if (id >= 200 && id < 300) return Condition::Thunderstorm;
  if (id >= 300 && id < 400) return Condition::Drizzle;
  if (id >= 500 && id < 520) return Condition::Rain;
  if (id >= 520 && id < 600) return Condition::Showers;
  if (id >= 600 && id < 620) return Condition::Snow;
  if (id >= 620 && id < 700) return Condition::SnowShowers;
  if (id >= 700 && id < 800) return Condition::Fog;
  return Condition::Unknown;
}

// An id with the wanted icon.
int toId(Condition condition)
{
  switch (condition)
  {
  case Condition::Clear:        return 800;
  case Condition::MostlyClear:  return 801;
  case Condition::PartlyCloudy: return 802;
  case Condition::Overcast:     return 804;
  case Condition::Fog:          return 741;
  case Condition::Drizzle:      return 301;
  case Condition::FreezingRain: return 511;
  case Condition::Rain:         return 501;
  case Condition::Showers:      return 521;
  case Condition::Sleet:        return 611;
  case Condition::Snow:         return 601;
  case Condition::SnowShowers:  return 621;
  case Condition::Thunderstorm: return 211;
  case Condition::Hail:         return 211;
  case Condition::Dust:         return 731;
  case Condition::Squall:       return 771;
  case Condition::Tornado:      return 781;
  case Condition::Unknown:      break;
  }
  return 0;
}

// The parts with the same names in the current and hourly structures.
template <typename T> void readConditions(const T &source, Conditions &result)
{
  result = {};
  result.time = source.dt;
  result.temperature = celsius(source.temp);
  result.feelsLike = celsius(source.feels_like);
  result.humidity = notZero(source.humidity);
  result.pressure = notZero(source.pressure);
  result.clouds = source.clouds;
  result.windSpeed = source.wind_speed;
  result.windGust = source.wind_gust;
  result.windDirection = source.wind_deg;
  result.uvIndex = source.uvi;
  result.visibility = source.visibility;
  result.rain = source.rain_1h;
  result.snowWater = source.snow_1h;
  result.condition = fromId(source.weather.id);
  const String &icon = source.weather.icon;
  result.daylight = icon.endsWith("d") ? 1 : icon.endsWith("n") ? 0 : -1;
}

template <typename T> void writeConditions(const Conditions &source, T &result)
{
  result = {};
  result.dt = source.time;
  result.temp = kelvin(source.temperature);
  result.feels_like = kelvin(source.feelsLike);
  result.humidity = rounded(source.humidity);
  result.pressure = rounded(source.pressure);
  result.clouds = rounded(source.clouds);
  result.wind_speed = source.windSpeed;
  result.wind_gust = orZero(source.windGust);
  result.wind_deg = rounded(source.windDirection);
  result.uvi = orZero(source.uvIndex);
  result.visibility = rounded(source.visibility);
  result.rain_1h = orZero(source.rain);
  result.snow_1h = orZero(source.snowWater);
  result.weather.id = toId(source.condition);
  result.weather.icon = source.daylight == 0 ? "01n" : "01d";
}
}

const char *providerName(Provider provider)
{
  return provider == Provider::OpenMeteo        ? "Open-Meteo.com"
         : provider == Provider::OpenWeatherMap ? "OpenWeather"
                                                : "";
}

const char *statusName(FetchStatus status)
{
  switch (status)
  {
  case FetchStatus::Ok:           return "ok";
  case FetchStatus::NoNetwork:    return "no connection";
  case FetchStatus::Timeout:      return "time limit";
  case FetchStatus::Unauthorized: return "key or subscription refused";
  case FetchStatus::LimitReached: return "limit of requests reached";
  case FetchStatus::ServerError:  return "error of the service";
  case FetchStatus::BadRequest:   return "wrong request";
  case FetchStatus::Incomplete:   return "incomplete answer";
  }
  return "?";
}

const char *conditionName(Condition condition)
{
  static const char *const NAMES[] = {
      "unknown", "clear", "mostly clear", "partly cloudy", "overcast", "fog", "drizzle",
      "freezing rain", "rain", "showers", "sleet", "snow", "snow showers", "thunderstorm",
      "hail", "dust", "squall", "tornado"};
  return NAMES[int(condition)];
}

bool isComplete(const Forecast &f)
{
  return f.current.time > 0 && !std::isnan(f.current.temperature) &&
         f.hourCount >= Forecast::MINIMUM_HOURS && f.dayCount >= Forecast::MINIMUM_DAYS;
}

bool isComplete(const AirData &air)
{
  if (!air.hourCount) return false;
  const AirHour &last = air.hours[air.hourCount - 1];
  for (const float value : {last.pm2_5, last.pm10, last.no2, last.o3, last.so2})
    if (!std::isnan(value)) return true;
  return false;
}

// "result = {}" on a large structure needs a copy on the stack, which has only 8 KB.
void fromOneCall(const owm_resp_onecall_t &source, int64_t received, Forecast &result)
{
  result.hourCount = result.dayCount = 0;
  result.received = received;
  result.source = Provider::OpenWeatherMap;
  readConditions(source.current, result.current);
  for (const owm_hourly_t &hour : source.hourly)
  {
    if (hour.dt <= 0 || hour.temp <= 0) break;
    Conditions &h = result.hours[result.hourCount++];
    readConditions(hour, h);
    h.precipitationProbability = hour.pop * 100;
  }
  for (const owm_daily_t &day : source.daily)
  {
    if (day.dt <= 0 || day.temp.min <= 0 || day.temp.max <= 0) break;
    Day &d = result.days[result.dayCount++];
    d = {};
    d.time = day.dt;
    d.sunrise = day.sunrise;
    d.sunset = day.sunset;
    d.minimum = celsius(day.temp.min);
    d.maximum = celsius(day.temp.max);
    d.precipitationProbability = day.pop * 100;
    d.rain = day.rain;
    d.snowWater = day.snow;
    d.uvIndex = day.uvi;
    d.windSpeed = day.wind_speed;
    d.condition = fromId(day.weather.id);
  }
}

void fromAirPollution(const owm_resp_air_pollution_t &source, int64_t received,
                      AirData &result)
{
  result = {};
  result.received = received;
  result.source = Provider::OpenWeatherMap;
  const owm_components_t &c = source.components;
  for (int i = 0; i < OWM_NUM_AIR_POLLUTION; ++i)
  {
    if (source.dt[i] <= 0) continue;
    result.hours[result.hourCount++] = {source.dt[i], c.pm2_5[i], c.pm10[i],
                                        c.no2[i],     c.o3[i],    c.so2[i],  c.co[i]};
  }
}

void toOneCall(const Forecast &source, owm_resp_onecall_t &result)
{
  result.lat = result.lon = 0;
  result.timezone = "";
  result.timezone_offset = 0;
  result.alerts.clear();
  writeConditions(source.current, result.current);
  for (int i = 0; i < OWM_NUM_HOURLY; ++i)
  {
    owm_hourly_t &hour = result.hourly[i];
    hour = {};
    if (i < source.hourCount)
    {
      writeConditions(source.hours[i], hour);
      hour.pop = orZero(source.hours[i].precipitationProbability) / 100;
    }
    else if (i) hour.dt = result.hourly[i - 1].dt + HOUR; // the renderer searches by time
  }
  for (int i = 0; i < OWM_NUM_DAILY; ++i)
  {
    owm_daily_t &day = result.daily[i];
    day = {};
    if (i >= source.dayCount)
    {
      if (i) day.dt = result.daily[i - 1].dt + DAY;
      continue;
    }
    const Day &d = source.days[i];
    day.dt = d.time;
    day.sunrise = d.sunrise;
    day.sunset = d.sunset;
    day.temp.min = kelvin(d.minimum);
    day.temp.max = kelvin(d.maximum);
    day.pop = orZero(d.precipitationProbability) / 100;
    day.rain = orZero(d.rain);
    day.snow = orZero(d.snowWater);
    day.uvi = orZero(d.uvIndex);
    day.wind_speed = orZero(d.windSpeed);
    day.weather.id = toId(d.condition);
    day.weather.icon = "01d";
    // Only for the icon: with precipitation, a cloud without the sun.
    day.clouds = d.condition <= Condition::PartlyCloudy ? 0 : 100;
  }
  result.current.sunrise = source.days[0].sunrise;
  result.current.sunset = source.days[0].sunset;
}

void toAirPollution(const AirData &source, owm_resp_air_pollution_t &result)
{
  result = {};
  owm_components_t &c = result.components;
  for (int i = 0; i < std::min<int>(source.hourCount, OWM_NUM_AIR_POLLUTION); ++i)
  {
    const AirHour &hour = source.hours[i];
    result.dt[i] = hour.time;
    c.pm2_5[i] = orZero(hour.pm2_5);
    c.pm10[i] = orZero(hour.pm10);
    c.no2[i] = orZero(hour.no2);
    c.o3[i] = orZero(hour.o3);
    c.so2[i] = orZero(hour.so2);
    c.co[i] = orZero(hour.co);
  }
}

}
