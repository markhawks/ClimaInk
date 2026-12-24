// SPDX-License-Identifier: GPL-3.0-or-later
// ClimaInk Dashboard, 800x480, one bit per pixel. See docs/UI_DESIGN.md.
//
// It only draws the data it receives: no measurements, no downloads, no global display.
#pragma once
#include <cmath>
#include "air_quality.h"
#include "api_response.h"
#include "graphics.h"
#include "texts.h"

namespace climaink
{

enum class Units { Metric, Imperial };

// Choices of the user, each independent of the others. In the future from the web server.
struct Settings
{
  Units units = Units::Metric;
  AirScale airScale = AirScale::Eaqi;
  // Names next to the icons and title of the graph. Without them, icons and values only.
  bool descriptiveLabels = false;
};

enum class Freshness { Current, Old, Offline };
enum class Comfort { Unknown, Comfortable, Dry, Humid, Cold, Hot };
enum class Trend { Unknown, Rising, Steady, Falling };
enum class Power { Unknown, Usb, Battery };
enum class Charge { Unknown, Charging, Charged, Discharging };
enum class Wifi { Connected, Disconnected, Disabled };
enum class Link { Good, Fair, Weak, Offline };

constexpr int UNKNOWN_PERCENT = -1;

// Limits of docs/UI_DESIGN.md. Ages and intervals in seconds.
Freshness sensorFreshness(int64_t age, int64_t interval);
Freshness forecastFreshness(int64_t age, int64_t interval);
Freshness airFreshness(int64_t age, int64_t interval);

Comfort comfortOf(float temperature, float humidity); // Celsius, %

// Values are always metric: conversions happen only when drawing.
struct DashboardData
{
  String place; // chosen by the user, empty = not configured
  int64_t now = 0; // date and time of this update, 0 = unknown

  struct Climate
  {
    Freshness freshness = Freshness::Offline;
    int64_t age = 0;
    float temperature = NAN; // Celsius
    float humidity = NAN;
  } outdoor, indoor;

  float pressure = NAN; // hPa, at sea level, from the local sensor
  Trend trend = Trend::Unknown;

  Freshness forecastState = Freshness::Offline;
  int64_t forecastAge = 0;
  const owm_resp_onecall_t *forecast = nullptr;
  String forecastProblem; // reason, if offline
  const char *provider = ""; // short attribution, required by the licence
  bool officialAlerts = true; // false: no service of alerts, which is not "no alerts"

  Freshness airState = Freshness::Offline;
  const owm_resp_air_pollution_t *air = nullptr;

  bool frost = false;
  float frostTemperature = NAN;
  int64_t frostTime = 0;

  Power power = Power::Unknown;
  int battery = UNKNOWN_PERCENT;
  Charge charge = Charge::Unknown;
  Wifi wifi = Wifi::Disconnected;
  int rssi = 0;
  Link link = Link::Offline;
  int outdoorBattery = UNKNOWN_PERCENT;

  int screen = 1, screens = 1;
};

void drawDashboard(Graphics &g, const DashboardData &data, const Texts &texts,
                   const Settings &settings);

}
