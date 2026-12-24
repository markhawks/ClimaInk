// SPDX-License-Identifier: GPL-3.0-or-later
#include "climaink_data.h"
#include "config.h"

using namespace climaink;

// USB profile: see docs/ARCHITECTURE.md.
static constexpr int64_t SENSOR_INTERVAL = 5 * 60;
static constexpr int64_t FORECAST_INTERVAL = 30 * 60;

static DashboardData::Climate climateOf(JsonVariantConst values)
{
  DashboardData::Climate climate;
  if (values.isNull()) return climate;
  climate.age = (values["age_min"] | 0) * 60;
  climate.freshness = sensorFreshness(climate.age, SENSOR_INTERVAL);
  climate.temperature = values["temperature"] | NAN;
  climate.humidity = values["humidity"] | NAN;
  return climate;
}

// Preview only: the lowest temperature forecast in the next 24 hours, if it is 0 °C or
// less. The real calculation, with configurable thresholds, belongs to M5.
static void previewFrost(DashboardData &data)
{
  for (const owm_hourly_t &hour : data.forecast->hourly)
  {
    const float celsius = hour.temp - 273.15f;
    if (hour.dt < data.now || hour.dt > data.now + 24 * 3600 || celsius > 0) continue;
    if (data.frost && celsius >= data.frostTemperature) continue;
    data.frost = true;
    data.frostTemperature = celsius;
    data.frostTime = hour.dt;
  }
}

DashboardData dashboardData(const Scenario &scenario, bool changed)
{
  const JsonVariantConst extra = scenario.data["climaink"];
  const JsonVariantConst partial = scenario.data["partial"];
  const std::string error = scenario.data["error"]["type"] | "";
  const int status = scenario.data["error"]["status"] | 0;
  changed = changed && !partial.isNull();

  DashboardData data;
  data.place = extra["place"] | "Demo Town (DT)";

  const owm_resp_onecall_t &forecast = scenarioForecast();
  const int64_t received = scenarioReceived();
  if (error != "time")
    data.now = received + (scenario.data["now_offset_s"] | 0) +
               (changed ? partial["after_s"] | 0 : 0);

  if (error == "network" || error == "wifi") data.forecastProblem = "Wi-Fi not connected";
  else if (error == "time") data.forecastProblem = "Time not synchronised";
  else if (error == "onecall" && status < 0)
    data.forecastProblem = "The weather service does not answer";
  else if (error == "onecall")
    data.forecastProblem = "Weather service error " + String(status);
  else
  {
    data.forecast = &forecast;
    data.provider = providerName(scenarioProvider());
    data.officialAlerts = !scenario.isBoard(); // not part of the neutral data yet
    data.forecastAge = data.now - received;
    data.forecastState = forecastFreshness(data.forecastAge, FORECAST_INTERVAL);
    if (data.forecastState == Freshness::Offline) data.forecastProblem = "Forecast too old";
    else previewFrost(data);
    if (error != "air_pollution")
    {
      data.air = &scenarioAir();
      const int hour = lastAirHour(*data.air);
      if (hour >= 0)
        data.airState = airFreshness(data.now - data.air->dt[hour], FORECAST_INTERVAL);
    }
  }

  // Error scenarios have no sensor values, because the original screen does not show them.
  JsonDocument defaults;
  deserializeJson(defaults, R"({"indoor": {"temperature": 20.6, "humidity": 48},
                                "outdoor": {"temperature": 3.8, "humidity": 74}})");
  JsonVariantConst indoor = defaults["indoor"];
  if (changed) indoor = partial["indoor"];
  else if (scenario.data["indoor"].is<JsonObjectConst>() || error.empty())
    indoor = scenario.data["indoor"];
  data.indoor = climateOf(indoor);
  data.outdoor = climateOf(extra["outdoor"].isNull() ? JsonVariantConst(defaults["outdoor"])
                                                     : extra["outdoor"]);
  data.pressure = extra["pressure"] | 1018.f;
  const std::string trend = extra["trend"] | "rising";
  data.trend = trend == "rising"    ? Trend::Rising
               : trend == "steady"  ? Trend::Steady
               : trend == "falling" ? Trend::Falling
                                    : Trend::Unknown;

  const std::string power = extra["power"] | "usb";
  data.power = power == "usb"       ? Power::Usb
               : power == "battery" ? Power::Battery
                                    : Power::Unknown;
  data.battery = extra["battery"] | 80;
  const std::string charge = extra["charge"] | "charging";
  data.charge = charge == "charging"      ? Charge::Charging
                : charge == "charged"     ? Charge::Charged
                : charge == "discharging" ? Charge::Discharging
                                          : Charge::Unknown;
  data.rssi = scenario.data["rssi"] | -55;
  const std::string wifi =
      extra["wifi"] | (error == "network" || error == "wifi" ? "disconnected" : "connected");
  data.wifi = wifi == "connected"  ? Wifi::Connected
              : wifi == "disabled" ? Wifi::Disabled
                                   : Wifi::Disconnected;
  const std::string link = extra["link"] | "good";
  data.link = data.outdoor.freshness == Freshness::Offline ? Link::Offline
              : link == "good"                             ? Link::Good
              : link == "fair"                             ? Link::Fair
                                                           : Link::Weak;
  data.outdoorBattery = extra["outdoor_battery"] | 65;
  return data;
}
