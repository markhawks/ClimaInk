// SPDX-License-Identifier: GPL-3.0-or-later
// ClimaInk headless test: temporary bench program for a board without display and sensor.
//
// It replaces src/main.cpp only in the environment freenove_esp32s3_n16r8_headless. It
// downloads from Open-Meteo, compares OpenWeatherMap if it answers, and calls the drawing
// functions of the firmware. It prints the data and never enters deep sleep.
//
// The firmware functions print the network name, the local address and the coordinates:
// record the log with headless/monitor.py, which hides them.
#include <Arduino.h>
#include <Adafruit_BME280.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_sntp.h>
#include "_locale.h"
#include "client_utils.h"
#include "config.h"
#include "display_utils.h"
#include "renderer.h"
#include "weather_json.h"
#include "weather_providers.h"

static constexpr uint32_t CYCLE_MS = 5 * 60 * 1000;
static constexpr uint32_t MEMORY_MS = 30 * 1000;
// Then only the memory is monitored: a forgotten board must not use the daily API calls.
static constexpr int MAX_CYCLES = 12;
// Saved in NVS, so it also limits repeated restarts. Each cycle makes two requests to
// Open-Meteo, cost about 5, three times if they fail: at most 300 a day of the 10000 free
// ones. OpenWeatherMap is called only in the first cycle after a start.
static constexpr int MAX_DAILY_CYCLES = 20;

// Self-signed certificate made for this test, its key was never saved. The weather service
// is not signed by it, so the connection must be refused.
static const char WRONG_CA[] = R"CERT(
-----BEGIN CERTIFICATE-----
MIIBlzCCAT2gAwIBAgIUfWC8wQBCRB8kMfrECPRbEtNyBQ0wCgYIKoZIzj0EAwIw
ITEfMB0GA1UEAwwWQ2xpbWFJbmsgd3JvbmcgdGVzdCBDQTAeFw0yNjEyMjQxNzU5
MjZaFw00NjEyMTkxNzU5MjZaMCExHzAdBgNVBAMMFkNsaW1hSW5rIHdyb25nIHRl
c3QgQ0EwWTATBgcqhkjOPQIBBggqhkjOPQMBBwNCAAQu2l8bGQKxOOgnCaSrCvFb
4vDMmWfFJi7RDBib27NKTU7db9eMfyWmPaBy2Rzea/APyoeQ8BfYYG8vqjEyPmaT
o1MwUTAdBgNVHQ4EFgQU2eQVKOBboan+SlPJuUFmMfzUVzcwHwYDVR0jBBgwFoAU
2eQVKOBboan+SlPJuUFmMfzUVzcwDwYDVR0TAQH/BAUwAwEB/zAKBggqhkjOPQQD
AgNIADBFAiAnTGriTMgJpWifAIJWYafkafXtDJ+0MXQ9edwleptWtwIhAP3+E5r8
5n3N3v3m86UViX9aKK1JreJspmtb5gmktcbR
-----END CERTIFICATE-----
)CERT";

using namespace climaink;

// Too large for the stack.
static Forecast forecast, otherForecast;
static AirData air, otherAir;
static owm_resp_onecall_t drawn; // for the original drawing functions
static owm_resp_air_pollution_t drawnAir;
static OpenMeteo openMeteo;
static OpenWeatherMap openWeatherMap;
static int cycle = 0, passed = 0, failed = 0;
static uint32_t lastCycle = 0, lastMemory = 0;
static bool downloads = true; // false after a refusal: insisting is useless

static void result(bool ok, const char *name, const String &detail = "")
{
  ++(ok ? passed : failed);
  Serial.printf("[%s] %s%s%s\n", ok ? "PASS" : "FAIL", name, detail.length() ? ": " : "",
                detail.c_str());
}

static void printMemory()
{
  Serial.printf("[MEM] up %lu s, internal free %u, lowest %u, largest block %u, "
                "PSRAM free %u, stack never used %u, integrity %s\n",
                millis() / 1000, heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), ESP.getFreePsram(),
                uxTaskGetStackHighWaterMark(nullptr),
                heap_caps_check_integrity_all(true) ? "ok" : "ERROR");
}

static String clockText(int64_t time, const char *format)
{
  const time_t t = time;
  tm local;
  localtime_r(&t, &local);
  char text[32];
  strftime(text, sizeof(text), format, &local);
  return text;
}

