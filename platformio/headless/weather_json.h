// SPDX-License-Identifier: GPL-3.0-or-later
// The neutral weather data as JSON, to bring what the board downloaded into the simulator.
// Development tool. A missing value is null. It contains no coordinates.
#pragma once
#include <ArduinoJson.h>
#include "weather.h"

namespace climaink
{

// The same list for writing and reading, so they cannot differ.
template <typename V> void visit(V &v, Conditions &c)
{
  v(c.time); v(c.temperature); v(c.feelsLike); v(c.humidity); v(c.pressure); v(c.clouds);
  v(c.windSpeed); v(c.windGust); v(c.windDirection); v(c.uvIndex); v(c.visibility);
  v(c.precipitationProbability); v(c.rain); v(c.snowWater); v(c.condition); v(c.daylight);
}
template <typename V> void visit(V &v, Day &d)
{
  v(d.time); v(d.sunrise); v(d.sunset); v(d.minimum); v(d.maximum);
  v(d.precipitationProbability); v(d.rain); v(d.snowWater); v(d.uvIndex); v(d.windSpeed);
  v(d.condition);
}
template <typename V> void visit(V &v, AirHour &h)
{
  v(h.time); v(h.pm2_5); v(h.pm10); v(h.no2); v(h.o3); v(h.so2); v(h.co);
}

struct JsonWriter
{
  JsonArray out;
  void operator()(float &value)
  {
    if (std::isnan(value)) out.add(nullptr);
    else out.add(value);
  }
  void operator()(int64_t &value) { out.add(value); }
  void operator()(int8_t &value) { out.add(int(value)); }
  void operator()(Condition &value) { out.add(int(value)); }
};

struct JsonReader
{
  JsonArrayConst in;
  int i = 0;
  void operator()(float &value)
  {
    value = in[i].is<float>() ? in[i].as<float>() : NAN;
    ++i;
  }
  void operator()(int64_t &value) { value = in[i++] | int64_t(0); }
  void operator()(int8_t &value) { value = in[i++] | -1; }
  void operator()(Condition &value) { value = Condition(in[i++] | 0); }
};

template <typename T> void write(JsonArray out, T &item)
{
  JsonWriter writer{out};
  visit(writer, item);
}
template <typename T> void read(JsonVariantConst in, T &item)
{
  JsonReader reader{in.as<JsonArrayConst>()};
  visit(reader, item);
}

inline void toJson(Forecast &f, JsonObject out)
{
  out["received"] = f.received;
  out["source"] = int(f.source);
  write(out["current"].to<JsonArray>(), f.current);
  JsonArray hours = out["hours"].to<JsonArray>(), days = out["days"].to<JsonArray>();
  for (int i = 0; i < f.hourCount; ++i) write(hours.add<JsonArray>(), f.hours[i]);
  for (int i = 0; i < f.dayCount; ++i) write(days.add<JsonArray>(), f.days[i]);
}

inline void toJson(AirData &air, JsonObject out)
{
  out["received"] = air.received;
  out["source"] = int(air.source);
  JsonArray hours = out["hours"].to<JsonArray>();
  for (int i = 0; i < air.hourCount; ++i) write(hours.add<JsonArray>(), air.hours[i]);
}

inline bool fromJson(JsonVariantConst in, Forecast &f)
{
  f = {};
  f.received = in["received"] | int64_t(0);
  f.source = Provider(in["source"] | 0);
  read(in["current"], f.current);
  for (JsonVariantConst hour : in["hours"].as<JsonArrayConst>())
    if (f.hourCount < Forecast::HOURS) read(hour, f.hours[f.hourCount++]);
  for (JsonVariantConst day : in["days"].as<JsonArrayConst>())
    if (f.dayCount < Forecast::DAYS) read(day, f.days[f.dayCount++]);
  return isComplete(f);
}

inline bool fromJson(JsonVariantConst in, AirData &air)
{
  air = {};
  air.received = in["received"] | int64_t(0);
  air.source = Provider(in["source"] | 0);
  for (JsonVariantConst hour : in["hours"].as<JsonArrayConst>())
    if (air.hourCount < AirData::HOURS) read(hour, air.hours[air.hourCount++]);
  return isComplete(air);
}

}
