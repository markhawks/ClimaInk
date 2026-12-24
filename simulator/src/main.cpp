// SPDX-License-Identifier: GPL-3.0-or-later
// Draws the original dashboard with the firmware renderer and saves it as PNG.
//
//   climaink-sim <scenario directory> <output.png> [<output after partial.png>]
//
// The drawing sequence is the one in platformio/src/main.cpp: keep them aligned.
#include <Arduino.h>
#include <SPI.h>
#include <png.h>
#include "_locale.h"
#include "api_response.h"
#include "config.h"
#include "display_utils.h"
#include "renderer.h"
#include "uc8179.h"

static owm_resp_onecall_t onecall;
static owm_resp_air_pollution_t airPollution;

static bool savePng(const char *path)
{
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  image.width = Uc8179::WIDTH;
  image.height = Uc8179::HEIGHT;
  image.format = PNG_FORMAT_GRAY;
  std::vector<uint8_t> pixels(Uc8179::WIDTH * Uc8179::HEIGHT);
  for (size_t i = 0; i < pixels.size(); ++i)
  {
    pixels[i] = controller.panel()[i / 8] & (0x80 >> (i % 8)) ? 255 : 0;
  }
  return png_image_write_to_file(&image, path, 0, pixels.data(), 0, nullptr);
}

static bool load(const std::string &directory)
{
  WiFiClient forecast((directory + "/onecall.json").c_str());
  WiFiClient air((directory + "/air_pollution.json").c_str());
  if (!forecast.isOpen() || !air.isOpen())
  {
    fprintf(stderr, "Scenario files not found in %s\n", directory.c_str());
    return false;
  }
  DeserializationError error = deserializeOneCall(forecast, onecall);
  if (!error) error = deserializeAirQuality(air, airPollution);
  if (error) fprintf(stderr, "Invalid JSON: %s\n", error.c_str());
  return !error;
}

static void drawDashboard(time_t now, float inTemp, float inHumidity)
{
  tm timeInfo = *localtime(&now);
  String refreshTimeStr, dateStr, statusStr;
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
    drawStatusBar(statusStr, refreshTimeStr, -55, UINT32_MAX);
  } while (display.nextPage());
}

int main(int argc, char **argv)
{
  if (argc < 3)
  {
    fprintf(stderr, "Usage: %s <scenario> <output.png> [<partial.png>]\n", argv[0]);
    return 2;
  }
  setenv("TZ", TIMEZONE, 1);
  tzset();
  if (!load(argv[1])) return 1;
  const time_t now = onecall.current.dt;

  initDisplay();
  drawDashboard(now, 20.6f, 48.0f);
  bool saved = savePng(argv[2]);
  bool leftOn = controller.powered();

  if (argc > 3)
  {
    // Same screen five minutes later, with a different indoor temperature.
    display.setPartialWindow(0, 0, DISP_WIDTH, DISP_HEIGHT);
    display.firstPage();
    drawDashboard(now + 300, 21.3f, 47.0f);
    display.powerOff(); // the library does not do it after a partial refresh
    saved = savePng(argv[3]) && saved;
    leftOn = leftOn || controller.powered();
  }
  powerOffDisplay();

  for (const auto &e : controller.events())
  {
    printf("%-8s refresh at %5u ms, %6d pixels changed", Uc8179::name(e.type),
           e.atMs, e.changedPixels);
    if (e.changedPixels) printf(", area (%d,%d)-(%d,%d)", e.x0, e.y0, e.x1, e.y1);
    printf("\n");
  }
  for (const auto &text : controller.problems())
    printf("PROBLEM: %s\n", text.c_str());
  if (leftOn) printf("PROBLEM: panel left powered on after a refresh\n");
  if (!saved) fprintf(stderr, "Cannot write the PNG file\n");
  return saved && !leftOn && controller.problems().empty() ? 0 : 1;
}
