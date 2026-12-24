// SPDX-License-Identifier: GPL-3.0-or-later
// Draws a scenario with the firmware renderer and saves what the panel shows.
//
//   climaink-sim <scenario.json> <weather directory> <output directory>
//   climaink-sim --compare <image.png> <expected.png> <differences.png>
//
// The drawing sequences are the ones in platformio/src/main.cpp: keep them aligned.
#include <Arduino.h>
#include <SPI.h>
#include <png.h>
#include <fstream>
#include "_locale.h"
#include "api_response.h"
#include "config.h"
#include "display_utils.h"
#include "icons/icons_196x196.h"
#include "renderer.h"
#include "uc8179.h"

static owm_resp_onecall_t onecall;
static owm_resp_air_pollution_t airPollution;

static bool savePng(const std::string &path, const std::vector<uint8_t> &pixels)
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

static bool savePanel(const std::string &path)
{
  std::vector<uint8_t> pixels(Uc8179::WIDTH * Uc8179::HEIGHT);
  for (size_t i = 0; i < pixels.size(); ++i)
  {
    pixels[i] = controller.panel()[i / 8] & (0x80 >> (i % 8)) ? 255 : 0;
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
static int compare(const char *path, const char *expectedPath, const char *diffPath)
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
  DeserializationError error = deserializeOneCall(forecast, onecall);
  if (!error) error = deserializeAirQuality(air, airPollution);
  if (error) fprintf(stderr, "Invalid weather data: %s\n", error.c_str());
  return !error;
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

int main(int argc, char **argv)
{
  if (argc == 5 && !strcmp(argv[1], "--compare"))
    return compare(argv[2], argv[3], argv[4]);
  if (argc != 4)
  {
    fprintf(stderr, "Usage: %s <scenario.json> <weather dir> <output dir>\n", argv[0]);
    return 2;
  }

  JsonDocument scenario;
  std::ifstream input(argv[1]);
  if (DeserializationError error = deserializeJson(scenario, input))
  {
    fprintf(stderr, "Invalid scenario %s: %s\n", argv[1], error.c_str());
    return 2;
  }
  std::string name = argv[1];
  name = name.substr(name.find_last_of('/') + 1);
  name = std::string(argv[3]) + "/" + name.substr(0, name.rfind('.'));

  setenv("TZ", TIMEZONE, 1);
  tzset();

  bool saved, leftOn;
  if (scenario["error"].is<JsonObjectConst>())
  {
    initDisplay();
    if (!drawErrorScreen(scenario["error"])) return 2;
    leftOn = controller.powered();
    saved = savePanel(name + ".png");
  }
  else
  {
    const std::string weather = scenario["weather"] | "";
    if (!loadWeather(std::string(argv[2]) + "/" + weather)) return 2;
    const time_t now = onecall.current.dt + (scenario["now_offset_s"] | 0);
    const String status = scenario["status"] | "";
    const int rssi = scenario["rssi"] | -55;
    const JsonVariantConst partial = scenario["partial"];

    initDisplay();
    drawDashboard(now, scenario["indoor"], status, rssi);
    leftOn = controller.powered();

    if (!partial.isNull())
    {
      const std::string misuse = partial["misuse"] | "";
      if (misuse == "lost_image")
      {
        display.hibernate();
        display.init(0, false, 2, false);
      }
      display.setPartialWindow(0, 0, DISP_WIDTH, DISP_HEIGHT);
      display.firstPage();
      drawDashboard(now + (partial["after_s"] | 0), partial["indoor"], status, rssi);
      // The library does not power off the panel after a partial refresh.
      if (misuse != "left_on") display.powerOff();
      leftOn = leftOn || controller.powered();
    }
    saved = savePanel(name + ".png");
  }
  powerOffDisplay();

  for (const auto &e : controller.events())
  {
    printf("refresh %s %d", Uc8179::name(e.type), e.changedPixels);
    if (e.changedPixels) printf(" (%d,%d)-(%d,%d)", e.x0, e.y0, e.x1, e.y1);
    printf("\n");
  }
  for (const auto &text : controller.problems())
    printf("problem %s\n", text.c_str());
  if (leftOn) printf("problem panel left powered on after a refresh\n");
  if (!saved) return 2;
  return leftOn || !controller.problems().empty() ? 1 : 0;
}
