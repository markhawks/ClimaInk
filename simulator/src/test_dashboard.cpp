// SPDX-License-Identifier: GPL-3.0-or-later
// Layout checks of the ClimaInk Dashboard, for all the scenarios and both unit systems: no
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

static void checkLayout(const DashboardData &data, Units units, const std::string &where)
{
  GFXcanvas1 canvas(800, 480);
  canvas.fillScreen(WHITE);
  std::vector<Box> boxes;
  Graphics graphics(canvas, &boxes);
  drawDashboard(graphics, data, textsEnGB(), units);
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
      checkLayout(data, units,
                  scenario.name + (units == Units::Metric ? ", metric" : ", imperial"));
      ++layouts;
    }
  }
  printf("dashboard tests: %d layouts, %d failed\n", layouts, failures);
  return failures ? 1 : 0;
}
