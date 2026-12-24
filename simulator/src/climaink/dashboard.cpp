// SPDX-License-Identifier: GPL-3.0-or-later
#include "dashboard.h"
#include <aqi.h>
#include <ctime>
#include "config.h"
#include "conversions.h"
#include "display_utils.h"
#include "icons/icons_16x16.h"
#include "icons/icons_24x24.h"
#include "icons/icons_48x48.h"
#include "icons/icons_64x64.h"
#include "icons/icons_96x96.h"
#include FONT_HEADER

namespace climaink
{

namespace
{
constexpr int WIDTH = 800, HEIGHT = 480;
constexpr int HOURS = 12, DAYS = 5;
constexpr int SCREEN_MARGIN = 4;
constexpr int64_t HOUR = 3600;

// Where each part begins.
constexpr int HEADER_LINE = 35;
constexpr int CLIMATE_X = 206, CLIMATE_RIGHT = 424;
constexpr int DAYS_X = 434;
constexpr int STRIP_Y = 184, STRIP_H = 29;
constexpr int DETAILS_Y = 222;
constexpr int GRAPH_X = 306;
constexpr int STATUS_LINE = 450;

const char *const DEGREE = "\260";
const char *const NO_VALUE = "--";

tm local(int64_t time)
{
  const time_t t = time;
  tm result;
  localtime_r(&t, &result);
  return result;
}

String clockTime(int64_t time)
{
  const tm t = local(time);
  char text[8];
  snprintf(text, sizeof(text), "%02d:%02d", t.tm_hour, t.tm_min);
  return text;
}

String ageText(int64_t age)
{
  return age < 2 * HOUR ? String(long(age / 60)) + " min" : String(long(age / HOUR)) + " h";
}

float toUnits(float celsius, Units units)
{
  return units == Units::Imperial ? celsius_to_fahrenheit(celsius) : celsius;
}

String degrees(float celsius, Units units)
{
  return String(std::lround(toUnits(celsius, units))) + DEGREE;
}

String oneDecimal(float value)
{
  const float rounded = std::round(value * 10) / 10;
  return String(rounded == 0 ? 0.f : rounded, 1); // never "-0.0"
}

const char *temperatureUnit(Units units)
{
  return units == Units::Imperial ? "\260F" : "\260C";
}

bool usable(const DashboardData &data)
{
  return data.forecast && data.forecastState != Freshness::Offline;
}

// The first forecast hour not finished yet: an old forecast starts from now too.
int firstHour(const DashboardData &data)
{
  int i = 0;
  while (i < OWM_NUM_HOURLY && data.forecast->hourly[i].dt + HOUR <= data.now) ++i;
  return i;
}

int dayIndex(const DashboardData &data, int64_t time)
{
  const int wanted = local(time).tm_yday;
  for (int i = 0; i < OWM_NUM_DAILY; ++i)
    if (local(data.forecast->daily[i].dt).tm_yday == wanted) return i;
  return 0;
}

void drawHeader(Graphics &g, const DashboardData &data, const Texts &t)
{
  String updated = t.timeUnknown;
  if (data.now)
  {
    const tm now = local(data.now);
    updated = String(t.updated) + " " + t.days[now.tm_wday] + " " + now.tm_mday + " " +
              t.months[now.tm_mon] + " " + (now.tm_year + 1900) + ", " + clockTime(data.now);
  }
  const int w = g.width(updated, FONT_11pt8b);
  g.text(WIDTH - SCREEN_MARGIN, 24, updated, FONT_11pt8b, Align::Right);
  g.textFit(SCREEN_MARGIN, 25, WIDTH - 2 * SCREEN_MARGIN - w - 20, data.city,
            {&FONT_16pt8b, &FONT_14pt8b, &FONT_12pt8b, &FONT_10pt8b, &FONT_8pt8b});
  g.surface.drawFastHLine(0, HEADER_LINE, WIDTH, BLACK);
}

void drawCurrentIcon(Graphics &g, const DashboardData &data)
{
  if (!usable(data))
  {
    g.icon(52, 78, wi_na_96x96, 96, "current weather");
    return;
  }
  // The conditions of this hour: with an old forecast "current" is the past.
  owm_current_t current = data.forecast->current;
  const int hour = firstHour(data);
  if (data.forecastState == Freshness::Old && hour < OWM_NUM_HOURLY)
  {
    const owm_hourly_t &h = data.forecast->hourly[hour];
    current.dt = h.dt;
    current.weather = h.weather;
    current.clouds = h.clouds;
    current.wind_speed = h.wind_speed;
    current.wind_gust = h.wind_gust;
  }
  const uint8_t *bitmap = getCurrentConditionsBitmap196(
      current, data.forecast->daily[dayIndex(data, current.dt)]);
  // The drawing inside the 196x196 icons is between rows 5 and 183.
  g.icon(2, HEADER_LINE - 2, bitmap, 196, "current weather");
}

// Measured temperature and humidity of one place.
void drawClimate(Graphics &g, int y, const char *name, const DashboardData::Climate &climate,
                 const Texts &t, Units units, const String &estimate)
{
  const bool offline = climate.freshness == Freshness::Offline;
  g.text(CLIMATE_X, y + 12, name, FONT_10pt8b);
  if (offline)
    g.tag(CLIMATE_RIGHT, y + 11, t.offline, FONT_8pt8b, Align::Right);
  else if (climate.freshness == Freshness::Old)
    g.tag(CLIMATE_RIGHT, y + 11, ageText(climate.age) + " " + t.old, FONT_8pt8b,
          Align::Right);

  const int base = y + 58;
  const bool temperature = !offline && !std::isnan(climate.temperature);
  const int right =
      g.text(CLIMATE_X, base,
             temperature ? oneDecimal(toUnits(climate.temperature, units)) : NO_VALUE,
             FONT_26pt8b);
  g.text(right + 5, base - 20, temperatureUnit(units), FONT_12pt8b);

  if (estimate.length())
  {
    // Never in the place of the measured value, and always with its name.
    g.text(CLIMATE_RIGHT, base - 24, t.forecast, FONT_8pt8b, Align::Right);
    g.text(CLIMATE_RIGHT, base, estimate, FONT_12pt8b, Align::Right);
    return;
  }
  const bool humidity = !offline && !std::isnan(climate.humidity);
  const String value =
      humidity ? String(std::lround(climate.humidity)) + "%" : String(NO_VALUE);
  g.text(CLIMATE_RIGHT, base, value, FONT_12pt8b, Align::Right);
  g.text(CLIMATE_RIGHT, base - 24, t.humidity, FONT_8pt8b, Align::Right);
}

void drawDays(Graphics &g, const DashboardData &data, const Texts &t, Units units)
{
  constexpr int COLUMN = (WIDTH - DAYS_X) / DAYS;
  if (!usable(data))
  {
    g.icon(DAYS_X + 150, 50, wi_cloud_down_64x64, 64, "forecast not available");
    g.textFit(DAYS_X + 182, 137, WIDTH - DAYS_X - 8, t.forecastUnavailable,
              {&FONT_12pt8b, &FONT_10pt8b, &FONT_8pt8b}, Align::Center);
    g.textFit(DAYS_X + 182, 160, WIDTH - DAYS_X - 8, data.forecastProblem,
              {&FONT_10pt8b, &FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b}, Align::Center);
    return;
  }
  const int first = dayIndex(data, data.now);
  String limits[DAYS];
  const GFXfont *font = nullptr; // the same for all the days
  for (const GFXfont *candidate : {&FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b, &FONT_6pt8b})
  {
    font = candidate;
    int widest = 0;
    for (int i = 0; i < DAYS && first + i < OWM_NUM_DAILY; ++i)
    {
      const owm_temp_t &temp = data.forecast->daily[first + i].temp;
      limits[i] = degrees(kelvin_to_celsius(temp.max), units) + " | " +
                  degrees(kelvin_to_celsius(temp.min), units);
      widest = std::max(widest, g.width(limits[i], *font));
    }
    if (widest <= COLUMN - 8) break;
  }
  for (int i = 0; i < DAYS && first + i < OWM_NUM_DAILY; ++i)
  {
    const owm_daily_t &day = data.forecast->daily[first + i];
    const int center = DAYS_X + i * COLUMN + COLUMN / 2;
    g.text(center, 56, t.days[local(day.dt).tm_wday], FONT_11pt8b, Align::Center);
    g.icon(center - 32, 61, getDailyForecastBitmap64(day), 64, "day");
    g.textFit(center, 143, COLUMN - 8, limits[i], {font}, Align::Center);
    const float water = day.rain + day.snow;
    if (water > 0)
    {
      const String amount = units == Units::Imperial
                                ? String(millimeters_to_inches(water), 1) + " in"
                                : String(std::max(1L, std::lround(water))) + " mm";
      g.text(center, 160, amount, FONT_7pt8b, Align::Center);
    }
  }
  if (data.forecastState == Freshness::Old)
    g.tag(DAYS_X + COLUMN * DAYS / 2, 177,
          String(t.forecast) + " " + ageText(data.forecastAge) + " " + t.old, FONT_8pt8b,
          Align::Center);
}

void drawWarnings(Graphics &g, const DashboardData &data, const Texts &t, Units units)
{
  const int x = CLIMATE_X, w = WIDTH - SCREEN_MARGIN - x, base = STRIP_Y + 20;
  const bool official = usable(data) && !data.forecast->alerts.empty();
  if (!data.frost && !official)
  {
    g.surface.drawRect(x, STRIP_Y, w, STRIP_H, BLACK);
    g.text(x + w / 2, base, usable(data) ? t.noWarnings : t.warningsUnavailable, FONT_9pt8b,
           Align::Center);
    return;
  }
  g.surface.fillRect(x, STRIP_Y, w, STRIP_H, BLACK);
  int left = x + 6, right = x + w - 6;
  if (official)
  {
    // Text of the weather service, in the language it uses.
    const auto &alerts = data.forecast->alerts;
    String event = alerts[0].event;
    if (alerts.size() > 1) event += " (1/" + String(int(alerts.size())) + ")";
    const int start = data.frost ? x + 372 : left;
    if (data.frost) g.surface.drawFastVLine(start - 8, STRIP_Y + 4, STRIP_H - 8, WHITE);
    g.icon(start, STRIP_Y + 2, warning_icon_24x24, 24, "alert", WHITE);
    g.textFit(start + 30, base, right - start - 30, event,
              {&FONT_11pt8b, &FONT_10pt8b, &FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b,
               &FONT_6pt8b},
              Align::Left, WHITE);
    right = start - 16;
  }
  if (data.frost)
  {
    const tm when = local(data.frostTime);
    g.icon(left, STRIP_Y + 2, warning_icon_24x24, 24, "frost", WHITE);
    left = g.text(left + 30, base, t.frostWarning, FONT_11pt8b, Align::Left, WHITE) + 12;
    g.textFit(left, base, right - left,
              degrees(data.frostTemperature, units) + " " +
                  (official ? String() : String(t.expected) + " ") +
                  t.days[when.tm_wday] + " " + clockTime(data.frostTime),
              {&FONT_11pt8b, &FONT_10pt8b, &FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b},
              Align::Left, WHITE);
  }
}

// One detail: icon, name, value with unit and a second line.
void drawDetail(Graphics &g, int column, int row, const uint8_t *icon, const char *name,
                const String &value, const String &unit, const String &note)
{
  constexpr int COLUMN = 148, ROW = 75;
  const int x = column * COLUMN, y = DETAILS_Y + row * ROW;
  g.icon(x, y + 6, icon, 48, name);
  const int left = x + 52;
  g.text(left, y + 10, name, FONT_8pt8b);
  const int end = g.text(left, y + 34, value, FONT_14pt8b);
  if (unit.length()) g.text(end + 4, y + 34, unit, FONT_8pt8b);
  if (note.length())
    g.textFit(left, y + 54, COLUMN * (column + 1) - left - 2, note,
              {&FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b});
}

void drawDetails(Graphics &g, const DashboardData &data, const Texts &t, Units units)
{
  const bool imperial = units == Units::Imperial;
  String sunrise = NO_VALUE, sunset = NO_VALUE, wind = NO_VALUE, windUnit, direction;
  if (usable(data))
  {
    const owm_daily_t &today = data.forecast->daily[dayIndex(data, data.now)];
    sunrise = clockTime(today.sunrise);
    sunset = clockTime(today.sunset);
    float speed = data.forecast->current.wind_speed;
    int from = data.forecast->current.wind_deg;
    const int hour = firstHour(data);
    if (data.forecastState == Freshness::Old && hour < OWM_NUM_HOURLY)
    {
      speed = data.forecast->hourly[hour].wind_speed;
      from = data.forecast->hourly[hour].wind_deg;
    }
    wind = String(std::lround(imperial ? meterspersecond_to_milesperhour(speed)
                                       : meterspersecond_to_kilometersperhour(speed)));
    windUnit = imperial ? "mph" : "km/h";
    // 8 points: each one is 4 steps of the original table of 32.
    direction = t.compass[((from % 360 + 360) % 360 * 2 + 45) / 90 % 8 * 4];
  }
  drawDetail(g, 0, 0, wi_sunrise_48x48, t.sunrise, sunrise, "", "");
  drawDetail(g, 1, 0, wi_sunset_48x48, t.sunset, sunset, "", "");
  drawDetail(g, 0, 1, wi_strong_wind_48x48, t.wind, wind, windUnit, direction);

  // Measured by the indoor sensor.
  if (data.indoor.freshness == Freshness::Offline || std::isnan(data.pressure))
  {
    drawDetail(g, 1, 1, wi_barometer_48x48, t.pressure, NO_VALUE, "", t.offline);
  }
  else
  {
    const char *trend = data.trend == Trend::Rising    ? t.rising
                        : data.trend == Trend::Steady  ? t.steady
                        : data.trend == Trend::Falling ? t.falling
                                                       : t.trendUnknown;
    drawDetail(g, 1, 1, wi_barometer_48x48, t.pressure,
               imperial ? String(hectopascals_to_inchesofmercury(data.pressure), 1)
                        : String(std::lround(data.pressure)),
               imperial ? "inHg" : "hPa", trend);
  }

  String index = NO_VALUE, description = t.notAvailable;
  if (data.air && data.airState != Freshness::Offline)
  {
    const owm_components_t &c = data.air->components;
    const int value = calc_aqi(EUROPEAN_UNION_CAQI, c.co, c.nh3, c.no, c.no2, c.o3, NULL,
                               c.so2, c.pm10, c.pm2_5);
    const int maximum = aqi_scale_max(EUROPEAN_UNION_CAQI);
    index = value > maximum ? "> " + String(maximum) : String(value);
    // Same limits as european_union_caqi_desc(), which uses the firmware language.
    description = t.european[value <= 25 ? 0 : value <= 50 ? 1 : value <= 75 ? 2
                             : value <= 100 ? 3 : 4];
    if (data.airState == Freshness::Old) description += String(" (") + t.old + ")";
  }
  drawDetail(g, 0, 2, air_filter_48x48, t.airPollution, index, "", description);
}

void drawGraph(Graphics &g, const DashboardData &data, const Texts &t, Units units)
{
  constexpr int X0 = GRAPH_X + 38, X1 = 756, Y0 = 246, Y1 = 426;
  constexpr int LINES = 5, ICON = 32;
  int titleEnd = g.text(GRAPH_X, 232, t.next12Hours, FONT_10pt8b);
  if (!usable(data))
  {
    g.surface.drawRect(GRAPH_X, Y0 - 4, WIDTH - SCREEN_MARGIN - GRAPH_X, Y1 - Y0 + 18, BLACK);
    g.text((GRAPH_X + WIDTH) / 2, (Y0 + Y1) / 2 + 8, t.forecastUnavailable, FONT_14pt8b,
           Align::Center);
    return;
  }
  if (data.forecastState == Freshness::Old)
    titleEnd = g.tag(titleEnd + 10, 232, ageText(data.forecastAge) + " " + t.old, FONT_8pt8b);

  // Legend, with a sample of each drawing.
  int x = WIDTH - SCREEN_MARGIN;
  const String rain = String(t.precipitation) + " %";
  const String heat = String(t.temperature) + " " + temperatureUnit(units);
  x -= g.width(rain, FONT_8pt8b);
  g.text(x, 232, rain, FONT_8pt8b);
  x -= 18;
  for (int j = 222; j < 232; j += 2)
    for (int i = x; i < x + 14; i += 2) g.surface.drawPixel(i, j, BLACK);
  x -= 12 + g.width(heat, FONT_8pt8b);
  g.text(x, 232, heat, FONT_8pt8b);
  g.surface.fillRect(x - 20, 226, 15, 3, BLACK);

  const int first = firstHour(data);
  // 13 points for 12 hours. Fewer only if the forecast ends before.
  const int points = std::min(HOURS + 1, OWM_NUM_HOURLY - first);
  if (points < 2) return;
  const owm_hourly_t *hourly = data.forecast->hourly + first;
  float low = INFINITY, high = -INFINITY;
  std::vector<float> values;
  for (int i = 0; i < points; ++i)
  {
    values.push_back(toUnits(kelvin_to_celsius(hourly[i].temp), units));
    low = std::min(low, values[i]);
    high = std::max(high, values[i]);
  }
  // Five intervals, as in the original graph. One stays free above the line for the icons.
  int bottom = 0, stepSize = 1;
  for (const int candidate : {1, 2, 3, 4, 5, 10, 20, 50})
  {
    stepSize = candidate;
    bottom = int(std::floor(low / stepSize)) * stepSize;
    if (bottom + (LINES - 1) * stepSize >= high) break;
  }
  const float hourWidth = float(X1 - X0) / HOURS;
  const auto xOf = [&](float hour) { return int(std::lround(X0 + hour * hourWidth)); };
  const auto yOf = [&](float value) {
    return int(std::lround(Y1 - (value - bottom) * (Y1 - Y0) / (LINES * stepSize)));
  };

  // Precipitation probability, for each hour.
  for (int i = 0; i < std::min(points, HOURS); ++i)
  {
    const int top = Y1 - std::lround(hourly[i].pop * (Y1 - Y0));
    for (int j = Y1 - 2; j > top; j -= 2)
      for (int k = (xOf(i) + 2) & ~1; k < xOf(i + 1); k += 2)
        g.surface.drawPixel(k, j, BLACK);
  }
  for (int i = 0; i <= LINES; ++i)
  {
    const int y = Y1 - i * (Y1 - Y0) / LINES;
    g.text(X0 - 7, y + 5, String(bottom + i * stepSize) + DEGREE, FONT_8pt8b, Align::Right);
    g.text(X1 + 8, y + 5, String(i * 100 / LINES) + "%", FONT_7pt8b);
    if (i) for (int k = X0; k <= X1; k += 3) g.surface.drawPixel(k, y, BLACK);
  }
  g.surface.fillRect(X0, Y1, X1 - X0 + 1, 2, BLACK);

  for (int i = 0; i + 1 < points; ++i)
  {
    const int x0 = xOf(i), y0 = yOf(values[i]), x1 = xOf(i + 1), y1 = yOf(values[i + 1]);
    g.surface.drawLine(x0, y0, x1, y1, BLACK);
    g.surface.drawLine(x0, y0 + 1, x1, y1 + 1, BLACK);
    g.surface.drawLine(x0, y0 - 1, x1, y1 - 1, BLACK);
  }
  for (int i = 0; i <= HOURS; i += 2)
  {
    g.surface.fillRect(xOf(i), Y1 + 2, 2, 4, BLACK);
    g.text(xOf(i), Y1 + 19, clockTime(hourly[0].dt + i * HOUR), FONT_8pt8b, Align::Center);
  }
  // Icons above the line, clear of its highest point nearby.
  for (int i = 1; i + 1 < points; i += 2)
  {
    const int top = std::min({yOf(values[i - 1]), yOf(values[i]), yOf(values[i + 1])});
    const int64_t time = hourly[i].dt;
    g.icon(xOf(i) - ICON / 2, top - ICON - 1,
           getHourlyForecastBitmap32(hourly[i], data.forecast->daily[dayIndex(data, time)]),
           ICON, "hour", BLACK, true);
  }
}

String percent(int value, const Texts &t)
{
  return value == UNKNOWN_PERCENT ? String(t.unknown) : String(value) + "%";
}

void batteryIcon(Graphics &g, int x, int y, int value, bool charging)
{
  if (value == UNKNOWN_PERCENT)
    g.icon(x, y, battery_alert_90deg_24x24, 24, "battery unknown");
  else
    g.icon(x, y, charging ? battery_charging_full_90deg_24x24 : getBatBitmap24(value), 24,
           "battery");
}

void drawStatus(Graphics &g, const DashboardData &data, const Texts &t)
{
  constexpr int Y = STATUS_LINE + 3, BASE = STATUS_LINE + 20;
  const GFXfont &font = FONT_8pt8b;
  g.surface.drawFastHLine(0, STATUS_LINE, WIDTH, BLACK);

  g.text(SCREEN_MARGIN, BASE,
         data.power == Power::Usb       ? t.usb
         : data.power == Power::Battery ? t.battery
                                        : t.powerUnknown,
         font);

  batteryIcon(g, 118, Y, data.battery, data.charge == Charge::Charging);
  String battery = percent(data.battery, t);
  if (data.battery != UNKNOWN_PERCENT && data.charge == Charge::Charging)
    battery += String(" ") + t.charging;
  if (data.battery != UNKNOWN_PERCENT && data.charge == Charge::Charged)
    battery += String(" ") + t.charged;
  g.text(146, BASE, battery, font);

  const bool connected = data.wifi == Wifi::Connected;
  g.icon(268, Y + 4, connected ? getWiFiBitmap16(data.rssi)
                     : data.wifi == Wifi::Disabled ? wifi_off_16x16
                                                   : wifi_x_16x16, 16, "wifi");
  // Same limits as the original getWiFidesc().
  const char *quality = data.wifi == Wifi::Disabled ? t.wifiDisabled
                        : !connected                ? t.wifiDisconnected
                        : data.rssi >= -50          ? t.wifiExcellent
                        : data.rssi >= -60          ? t.wifiGood
                        : data.rssi >= -70          ? t.wifiFair
                                                    : t.wifiWeak;
  g.text(288, BASE, String("Wi-Fi ") + quality, font);

  // Link of the outdoor station: four bars, different from the Wi-Fi icon.
  const int bars = data.link == Link::Good ? 4 : data.link == Link::Fair ? 3
                   : data.link == Link::Weak ? 1 : 0;
  for (int i = 0; i < 4; ++i)
  {
    const int h = 5 + i * 3, x = 432 + i * 5, y = BASE + 1 - h;
    if (i < bars) g.surface.fillRect(x, y, 4, h, BLACK);
    else g.surface.drawRect(x, y, 4, h, BLACK);
  }
  g.text(458, BASE,
         String("ESP-NOW ") + (data.link == Link::Good   ? t.linkGood
                               : data.link == Link::Fair ? t.linkFair
                               : data.link == Link::Weak ? t.linkWeak
                                                         : "offline"),
         font);

  batteryIcon(g, 594, Y, data.outdoorBattery, false);
  g.text(622, BASE, String(t.outdoor) + " " + percent(data.outdoorBattery, t), font);

  g.text(WIDTH - SCREEN_MARGIN, BASE, String(data.screen) + "/" + data.screens, FONT_10pt8b,
         Align::Right);
}
}

Freshness sensorFreshness(int64_t age, int64_t interval)
{
  return age >= 6 * interval ? Freshness::Offline
         : age >= 3 * interval ? Freshness::Old : Freshness::Current;
}

Freshness forecastFreshness(int64_t age, int64_t interval)
{
  return age >= 12 * HOUR ? Freshness::Offline
         : age >= 2 * interval ? Freshness::Old : Freshness::Current;
}

Freshness airFreshness(int64_t age, int64_t interval)
{
  return age >= 24 * HOUR ? Freshness::Offline
         : age >= 2 * interval ? Freshness::Old : Freshness::Current;
}

void drawDashboard(Graphics &g, const DashboardData &data, const Texts &t, Units units)
{
  drawHeader(g, data, t);
  drawCurrentIcon(g, data);

  String estimate;
  if (data.outdoor.freshness == Freshness::Offline && usable(data))
  {
    const int hour = std::min(firstHour(data), OWM_NUM_HOURLY - 1);
    const float kelvin = data.forecastState == Freshness::Old
                             ? data.forecast->hourly[hour].temp
                             : data.forecast->current.temp;
    estimate = degrees(kelvin_to_celsius(kelvin), units);
  }
  drawClimate(g, 42, t.outdoor, data.outdoor, t, units, estimate);
  drawClimate(g, 113, t.indoor, data.indoor, t, units, "");
  drawDays(g, data, t, units);
  drawWarnings(g, data, t, units);
  drawDetails(g, data, t, units);
  drawGraph(g, data, t, units);
  drawStatus(g, data, t);
}

}