static String shown(float value, const char *unit, int decimals = 0)
{
  return std::isnan(value) ? String("missing") : String(value, decimals) + unit;
}

static void printForecast(const Forecast &f)
{
  const Conditions &now = f.current;
  const char *const name = providerName(f.source);
  Serial.printf("--- PROVIDER DATA: %s, forecast model, not measured here ---\n", name);
  Serial.printf("[PROVIDER] now, %s: %s, feels like %s, humidity %s, pressure %s at sea level\n",
                clockText(now.time, "%d/%m %H:%M").c_str(),
                shown(now.temperature, " C", 1).c_str(), shown(now.feelsLike, " C", 1).c_str(),
                shown(now.humidity, "%").c_str(), shown(now.pressure, " hPa", 1).c_str());
  Serial.printf("[PROVIDER] wind %s from %s, gusts %s, clouds %s, UV %s, visibility %s, "
                "rain %s, snow %s, %s\n",
                shown(now.windSpeed * 3.6f, " km/h").c_str(),
                shown(now.windDirection, " deg").c_str(),
                shown(now.windGust * 3.6f, " km/h").c_str(), shown(now.clouds, "%").c_str(),
                shown(now.uvIndex, "", 1).c_str(), shown(now.visibility, " m").c_str(),
                shown(now.rain, " mm", 1).c_str(), shown(now.snowWater, " mm", 1).c_str(),
                conditionName(now.condition));
  Serial.printf("[PROVIDER] %d hours, %d days. Sunrise %s, sunset %s\n", f.hourCount,
                f.dayCount, clockText(f.days[0].sunrise, "%H:%M").c_str(),
                clockText(f.days[0].sunset, "%H:%M").c_str());
  for (int i = 0; i < 12; ++i)
  {
    const Conditions &h = f.hours[i];
    Serial.printf("[PROVIDER] hour %s: %s, humidity %s, precipitation %s, %s, %s\n",
                  clockText(h.time, "%d/%m %H:%M").c_str(),
                  shown(h.temperature, " C", 1).c_str(), shown(h.humidity, "%").c_str(),
                  shown(h.precipitationProbability, "%").c_str(),
                  shown(h.rain + h.snowWater, " mm", 1).c_str(), conditionName(h.condition));
  }
  for (int i = 0; i < 5; ++i)
  {
    const Day &d = f.days[i];
    Serial.printf("[PROVIDER] day %s: max %s, min %s, precipitation %s, %s, %s\n",
                  clockText(d.time, "%d/%m").c_str(), shown(d.maximum, " C", 1).c_str(),
                  shown(d.minimum, " C", 1).c_str(),
                  shown(d.precipitationProbability, "%").c_str(),
                  shown(d.rain + d.snowWater, " mm", 1).c_str(), conditionName(d.condition));
  }
}

static void printAir(const AirData &a)
{
  const AirHour &h = a.hours[a.hourCount - 1];
  Serial.printf("--- PROVIDER DATA: %s, air quality model ---\n", providerName(a.source));
  Serial.printf("[PROVIDER] %d hours, last %s, ug/m3: PM2.5 %s, PM10 %s, NO2 %s, O3 %s, "
                "SO2 %s, CO %s\n",
                a.hourCount, clockText(h.time, "%d/%m %H:%M").c_str(),
                shown(h.pm2_5, "", 1).c_str(), shown(h.pm10, "", 1).c_str(),
                shown(h.no2, "", 1).c_str(), shown(h.o3, "", 1).c_str(),
                shown(h.so2, "", 1).c_str(), shown(h.co, "", 1).c_str());
}

// One line for headless/import.py: the simulator draws the data downloaded by the board.
static void exportData(Forecast &f, AirData &a)
{
  JsonDocument doc;
  doc["rssi"] = WiFi.RSSI();
  toJson(f, doc["forecast"].to<JsonObject>());
  if (a.hourCount) toJson(a, doc["air"].to<JsonObject>());
  Serial.print("[DATA] ");
  serializeJson(doc, Serial);
  Serial.println();
}

