// SPDX-License-Identifier: GPL-3.0-or-later
// ClimaInk headless test: temporary bench program for a board without display and sensor.
//
// It replaces src/main.cpp only in the environment freenove_esp32s3_n16r8_headless. It
// calls the network, parser, conversion and drawing functions of the firmware, in the same
// order, but it prints the data on the serial port and never enters deep sleep.
//
// The firmware functions print the network name, the local address and the coordinates:
// record the log with headless/monitor.py, which hides them.
#include <Arduino.h>
#include <Adafruit_BME280.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_sntp.h>
#include "_locale.h"
#include "aqi.h"
#include "api_response.h"
#include "cert.h"
#include "client_utils.h"
#include "config.h"
#include "conversions.h"
#include "display_utils.h"
#include "renderer.h"

static constexpr uint32_t CYCLE_MS = 5 * 60 * 1000;
static constexpr uint32_t MEMORY_MS = 30 * 1000;
// Then only the memory is monitored: a forgotten board must not use the daily API calls.
static constexpr int MAX_CYCLES = 12;
// Saved in NVS, so it also limits repeated restarts. Each cycle makes one request to each of
// the two services, three if the first ones fail: at most 60 a day of the 1000 free ones.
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

static owm_resp_onecall_t forecast; // too large for the stack
static owm_resp_air_pollution_t air;
static int cycle = 0, passed = 0, failed = 0;
static uint32_t lastCycle = 0, lastMemory = 0;
static bool downloads = true; // false after a refused key: insisting is useless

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

// The parser turns a missing value into 0: impossible for these quantities.
static String celsius(float kelvin)
{
  return kelvin > 0 ? String(kelvin_to_celsius(kelvin), 1) + " C" : String("missing");
}

static String positive(int value, const char *unit)
{
  return value > 0 ? String(value) + unit : String("missing");
}

static void printForecast()
{
  const owm_current_t &now = forecast.current;
  Serial.println("--- PROVIDER DATA: OpenWeatherMap One Call, not measured here ---");
  Serial.printf("[PROVIDER] now, %s: %s, feels like %s, humidity %s, pressure %s at sea level\n",
                clockText(now.dt, "%d/%m %H:%M").c_str(), celsius(now.temp).c_str(),
                celsius(now.feels_like).c_str(), positive(now.humidity, "%").c_str(),
                positive(now.pressure, " hPa").c_str());
  Serial.printf("[PROVIDER] wind %.0f km/h from %d deg, clouds %d%%, UV %.1f, visibility %d m, "
                "rain %.1f mm/h, snow %.1f mm/h, %s\n",
                meterspersecond_to_kilometersperhour(now.wind_speed), now.wind_deg, now.clouds,
                now.uvi, now.visibility, now.rain_1h, now.snow_1h,
                now.weather.description.c_str());
  Serial.printf("[PROVIDER] sunrise %s, sunset %s\n", clockText(now.sunrise, "%H:%M").c_str(),
                clockText(now.sunset, "%H:%M").c_str());
  for (int i = 0; i < 12; ++i)
  {
    const owm_hourly_t &h = forecast.hourly[i];
    Serial.printf("[PROVIDER] hour %s: %s, humidity %s, precipitation %.0f%%, "
                  "rain %.1f mm, snow %.1f mm, %s\n",
                  clockText(h.dt, "%d/%m %H:%M").c_str(), celsius(h.temp).c_str(),
                  positive(h.humidity, "%").c_str(), h.pop * 100, h.rain_1h, h.snow_1h,
                  h.weather.description.c_str());
  }
  for (int i = 0; i < 5; ++i)
  {
    const owm_daily_t &d = forecast.daily[i];
    Serial.printf("[PROVIDER] day %s: max %s, min %s, precipitation %.0f%%, rain %.1f mm, "
                  "snow %.1f mm, %s\n",
                  clockText(d.dt, "%d/%m").c_str(), celsius(d.temp.max).c_str(),
                  celsius(d.temp.min).c_str(), d.pop * 100, d.rain, d.snow,
                  d.weather.description.c_str());
  }
  Serial.printf("[PROVIDER] official alerts: %u\n", forecast.alerts.size());
  for (const owm_alerts_t &alert : forecast.alerts)
    Serial.printf("[PROVIDER] alert: %s\n", alert.event.c_str());
}

