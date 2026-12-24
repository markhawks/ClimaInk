// SPDX-License-Identifier: GPL-3.0-or-later
// Checks of the ClimaInk Dashboard, for all the scenarios, units, scales and labels: no
// text or icon touches another, leaves the screen or is shortened.
//
//   climaink-dashboard-test <simulator directory>
#include <filesystem>
#include "climaink_data.h"
#include "config.h"

using namespace climaink;

static constexpr int GAP = 2; // free pixels between two elements

static int failures = 0;

static void fail(const std::string &where, const String &what)
{
  printf("FAILED   dashboard, %s: %s\n", where.c_str(), what.c_str());
  ++failures;
}

static void checkLayout(const DashboardData &data, const Settings &settings,
                        const std::string &where)
{
  GFXcanvas1 canvas(800, 480);
  canvas.fillScreen(WHITE);
  std::vector<Box> boxes;
  Graphics graphics(canvas, &boxes);
  drawDashboard(graphics, data, textsEnGB(), settings);
  if (graphics.truncated) fail(where, "a text is shortened");
  if (boxes.size() < 20) fail(where, "too few elements");
  for (size_t i = 0; i < boxes.size(); ++i)
  {
    const Box &a = boxes[i];
    if (a.x < 0 || a.y < 0 || a.x + a.w > 800 || a.y + a.h > 480)
      fail(where, "\"" + a.name + "\" is outside the screen");
    for (size_t j = i + 1; j < boxes.size(); ++j)
    {
      const Box &b = boxes[j];
      if (a.x < b.x + b.w + GAP && b.x < a.x + a.w + GAP && a.y < b.y + b.h + GAP &&
          b.y < a.y + a.h + GAP)
        fail(where, "\"" + a.name + "\" touches \"" + b.name + "\"");
    }
  }
}

int main(int argc, char **argv)
{
  if (argc != 2) return 2;
  setenv("TZ", TIMEZONE, 1);
  tzset();
  Serial.enabled = false;

  // Limits of docs/UI_DESIGN.md.
  if (sensorFreshness(899, 300) != Freshness::Current ||
      sensorFreshness(900, 300) != Freshness::Old ||
      sensorFreshness(1800, 300) != Freshness::Offline ||
      forecastFreshness(3599, 1800) != Freshness::Current ||
      forecastFreshness(3600, 1800) != Freshness::Old ||
      forecastFreshness(12 * 3600, 1800) != Freshness::Offline ||
      airFreshness(24 * 3600, 1800) != Freshness::Offline)
    fail("limits", "old or offline data");

  // Limits of each band, inclusive, and the worst pollutant.
  if (eaqiLevel(5, 15, 10, 60, 20) != 0 || eaqiLevel(5.4, 1, 1, 0, 0) != 1 ||
      eaqiLevel(15, 45, 25, 100, 40) != 1 || eaqiLevel(50, 120, 60, 120, 125) != 2 ||
      eaqiLevel(90, 195, 100, 160, 190) != 3 || eaqiLevel(140, 270, 150, 180, 275) != 4 ||
      eaqiLevel(1, 1, 1, 181, 0) != 5 || eaqiLevel(1, 1, 61, 0, 0) != 3)
    fail("EAQI", "wrong level");
  if (comfortOf(20.6, 48) != Comfort::Comfortable || comfortOf(17.9, 80) != Comfort::Cold ||
      comfortOf(26.1, 20) != Comfort::Hot || comfortOf(21, 29) != Comfort::Dry ||
      comfortOf(21, 61) != Comfort::Humid || comfortOf(21, NAN) != Comfort::Unknown)
    fail("comfort", "wrong level");

  const std::string directory = argv[1];
  int layouts = 0;
  for (const auto &entry : std::filesystem::directory_iterator(directory + "/scenarios"))
  {
    if (entry.path().extension() != ".json") continue;
    Scenario scenario;
    if (!loadScenario(entry.path().string(), directory + "/build/weather", scenario))
    {
      fail(entry.path().string(), "cannot load");
      continue;
    }
    DashboardData data = dashboardData(scenario, true);
    data.screens = 4;
    for (const Units units : {Units::Metric, Units::Imperial})
    {
      for (const AirScale scale : {AirScale::Eaqi, AirScale::Caqi})
      {
        for (const bool labels : {false, true})
        {
          checkLayout(data, {units, scale, labels},
                      scenario.name + (units == Units::Metric ? ", metric" : ", imperial") +
                          (labels ? ", labels" : ""));
          ++layouts;
        }
      }
    }
    // With the name of the provider and without a service of official alerts.
    DashboardData named = data;
    named.officialAlerts = false;
    for (const Provider provider : {Provider::OpenMeteo, Provider::OpenWeatherMap})
      for (const Units units : {Units::Metric, Units::Imperial})
        for (const bool labels : {false, true})
        {
          named.provider = providerName(provider);
          checkLayout(named, {units, AirScale::Eaqi, labels},
                      scenario.name + ", " + named.provider + (labels ? ", labels" : ""));
          ++layouts;
        }
    // Longest date, with the place of this scenario.
    data.now = 1790755200; // Wednesday 30 September 2026
    data.forecastState = Freshness::Offline;
    data.forecastProblem = "Forecast too old";
    checkLayout(data, {}, scenario.name + ", long date");
    ++layouts;
    if (scenario.name == "partial_data" && airQuality(*data.air, AirScale::Eaqi).available)
      fail(scenario.name, "index calculated without PM2.5");
  }
  printf("dashboard tests: %d layouts, %d failed\n", layouts, failures);
  return failures ? 1 : 0;
}
