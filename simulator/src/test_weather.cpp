// SPDX-License-Identifier: GPL-3.0-or-later
// Tests of the neutral weather data and of the Open-Meteo parser, with recorded answers for
// a public place (Milan, 24 December 2026) and with damaged ones.
//
//   climaink-weather-test <simulator directory>
#include <fstream>
#include <functional>
#include <sstream>
#include "climaink/air_quality.h"
#include "open_meteo.h"
#include "scenario.h"
#include "weather_json.h"

using namespace climaink;

static int failures = 0, checks = 0;

static void check(bool ok, const char *what, int line)
{
  ++checks;
  if (!ok) printf("FAILED   weather, line %d: %s\n", line, what);
  failures += !ok;
}
#define CHECK(condition) check(condition, #condition, __LINE__)

static std::string directory;

static std::string recorded(const char *name)
{
  std::ifstream input(directory + "/recorded/" + name);
  std::stringstream text;
  text << input.rdbuf();
  return text.str();
}

template <typename T, typename F> static FetchStatus parse(F function, const std::string &text, T &result)
{
  const std::string path = directory + "/build/test_weather.json";
  std::ofstream(path) << text;
  WiFiClient client(path.c_str());
  return function(client, 1798139700, result);
}

static std::string changed(const std::string &text,
                           const std::function<void(JsonDocument &)> &change)
{
  JsonDocument doc;
  deserializeJson(doc, text);
  change(doc);
  std::string result;
  serializeJson(doc, result);
  return result;
}

static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

