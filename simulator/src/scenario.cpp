// SPDX-License-Identifier: GPL-3.0-or-later
// The drawing sequences are the ones in platformio/src/main.cpp: keep them aligned.
#include "scenario.h"
#include <SPI.h>
#include <png.h>
#include <fstream>
#include "_locale.h"
#include "api_response.h"
#include "config.h"
#include "display_utils.h"
#include "icons/icons_196x196.h"
#include "renderer.h"
#include "weather_json.h"

static owm_resp_onecall_t onecall;
static owm_resp_air_pollution_t airPollution;
static int64_t received = 0;
static climaink::Provider provider = climaink::Provider::None;

bool savePng(const std::string &path, const std::vector<uint8_t> &pixels)
{
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  image.width = Uc8179::WIDTH;
  image.height = Uc8179::HEIGHT;
  image.format = PNG_FORMAT_GRAY;
  const bool ok = png_image_write_to_file(&image, path.c_str(), 0, pixels.data(), 0,
                                          nullptr);
  if (!ok) fprintf(stderr, "Cannot write %s\n", path.c_str());
  return ok;
}

bool savePng(const std::string &path, const Uc8179::Image &image)
{
  std::vector<uint8_t> pixels(Uc8179::WIDTH * Uc8179::HEIGHT);
  for (size_t i = 0; i < pixels.size(); ++i)
  {
    pixels[i] = image[i / 8] & (0x80 >> (i % 8)) ? 255 : 0;
  }
  return savePng(path, pixels);
}

static bool readPng(const char *path, std::vector<uint8_t> &pixels)
{
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  if (!png_image_begin_read_from_file(&image, path)) return false;
  image.format = PNG_FORMAT_GRAY;
  if (image.width != Uc8179::WIDTH || image.height != Uc8179::HEIGHT)
  {
    png_image_free(&image);
    return false;
  }
  pixels.resize(PNG_IMAGE_SIZE(image));
  return png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr);
}

// Compares pixels, not files: the PNG compression depends on the system.
// In the differences image: black = different, gray = drawn in the expected one.
int comparePng(const char *path, const char *expectedPath, const char *diffPath)
{
  std::vector<uint8_t> actual, expected;
  if (!readPng(path, actual) || !readPng(expectedPath, expected))
  {
    printf("cannot read the images\n");
    return 2;
  }
  int different = 0;
  std::vector<uint8_t> diff(actual.size());
  for (size_t i = 0; i < actual.size(); ++i)
  {
    const bool same = actual[i] == expected[i];
    different += !same;
    diff[i] = !same ? 0 : expected[i] ? 255 : 200;
  }
  printf("%d pixels different\n", different);
  if (!different) return 0;
  savePng(diffPath, diff);
  return 1;
}

static bool loadWeather(const std::string &directory)
{
  WiFiClient forecast((directory + "/onecall.json").c_str());
  WiFiClient air((directory + "/air_pollution.json").c_str());
  if (!forecast.isOpen() || !air.isOpen())
  {
    fprintf(stderr, "Weather files not found in %s\n", directory.c_str());
    return false;
  }
  onecall = {}; // the lists would keep the previous scenario
  airPollution = {};
  DeserializationError error = deserializeOneCall(forecast, onecall);
  if (!error) error = deserializeAirQuality(air, airPollution);
  if (error) fprintf(stderr, "Invalid weather data: %s\n", error.c_str());
  received = onecall.current.dt;
  provider = climaink::Provider::None;
  return !error;
}

// Neutral data, converted as the firmware does.
static bool loadBoard(JsonVariantConst board)
{
  climaink::Forecast forecast;
  climaink::AirData air;
  if (!climaink::fromJson(board["forecast"], forecast))
  {
    fprintf(stderr, "Incomplete data of the board\n");
    return false;
  }
  climaink::fromJson(board["air"], air); // can be missing
  climaink::toOneCall(forecast, onecall);
  climaink::toAirPollution(air, airPollution);
  received = forecast.received;
  provider = forecast.source;
  return true;
}

