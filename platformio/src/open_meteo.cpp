// SPDX-License-Identifier: GPL-3.0-or-later
#include "open_meteo.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <memory>
#include <new>

namespace climaink
{

namespace
{
constexpr int64_t HALF_DAY = 12 * 3600;

String place(const String &latitude, const String &longitude)
{
  // timezone: the days start at the local midnight of the place.
  return "?latitude=" + latitude + "&longitude=" + longitude +
         "&timezone=auto&timeformat=unixtime";
}

// null, absent or of another type: missing.
float number(JsonVariantConst value) { return value.is<float>() ? value.as<float>() : NAN; }

Condition condition(JsonVariantConst value)
{
  return value.is<int>() ? fromWmo(value.as<int>()) : Condition::Unknown;
}

int8_t daylight(JsonVariantConst value) { return value.is<int>() ? value.as<int>() != 0 : -1; }

// The snowfall is in cm of fresh snow, 7 cm for 10 mm of water. The precipitation includes it.
void water(float precipitation, float snowfall, float &rain, float &snowWater)
{
  snowWater = snowfall * 10 / 7;
  if (!std::isnan(snowWater) && !std::isnan(precipitation))
    snowWater = std::min(snowWater, precipitation);
  rain = std::isnan(snowWater) ? precipitation : precipitation - snowWater;
}

// Reads the document. A chunked answer gives a number, not an object.
FetchStatus read(Stream &json, JsonDocument &doc)
{
  const DeserializationError error = deserializeJson(doc, json);
  if (error)
  {
    Serial.printf("Open-Meteo: %s\n", error.c_str());
    return FetchStatus::Incomplete;
  }
  if (doc["error"] | false)
  {
    Serial.printf("Open-Meteo: %s\n", doc["reason"] | "error without reason");
    return FetchStatus::BadRequest;
  }
  return FetchStatus::Ok;
}
}

String openMeteoForecastPath(const String &latitude, const String &longitude)
{
  return "/v1/forecast" + place(latitude, longitude) +
         "&wind_speed_unit=ms&forecast_days=8&forecast_hours=48"
         "&current=temperature_2m,apparent_temperature,relative_humidity_2m,pressure_msl,"
         "cloud_cover,wind_speed_10m,wind_gusts_10m,wind_direction_10m,weather_code,is_day,"
         "precipitation,snowfall,uv_index,visibility"
         "&hourly=temperature_2m,apparent_temperature,relative_humidity_2m,"
         "precipitation_probability,precipitation,snowfall,weather_code,cloud_cover,"
         "wind_speed_10m,wind_gusts_10m,wind_direction_10m,is_day"
         "&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset,"
         "precipitation_sum,snowfall_sum,precipitation_probability_max,uv_index_max,"
         "wind_speed_10m_max";
}

String openMeteoAirPath(const String &latitude, const String &longitude)
{
  return "/v1/air-quality" + place(latitude, longitude) +
         "&past_hours=23&forecast_hours=1"
         "&hourly=pm2_5,pm10,nitrogen_dioxide,ozone,sulphur_dioxide,carbon_monoxide";
}

Condition fromWmo(int code)
{
  switch (code)
  {
  case 0:                            return Condition::Clear;
  case 1:                            return Condition::MostlyClear;
  case 2:                            return Condition::PartlyCloudy;
  case 3:                            return Condition::Overcast;
  case 45: case 48:                  return Condition::Fog;
  case 51: case 53: case 55:         return Condition::Drizzle;
  case 56: case 57: case 66: case 67: return Condition::FreezingRain;
  case 61: case 63: case 65:         return Condition::Rain;
  case 71: case 73: case 75: case 77: return Condition::Snow;
  case 80: case 81: case 82:         return Condition::Showers;
  case 85: case 86:                  return Condition::SnowShowers;
  case 95:                           return Condition::Thunderstorm;
  case 96: case 99:                  return Condition::Hail;
  default:                           return Condition::Unknown;
  }
}

FetchStatus parseOpenMeteoForecast(Stream &json, int64_t received, Forecast &result)
{
  JsonDocument doc;
  const FetchStatus status = read(json, doc);
  if (status != FetchStatus::Ok) return status;
  // Too large for the stack, together with the TLS connection.
  const std::unique_ptr<Forecast> next(new (std::nothrow) Forecast);
  if (!next) return FetchStatus::Incomplete;
  Forecast &f = *next;
  f.received = received;
  f.source = Provider::OpenMeteo;

  // Another unit would give wrong values that look right.
  if (doc["current_units"]["wind_speed_10m"] != "m/s" ||
      doc["hourly_units"]["wind_speed_10m"] != "m/s" ||
      doc["current_units"]["temperature_2m"] != "°C" ||
      doc["hourly_units"]["temperature_2m"] != "°C" ||
      doc["daily_units"]["temperature_2m_max"] != "°C")
    return FetchStatus::Incomplete;

  const JsonVariantConst now = doc["current"];
  Conditions &c = f.current;
  c.time = now["time"] | int64_t(0);
  c.temperature = number(now["temperature_2m"]);
  c.feelsLike = number(now["apparent_temperature"]);
  c.humidity = number(now["relative_humidity_2m"]);
  c.pressure = number(now["pressure_msl"]);
  c.clouds = number(now["cloud_cover"]);
  c.windSpeed = number(now["wind_speed_10m"]);
  c.windGust = number(now["wind_gusts_10m"]);
  c.windDirection = number(now["wind_direction_10m"]);
  c.uvIndex = number(now["uv_index"]);
  c.visibility = number(now["visibility"]);
  c.condition = condition(now["weather_code"]);
  c.daylight = daylight(now["is_day"]);
  water(number(now["precipitation"]), number(now["snowfall"]), c.rain, c.snowWater);

  // One list for each variable. A shorter list gives missing values.
  const JsonVariantConst hourly = doc["hourly"];
  for (int i = 0; i < Forecast::HOURS; ++i)
  {
    Conditions h;
    h.time = hourly["time"][i] | int64_t(0);
    h.temperature = number(hourly["temperature_2m"][i]);
    if (h.time <= 0 || std::isnan(h.temperature)) break;
    h.feelsLike = number(hourly["apparent_temperature"][i]);
    h.humidity = number(hourly["relative_humidity_2m"][i]);
    h.precipitationProbability = number(hourly["precipitation_probability"][i]);
    h.clouds = number(hourly["cloud_cover"][i]);
    h.windSpeed = number(hourly["wind_speed_10m"][i]);
    h.windGust = number(hourly["wind_gusts_10m"][i]);
    h.windDirection = number(hourly["wind_direction_10m"][i]);
    h.condition = condition(hourly["weather_code"][i]);
    h.daylight = daylight(hourly["is_day"][i]);
    water(number(hourly["precipitation"][i]), number(hourly["snowfall"][i]), h.rain,
          h.snowWater);
    f.hours[f.hourCount++] = h;
  }

  const JsonVariantConst daily = doc["daily"];
  for (int i = 0; i < Forecast::DAYS; ++i)
  {
    Day d;
    d.time = daily["time"][i] | int64_t(0);
    d.minimum = number(daily["temperature_2m_min"][i]);
    d.maximum = number(daily["temperature_2m_max"][i]);
    if (d.time <= 0 || std::isnan(d.minimum) || std::isnan(d.maximum)) break;
    d.time += HALF_DAY; // midday: still the same day with a slightly different time zone
    d.sunrise = daily["sunrise"][i] | int64_t(0);
    d.sunset = daily["sunset"][i] | int64_t(0);
    d.precipitationProbability = number(daily["precipitation_probability_max"][i]);
    d.uvIndex = number(daily["uv_index_max"][i]);
    d.windSpeed = number(daily["wind_speed_10m_max"][i]);
    d.condition = condition(daily["weather_code"][i]);
    water(number(daily["precipitation_sum"][i]), number(daily["snowfall_sum"][i]), d.rain,
          d.snowWater);
    f.days[f.dayCount++] = d;
  }
  if (!isComplete(f)) return FetchStatus::Incomplete;
  result = f;
  return FetchStatus::Ok;
}

FetchStatus parseOpenMeteoAir(Stream &json, int64_t received, AirData &result)
{
  JsonDocument doc;
  const FetchStatus status = read(json, doc);
  if (status != FetchStatus::Ok) return status;
  AirData air;
  air.received = received;
  air.source = Provider::OpenMeteo;
  const JsonVariantConst hourly = doc["hourly"];
  for (int i = 0; i < AirData::HOURS; ++i)
  {
    AirHour h;
    h.time = hourly["time"][i] | int64_t(0);
    if (h.time <= 0) break;
    h.pm2_5 = number(hourly["pm2_5"][i]);
    h.pm10 = number(hourly["pm10"][i]);
    h.no2 = number(hourly["nitrogen_dioxide"][i]);
    h.o3 = number(hourly["ozone"][i]);
    h.so2 = number(hourly["sulphur_dioxide"][i]);
    h.co = number(hourly["carbon_monoxide"][i]);
    air.hours[air.hourCount++] = h;
  }
  if (!isComplete(air)) return FetchStatus::Incomplete;
  result = air;
  return FetchStatus::Ok;
}

}