int main(int argc, char **argv)
{
  if (argc != 2) return 2;
  directory = argv[1];
  Serial.enabled = false;
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  const std::string good = recorded("open_meteo_forecast.json");
  const std::string goodAir = recorded("open_meteo_air.json");
  CHECK(good.size() > 4000 && goodAir.size() > 1000);

  // Complete answer.
  static Forecast f;
  CHECK(parse(parseOpenMeteoForecast, good, f) == FetchStatus::Ok);
  CHECK(f.source == Provider::OpenMeteo && f.received == 1798139700);
  CHECK(f.current.time == 1798138800 && near(f.current.temperature, 3.9));
  CHECK(near(f.current.feelsLike, 0.2) && f.current.humidity == 82);
  CHECK(near(f.current.pressure, 1021.6) && near(f.current.windSpeed, 3.21));
  CHECK(f.current.condition == Condition::MostlyClear && f.current.daylight == 0);
  CHECK(f.hourCount == 48 && f.dayCount == 8);
  CHECK(std::isnan(f.hours[0].pressure)); // not requested: missing, not zero
  CHECK(near(f.days[0].minimum, -0.1) && near(f.days[0].maximum, 4.9));
  CHECK(near(f.days[3].rain, 8) && f.days[3].snowWater == 0);
  const time_t day = f.days[0].time;
  CHECK(localtime(&day)->tm_mday == 24 && localtime(&day)->tm_hour == 12);

  // After an error the previous data are identical.
  const auto refused = [&](const std::string &text, FetchStatus wanted) {
    f.received = 7;
    f.current.temperature = 99;
    return parse(parseOpenMeteoForecast, text, f) == wanted && f.received == 7 &&
           f.current.temperature == 99;
  };
  const auto refusedChange = [&](const std::function<void(JsonDocument &)> &change) {
    return refused(changed(good, change), FetchStatus::Incomplete);
  };
  CHECK(refused("", FetchStatus::Incomplete));
  CHECK(refused("<html>Service unavailable</html>", FetchStatus::Incomplete));
  CHECK(refused("[]", FetchStatus::Incomplete));
  CHECK(refused("{}", FetchStatus::Incomplete));
  CHECK(refused("13ee\r\n" + good + "\r\n0\r\n\r\n", FetchStatus::Incomplete)); // chunked
  for (size_t part = 1; part < 10; ++part)
    CHECK(refused(good.substr(0, good.size() * part / 10), FetchStatus::Incomplete));
  CHECK(refused(good.substr(0, good.size() - 1), FetchStatus::Incomplete));
  CHECK(refused(R"({"error":true,"reason":"wrong variable"})", FetchStatus::BadRequest));
  CHECK(refusedChange([](JsonDocument &d) { d["current"]["temperature_2m"] = nullptr; }));
  CHECK(refusedChange([](JsonDocument &d) { d["current"]["temperature_2m"] = "3.9"; }));
  CHECK(refusedChange([](JsonDocument &d) { d["current"].remove("time"); }));
  CHECK(refusedChange([](JsonDocument &d) { d["hourly"]["temperature_2m"][25] = nullptr; }));
  CHECK(refusedChange([](JsonDocument &d) { d["daily"]["temperature_2m_min"][5] = nullptr; }));
  CHECK(refusedChange([](JsonDocument &d) { d["hourly_units"]["wind_speed_10m"] = "km/h"; }));
  CHECK(refusedChange([](JsonDocument &d) { d["current_units"]["temperature_2m"] = "°F"; }));

  // Missing values that are not essential stay missing, also with a shorter list.
  CHECK(parse(parseOpenMeteoForecast, changed(good, [](JsonDocument &d) {
          for (const char *name : {"apparent_temperature", "relative_humidity_2m",
                                   "pressure_msl", "wind_speed_10m", "uv_index", "snowfall"})
            d["current"][name] = nullptr;
          d["current"]["weather_code"] = nullptr;
          d["hourly"].remove("precipitation_probability");
          d["hourly"]["relative_humidity_2m"].as<JsonArray>().remove(47);
          d["hourly"]["temperature_2m"][30] = nullptr;
          d["daily"]["precipitation_sum"][1] = nullptr;
        }), f) == FetchStatus::Ok);
  CHECK(std::isnan(f.current.feelsLike) && std::isnan(f.current.humidity));
  CHECK(std::isnan(f.current.pressure) && std::isnan(f.current.windSpeed));
  CHECK(std::isnan(f.current.uvIndex) && f.current.condition == Condition::Unknown);
  CHECK(f.current.rain == 0 && std::isnan(f.current.snowWater));
  CHECK(std::isnan(f.hours[3].precipitationProbability));
  CHECK(f.hourCount == 30); // the next ones would not be consecutive
  CHECK(std::isnan(f.days[1].rain));
  static owm_resp_onecall_t classic;
  toOneCall(f, classic);
  CHECK(classic.current.feels_like == 0 && std::isnan(classic.current.wind_speed));
  CHECK(classic.current.weather.id == 0);
  CHECK(classic.hourly[47].dt == f.hours[0].time + 47 * 3600);

  // Snow: 7 cm of fresh snow are 10 mm of water, included in the precipitation.
  CHECK(parse(parseOpenMeteoForecast, changed(good, [](JsonDocument &d) {
          d["daily"]["precipitation_sum"][0] = 12;
          d["daily"]["snowfall_sum"][0] = 7;
          d["current"]["temperature_2m"] = -12.5;
        }), f) == FetchStatus::Ok);
  CHECK(near(f.days[0].snowWater, 10) && near(f.days[0].rain, 2));
  toOneCall(f, classic);
  CHECK(near(classic.current.temp, 260.65) && near(classic.daily[0].snow, 10));

  // Weather codes: every documented one has a meaning, the others do not.
  int known = 0;
  for (int code = -1; code <= 100; ++code) known += fromWmo(code) != Condition::Unknown;
  CHECK(known == 28);
  CHECK(fromWmo(45) == Condition::Fog && fromWmo(67) == Condition::FreezingRain);
  CHECK(fromWmo(99) == Condition::Hail && fromWmo(4) == Condition::Unknown);

  // Air quality.
  AirData air;
  CHECK(parse(parseOpenMeteoAir, goodAir, air) == FetchStatus::Ok);
  CHECK(air.hourCount == 24 && near(air.hours[23].pm2_5, 39.1) && near(air.hours[23].o3, 3));
  owm_resp_air_pollution_t classicAir;
  toAirPollution(air, classicAir);
  const AirQuality index = airQuality(classicAir, AirScale::Eaqi);
  CHECK(index.available && index.value == 3); // PM2.5 39.1 and NO2 58.4: moderate
  air.received = 7;
  CHECK(parse(parseOpenMeteoAir, goodAir.substr(0, 900), air) == FetchStatus::Incomplete);
  CHECK(parse(parseOpenMeteoAir, changed(goodAir, [](JsonDocument &d) {
          for (JsonPair list : d["hourly"].as<JsonObject>())
            if (list.key() != "time") list.value()[23] = nullptr;
        }), air) == FetchStatus::Incomplete);
  CHECK(air.received == 7);

  // The exchange format keeps every value, also the missing ones.
  f.current.uvIndex = NAN;
  f.received = 1798139700;
  JsonDocument doc;
  toJson(f, doc["forecast"].to<JsonObject>());
  toJson(air, doc["air"].to<JsonObject>());
  std::string text, again;
  serializeJson(doc, text);
  JsonDocument read, copy;
  deserializeJson(read, text);
  static Forecast second;
  AirData secondAir;
  CHECK(fromJson(read["forecast"], second) && fromJson(read["air"], secondAir));
  CHECK(std::isnan(second.current.uvIndex) && second.hourCount == f.hourCount);
  toJson(second, copy["forecast"].to<JsonObject>());
  toJson(secondAir, copy["air"].to<JsonObject>());
  serializeJson(copy, again);
  CHECK(text == again);

  // OpenWeatherMap, from the demonstration data: to neutral and back.
  Scenario scenario;
  CHECK(loadScenario(directory + "/scenarios/frost.json", directory + "/build/weather",
                     scenario));
  fromOneCall(scenarioForecast(), 5, second);
  CHECK(isComplete(second) && second.source == Provider::OpenWeatherMap);
  CHECK(near(second.current.temperature, scenarioForecast().current.temp - 273.15f));
  toOneCall(second, classic);
  bool same = true;
  for (int i = 0; i < OWM_NUM_HOURLY; ++i)
  {
    const owm_hourly_t &a = scenarioForecast().hourly[i], &b = classic.hourly[i];
    same = same && a.dt == b.dt && near(a.temp, b.temp) && a.humidity == b.humidity &&
           near(a.pop, b.pop);
  }
  CHECK(same);
  owm_resp_onecall_t incomplete = scenarioForecast();
  incomplete.current.humidity = 0;
  fromOneCall(incomplete, 5, second);
  CHECK(std::isnan(second.current.humidity));
  fromAirPollution(scenarioAir(), 5, secondAir);
  toAirPollution(secondAir, classicAir);
  CHECK(airQuality(classicAir, AirScale::Eaqi).value ==
        airQuality(scenarioAir(), AirScale::Eaqi).value);
  CHECK(airQuality(classicAir, AirScale::Caqi).value ==
        airQuality(scenarioAir(), AirScale::Caqi).value);

  printf("weather tests: %d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