static void printLocalSensor()
{
  Serial.println("--- LOCAL SENSOR: BME280, measured by this board ---");
  pinMode(PIN_BME_PWR, OUTPUT);
  digitalWrite(PIN_BME_PWR, HIGH);
  delay(10);
  TwoWire bus(0);
  bus.begin(PIN_BME_SDA, PIN_BME_SCL, 100000);
  Adafruit_BME280 bme;
  const uint32_t start = millis();
  if (bme.begin(BME_ADDRESS, &bus))
    Serial.printf("[LOCAL] %.1f C, humidity %.0f%%, pressure %.1f hPa at this altitude\n",
                  bme.readTemperature(), bme.readHumidity(), bme.readPressure() / 100);
  else
    Serial.printf("[LOCAL] not connected: no local temperature, humidity or pressure "
                  "(checked in %lu ms)\n", millis() - start);
  bus.end();
  digitalWrite(PIN_BME_PWR, LOW);
}

// Counts this cycle. The day is needed, so without the time there are no downloads.
static bool downloadAllowed()
{
  if (!downloads) return false;
  const int today = time(nullptr) / 86400;
  Preferences prefs;
  if (!prefs.begin("headless", false)) return false;
  const int used = prefs.getInt("day", 0) == today ? prefs.getInt("cycles", 0) : 0;
  const bool allowed = used < MAX_DAILY_CYCLES && prefs.putInt("day", today) &&
                       prefs.putInt("cycles", used + 1);
  prefs.end();
  Serial.printf("[API] cycles with downloads today: %d of %d%s\n", used + allowed,
                MAX_DAILY_CYCLES, allowed ? "" : ", limit reached");
  return allowed;
}

static bool report(FetchStatus status, const char *name)
{
  const DownloadReport &r = openMeteo.report;
  result(status == FetchStatus::Ok, name,
         String(statusName(status)) + ", HTTP " + r.httpStatus + ", " + r.bytes + " bytes in " +
             r.milliseconds + " ms, attempts " + r.attempts + ", cost " +
             (r.cost.length() ? r.cost : String("not declared")));
  return status == FetchStatus::Ok;
}

static void download()
{
  const FetchStatus first = openMeteo.fetchForecast(forecast);
  const bool newForecast = report(first, "Open-Meteo forecast");
  printMemory();
  const FetchStatus second = openMeteo.fetchAir(air);
  if (report(second, "Open-Meteo air quality")) printAir(air);
  if (newForecast)
  {
    printForecast(forecast);
    exportData(forecast, air);
  }
  if (first == FetchStatus::LimitReached || second == FetchStatus::LimitReached)
  {
    downloads = false;
    Serial.println("[API] limit reached: no more downloads until a restart");
  }
}

// Once for each start: One Call 3.0 can still be without a subscription. Not a failure.
static void compareOpenWeatherMap()
{
  const FetchStatus second = openWeatherMap.fetchAir(otherAir);
  Serial.printf("[COMPARE] OpenWeatherMap air quality: %s\n", statusName(second));
  if (second == FetchStatus::Ok) printAir(otherAir);
  const FetchStatus first = openWeatherMap.fetchForecast(otherForecast);
  Serial.printf("[COMPARE] OpenWeatherMap forecast: %s\n", statusName(first));
  if (first != FetchStatus::Ok) return;
  printForecast(otherForecast);
  exportData(otherForecast, otherAir);
}

// Same order as the firmware: Wi-Fi, time, forecast, air quality, Wi-Fi off, sensor.
static void runCycle()
{
  ++cycle;
  lastCycle = millis();
  Serial.printf("\n===== Cycle %d of %d =====\n", cycle, MAX_CYCLES);
  int rssi = 0;
  uint32_t start = millis();
  const bool connected = startWiFi(rssi) == WL_CONNECTED;
  result(connected, "Wi-Fi", connected ? String(millis() - start) + " ms, " + rssi + " dBm"
                                       : String("no connection"));
  if (connected)
  {
    start = millis();
    configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2);
    tm now = {};
    const bool time = waitForSNTPSync(&now);
    result(time, "NTP and local time", String(millis() - start) + " ms");

    if (time && downloadAllowed())
    {
      download();
      if (cycle == 1) compareOpenWeatherMap();
    }
    else Serial.println("[API] no download in this cycle");
    if (cycle == 1)
    {
      // With the wrong authority there must be no answer, and the old data must stay.
      Serial.println("Expected errors: wrong certificate authority");
      const int64_t before = air.received;
      OpenMeteo wrong(WRONG_CA);
      const FetchStatus status = wrong.fetchAir(air);
      result(status == FetchStatus::NoNetwork && wrong.report.httpStatus < 0 &&
                 air.received == before,
             "Wrong certificate refused, old data kept", statusName(status));
    }
  }
  killWiFi();
  printLocalSensor();
  printMemory();
}