static void drawDashboard(time_t now, JsonVariantConst indoor, const String &status,
                          int rssi)
{
  const float inTemp = indoor["temperature"] | NAN;
  const float inHumidity = indoor["humidity"] | NAN;
  tm timeInfo = *localtime(&now);
  String refreshTimeStr, dateStr;
  getRefreshTimeStr(refreshTimeStr, true, &timeInfo);
  getDateStr(dateStr, &timeInfo);
  do
  {
    drawCurrentConditions(onecall.current, onecall.daily[0], airPollution,
                          inTemp, inHumidity);
    drawOutlookGraph(onecall.hourly, onecall.daily, timeInfo);
    drawForecast(onecall.daily, timeInfo);
    drawLocationDate(CITY_STRING, dateStr);
#if DISPLAY_ALERTS
    drawAlerts(onecall.alerts, CITY_STRING, dateStr);
#endif
    drawStatusBar(status, refreshTimeStr, rssi, UINT32_MAX);
  } while (display.nextPage());
}

static bool drawErrorScreen(JsonVariantConst error)
{
  const std::string type = error["type"] | "";
  const int status = error["status"] | 0;
  const uint8_t *icon;
  String line1, line2;
  if (type == "network" || type == "wifi")
  {
    icon = wifi_x_196x196;
    line1 = type == "network" ? TXT_NETWORK_NOT_AVAILABLE : TXT_WIFI_CONNECTION_FAILED;
  }
  else if (type == "time")
  {
    icon = wi_time_4_196x196;
    line1 = TXT_TIME_SYNCHRONIZATION_FAILED;
  }
  else if (type == "onecall" || type == "air_pollution")
  {
    icon = wi_cloud_down_196x196;
    line1 = type == "onecall" ? "One Call " + OWM_ONECALL_VERSION + " API"
                              : String("Air Pollution API");
    line2 = String(status, DEC) + ": " + getHttpResponsePhrase(status);
  }
  else
  {
    fprintf(stderr, "Unknown error type\n");
    return false;
  }
  do
  {
    drawError(icon, line1, line2);
  } while (display.nextPage());
  return true;
}

bool loadScenario(const std::string &path, const std::string &weatherDirectory,
                  Scenario &scenario)
{
  std::ifstream input(path);
  if (DeserializationError error = deserializeJson(scenario.data, input))
  {
    fprintf(stderr, "Invalid scenario %s: %s\n", path.c_str(), error.c_str());
    return false;
  }
  scenario.name = path.substr(path.find_last_of("/\\") + 1);
  scenario.name.erase(scenario.name.rfind('.'));
  if (scenario.isBoard()) return loadBoard(scenario.data["board"]);
  // The original error screens need no data, the ClimaInk Dashboard does.
  const std::string weather = scenario.data["weather"] | "normal";
  return loadWeather(weatherDirectory + "/" + weather);
}

const owm_resp_onecall_t &scenarioForecast() { return onecall; }
const owm_resp_air_pollution_t &scenarioAir() { return airPollution; }
int64_t scenarioReceived() { return received; }
climaink::Provider scenarioProvider() { return provider; }

bool drawClassic(const Scenario &scenario, bool changed)
{
  if (scenario.isError()) return drawErrorScreen(scenario.data["error"]);
  const JsonVariantConst partial = scenario.data["partial"];
  changed = changed && !partial.isNull();
  time_t now = received + (scenario.data["now_offset_s"] | 0);
  if (changed) now += partial["after_s"] | 0;
  const String status = scenario.data["status"] | "";
  drawDashboard(now, changed ? partial["indoor"] : JsonVariantConst(scenario.data["indoor"]),
                status, scenario.data["rssi"] | -55);
  return true;
}

bool playClassic(const Scenario &scenario, bool &leftOn)
{
  initDisplay();
  if (!drawClassic(scenario, false)) return false;
  leftOn = controller.powered();
  const JsonVariantConst partial = scenario.data["partial"];
  if (scenario.isError() || partial.isNull()) return true;

  const std::string misuse = partial["misuse"] | "";
  if (misuse == "lost_image")
  {
    display.hibernate();
    display.init(0, false, 2, false);
  }
  display.setPartialWindow(0, 0, DISP_WIDTH, DISP_HEIGHT);
  display.firstPage();
  drawClassic(scenario, true);
  // The library does not power off the panel after a partial refresh.
  if (misuse != "left_on") display.powerOff();
  leftOn = leftOn || controller.powered();
  return true;
}
