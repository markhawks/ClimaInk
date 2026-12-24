// SPDX-License-Identifier: GPL-3.0-or-later
// Tests of the firmware functions with damaged answers and with a missing display.
//
//   climaink-firmware-test <simulator directory>
#include <filesystem>
#include <fstream>
#include <functional>
#include "api_response.h"
#include "config.h"
#include "display_utils.h"
#include "renderer.h"
#include "scenario.h"

extern bool busyStuck;

static int failures = 0;
static owm_resp_onecall_t onecall;
static owm_resp_air_pollution_t air;
static std::string directory, file;

static void check(bool ok, const char *what)
{
  if (!ok) printf("FAILED   firmware: %s\n", what);
  failures += !ok;
}
#define CHECK(condition) check(condition, #condition)

// Parses a weather file after a change. Air pollution if the name says so.
static DeserializationError parse(const std::string &name,
                                  const std::function<void(JsonDocument &)> &change)
{
  JsonDocument doc;
  std::ifstream input(directory + "/build/weather/" + name);
  deserializeJson(doc, input);
  change(doc);
  std::ofstream output(file);
  serializeJson(doc, output);
  output.close();
  WiFiClient client(file.c_str());
  return name.find("air") == std::string::npos ? deserializeOneCall(client, onecall)
                                               : deserializeAirQuality(client, air);
}

int main(int argc, char **argv)
{
  if (argc != 2) return 2;
  directory = argv[1];
  file = directory + "/build/test_firmware.json";
  Serial.enabled = false;
  using Error = DeserializationError;
  const std::string weather = "frost/onecall.json", pollution = "normal/air_pollution.json";

  // Complete answers. A second download replaces the warnings.
  const auto nothing = [](JsonDocument &) {};
  CHECK(!parse(weather, nothing));
  const size_t alerts = onecall.alerts.size();
  CHECK(alerts > 0);
  CHECK(!parse(weather, nothing) && onecall.alerts.size() == alerts);
  CHECK(!parse(weather, [](JsonDocument &d) { d.remove("alerts"); }));
  CHECK(onecall.alerts.empty());
  CHECK(!parse(pollution, nothing));

  // Without an essential value the answer is incomplete, never 0 K.
  CHECK(parse(weather, [](JsonDocument &d) { d.remove("current"); }) == Error::IncompleteInput);
  CHECK(parse(weather, [](JsonDocument &d) { d["current"].remove("temp"); }) ==
        Error::IncompleteInput);
  CHECK(parse(weather, [](JsonDocument &d) { d.remove("hourly"); }) == Error::IncompleteInput);
  CHECK(parse(weather, [](JsonDocument &d) { d["hourly"][7].remove("temp"); }) ==
        Error::IncompleteInput);
  CHECK(parse(weather, [](JsonDocument &d) { d["hourly"][7]["temp"] = nullptr; }) ==
        Error::IncompleteInput);
  CHECK(parse(weather, [](JsonDocument &d) { d["daily"][2]["temp"].remove("max"); }) ==
        Error::IncompleteInput);
  CHECK(parse(weather, [](JsonDocument &d) {
          while (d["daily"].size() > 4) d["daily"].remove(4);
        }) == Error::IncompleteInput);
  CHECK(parse(pollution, [](JsonDocument &d) { d.remove("list"); }) == Error::IncompleteInput);

  // Rain, snow, gusts and visibility can be absent in a valid answer.
  CHECK(!parse(weather, [](JsonDocument &d) {
    for (const char *name : {"wind_gust", "visibility", "rain", "snow"})
    {
      d["current"].remove(name);
      for (JsonObject hour : d["hourly"].as<JsonArray>()) hour.remove(name);
      for (JsonObject day : d["daily"].as<JsonArray>()) day.remove(name);
    }
  }));

  // Display missing: every wait on BUSY ends at the driver limit of 10 seconds.
  busyStuck = true;
  const unsigned long start = millis();
  initDisplay();
  do drawError(getCurrentConditionsBitmap196(onecall.current, onecall.daily[0]), "Test", "");
  while (display.nextPage());
  powerOffDisplay();
  busyStuck = false;
  const unsigned long elapsed = millis() - start;
  printf("display missing: %lu s of simulated time\n", elapsed / 1000);
  CHECK(elapsed >= 10000 && elapsed <= 60000);

  std::error_code error;
  std::filesystem::remove(file, error);
  printf("firmware tests: %d failed\n", failures);
  return failures ? 1 : 0;
}