// Deliberate faults, once.
static void runFaults()
{
  Serial.println("\n===== Error handling =====");
  const int64_t before = forecast.received;
  const FetchStatus offline = openMeteo.fetchForecast(forecast);
  result(offline == FetchStatus::NoNetwork && forecast.received == before,
         "Download without Wi-Fi, old data kept", statusName(offline));

  const char *const saved = WIFI_SSID;
  WIFI_SSID = "climaink-missing-network";
  int rssi = 0;
  const uint32_t start = millis();
  const wl_status_t status = startWiFi(rssi);
  WIFI_SSID = saved;
  killWiFi();
  result(status != WL_CONNECTED && millis() - start < WIFI_TIMEOUT + 2000,
         "Missing network", String(millis() - start) + " ms, " + getWifiStatusPhrase(status));

  // Missing display, worst case: BUSY always active. Real data, original drawing code.
  if (forecast.received)
  {
    toOneCall(forecast, drawn);
    toAirPollution(air, drawnAir);
    Serial.println("Display functions without a display: up to one minute");
    const uint32_t display_start = millis();
    initDisplay();
    pinMode(PIN_EPD_BUSY, INPUT_PULLDOWN);
    tm now = {};
    getLocalTime(&now);
    String refreshed, date;
    getRefreshTimeStr(refreshed, true, &now);
    getDateStr(date, &now);
    uint32_t drawing = 0;
    bool again;
    do
    {
      const uint32_t page = millis();
      drawCurrentConditions(drawn.current, drawn.daily[0], drawnAir, NAN, NAN);
      drawOutlookGraph(drawn.hourly, drawn.daily, now);
      drawForecast(drawn.daily, now);
      drawLocationDate(CITY_STRING, date);
      drawAlerts(drawn.alerts, CITY_STRING, date);
      drawStatusBar("BME", refreshed, -60, UINT32_MAX);
      drawing += millis() - page;
      again = display.nextPage();
    } while (again);
    powerOffDisplay();
    pinMode(PIN_EPD_BUSY, INPUT);
    const uint32_t total = millis() - display_start;
    result(total < 60000, "Missing display does not block",
           String(total) + " ms in total, drawing " + drawing + " ms");
  }
  printMemory();
}

void setup()
{
  Serial.begin(115200);
  delay(2000);
  disableBuiltinLED();
  Serial.println("\n===== ClimaInk HEADLESS TEST, not the final firmware =====");
  Serial.printf("[SYS] %s revision %d, %u MHz, reset reason %d, SDK %s\n", ESP.getChipModel(),
                ESP.getChipRevision(), getCpuFrequencyMhz(), esp_reset_reason(),
                ESP.getSdkVersion());
  const esp_partition_t *running = esp_ota_get_running_partition();
  Serial.printf("[SYS] flash %u MB, program in %s of %u bytes, used %u, PSRAM %u bytes\n",
                ESP.getFlashChipSize() >> 20, running->label, running->size,
                ESP.getSketchSize(), ESP.getPsramSize());
  result(ESP.getFlashChipSize() == 16 << 20, "Flash 16 MB");
  result(ESP.getPsramSize() > 7 << 20, "PSRAM 8 MB");
  Preferences prefs;
  result(prefs.begin(NVS_NAMESPACE, false), "NVS");
  prefs.end();
  printMemory();
  runCycle();
  runFaults();
  Serial.printf("[SUMMARY] first part: %d passed, %d failed\n", passed, failed);
}

void loop()
{
  if (cycle < MAX_CYCLES && millis() - lastCycle >= CYCLE_MS)
  {
    runCycle();
    Serial.printf("[SUMMARY] cycle %d: %d passed, %d failed\n", cycle, passed, failed);
  }
  if (millis() - lastMemory >= MEMORY_MS)
  {
    lastMemory = millis();
    printMemory();
  }
  delay(50);
}