static void printAir()
{
  int hours = 0, last = 0;
  for (int i = 0; i < OWM_NUM_AIR_POLLUTION; ++i)
  {
    if (air.dt[i] <= 0) continue;
    ++hours;
    if (air.dt[i] >= air.dt[last]) last = i;
  }
  const owm_components_t &c = air.components;
  Serial.println("--- PROVIDER DATA: OpenWeatherMap Air Pollution, model values ---");
  Serial.printf("[PROVIDER] %d hours of %d, last %s, position %d\n", hours,
                OWM_NUM_AIR_POLLUTION, clockText(air.dt[last], "%d/%m %H:%M").c_str(), last);
  Serial.printf("[PROVIDER] ug/m3: PM2.5 %.1f, PM10 %.1f, NO2 %.1f, O3 %.1f, SO2 %.1f, CO %.1f, "
                "NO %.2f, NH3 %.2f\n",
                c.pm2_5[last], c.pm10[last], c.no2[last], c.o3[last], c.so2[last], c.co[last],
                c.no[last], c.nh3[last]);
  Serial.printf("[PROVIDER] OpenWeatherMap index %d of 5; CAQI of the firmware library %d. "
                "Neither is the EAQI\n",
                air.main_aqi[last],
                calc_aqi(EUROPEAN_UNION_CAQI, c.co, c.nh3, c.no, c.no2, c.o3, NULL, c.so2,
                         c.pm10, c.pm2_5));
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

static bool refused(int status) { return status == 401 || status == 403 || status == 429; }

static void download(int &first, int &second)
{
  WiFiClientSecure client;
  client.setCACert(cert_Sectigo_Public_Server_Authentication_Root_R46);
  uint32_t start = millis();
  first = getOWMonecall(client, forecast);
  result(first == HTTP_CODE_OK, "HTTPS One Call 3.0",
         String(first) + " in " + (millis() - start) + " ms");
  start = millis();
  second = getOWMairpollution(client, air);
  result(second == HTTP_CODE_OK, "HTTPS Air Pollution",
         String(second) + " in " + (millis() - start) + " ms");
  if (refused(first) || refused(second))
  {
    downloads = false;
    Serial.println("[API] key refused or limit reached: no more downloads until a restart");
  }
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

    int first = 0, second = 0;
    if (time && downloadAllowed()) download(first, second);
    else Serial.println("[API] no download in this cycle");
    if (first == HTTP_CODE_OK) printForecast();
    if (second == HTTP_CODE_OK) printAir();
    if (cycle == 1)
    {
      // Certificate check: with the wrong authority there must be no answer at all.
      WiFiClientSecure wrong;
      wrong.setCACert(WRONG_CA);
      Serial.println("Expected errors: wrong certificate authority");
      const int status = getOWMairpollution(wrong, air);
      result(status < 0, "Wrong certificate refused", String(status));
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
  WiFiClientSecure client;
  client.setCACert(cert_Sectigo_Public_Server_Authentication_Root_R46);
  const int offline = getOWMonecall(client, forecast);
  result(offline <= -512, "Download without Wi-Fi", String(offline));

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
  if (forecast.current.dt)
  {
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
      drawCurrentConditions(forecast.current, forecast.daily[0], air, NAN, NAN);
      drawOutlookGraph(forecast.hourly, forecast.daily, now);
      drawForecast(forecast.daily, now);
      drawLocationDate(CITY_STRING, date);
      drawAlerts(forecast.alerts, CITY_STRING, date);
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
