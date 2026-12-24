// SPDX-License-Identifier: GPL-3.0-or-later
#include "dashboard.h"
#include <ctime>
#include "config.h"
#include "conversions.h"
#include "display_utils.h"
#include "icons/icons_16x16.h"
#include "icons/icons_24x24.h"
#include "icons/icons_32x32.h"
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
constexpr int HEADER_LINE = 32;
constexpr int CLIMATE_X = 196, CLIMATE_RIGHT = 424;
constexpr int DAYS_X = 434;
constexpr int STRIP_Y = 190, STRIP_H = 21;
constexpr int DETAILS_Y = 219;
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

// Product, place and date. The time of the update is in the status bar.
void drawHeader(Graphics &g, const DashboardData &data, const Texts &t)
{
  constexpr int BASE = 24;
  String date = t.timeUnknown;
  if (data.now)
  {
    const tm now = local(data.now);
    date = String(t.fullDays[now.tm_wday]) + " " + now.tm_mday + " " +
           t.fullMonths[now.tm_mon] + " " + (now.tm_year + 1900);
  }
  const int right = WIDTH - SCREEN_MARGIN - g.width(date, FONT_11pt8b) - 20;
  g.text(WIDTH - SCREEN_MARGIN, BASE, date, FONT_11pt8b, Align::Right);
  const int left = g.text(SCREEN_MARGIN, BASE, "ClimaInk", FONT_14pt8b) + 12;
  g.surface.fillRect(left, 7, 2, 18, BLACK);
  g.textFit(left + 14, BASE, right - left - 14,
            data.place.length() ? data.place : String(t.placeUnknown),
            {&FONT_12pt8b, &FONT_11pt8b, &FONT_10pt8b, &FONT_9pt8b, &FONT_8pt8b,
             &FONT_7pt8b, &FONT_6pt8b});
  g.surface.drawFastHLine(0, HEADER_LINE, WIDTH, BLACK);
}

// The forecast values valid now: with an old forecast "current" is the past.
owm_current_t currentConditions(const DashboardData &data)
{
  owm_current_t current = data.forecast->current;
  const int hour = firstHour(data);
  if (data.forecastState == Freshness::Old && hour < OWM_NUM_HOURLY)
  {
    const owm_hourly_t &h = data.forecast->hourly[hour];
    current.dt = h.dt;
    current.temp = h.temp;
    current.feels_like = h.feels_like;
    current.weather = h.weather;
    current.clouds = h.clouds;
    current.wind_speed = h.wind_speed;
    current.wind_gust = h.wind_gust;
    current.wind_deg = h.wind_deg;
  }
  return current;
}

void drawCurrentIcon(Graphics &g, const DashboardData &data)
{
  if (!usable(data))
  {
    g.icon(52, 63, wi_na_96x96, 96, "current weather");
    return;
  }
  const owm_current_t current = currentConditions(data);
  const uint8_t *bitmap = getCurrentConditionsBitmap196(
      current, data.forecast->daily[dayIndex(data, current.dt)]);
  // 15% smaller than the original. The drawing inside is between rows 4 and 156.
  g.scaledIcon(17, HEADER_LINE - 1, bitmap, 196, 167, "current weather");
}

// The project icons have no tree. A sun or a cloud would look like the weather.
void treeIcon(Graphics &g, int x, int y)
{
  g.mark(x, y, 21, 26, "outdoor");
  for (int part = 0; part < 3; ++part)
    for (int i = 0; i < 8; ++i)
    {
      const int half = 1 + part * 2 + i * 5 / 7;
      g.surface.drawFastHLine(x + 10 - half, y + part * 7 + i, 2 * half + 1, BLACK);
    }
  g.surface.fillRect(x + 9, y + 22, 3, 4, BLACK);
}

// Measured temperature and humidity of one place in a single group, with a note below.
// The row above is for the optional name and for old or offline data.
void drawClimate(Graphics &g, int y, bool outdoor, const DashboardData::Climate &climate,
                 const Texts &t, const Settings &settings, const String &note)
{
  constexpr int X = CLIMATE_X + 34;
  const int base = y + 53;
  const bool offline = climate.freshness == Freshness::Offline;
  if (outdoor) treeIcon(g, CLIMATE_X + 3, base - 32);
  else g.icon(CLIMATE_X - 3, base - 37, house_32x32, 32, "indoor");

  if (settings.descriptiveLabels) g.text(X, y + 12, outdoor ? t.outdoor : t.indoor, FONT_9pt8b);
  if (offline)
    g.tag(CLIMATE_RIGHT, y + 10, t.offline, FONT_8pt8b, Align::Right);
  else if (climate.freshness == Freshness::Old)
    g.tag(CLIMATE_RIGHT, y + 10, ageText(climate.age) + " " + t.old, FONT_8pt8b,
          Align::Right);

  const bool temperature = !offline && !std::isnan(climate.temperature);
  const int right =
      8 + g.text(X, base,
                 temperature ? oneDecimal(toUnits(climate.temperature, settings.units))
                             : NO_VALUE,
                 FONT_26pt8b);
  g.text(right, base - 20, temperatureUnit(settings.units), FONT_12pt8b);

  const bool humidity = !offline && !std::isnan(climate.humidity);
  // The drawing inside the drop icon starts at column 10.
  g.icon(right - 10, base - 25, wi_raindrop_32x32, 32, "humidity");
  g.textFit(right + 17, base, CLIMATE_RIGHT - right - 17,
            humidity ? String(std::lround(climate.humidity)) + "%" : String(NO_VALUE),
            {&FONT_12pt8b, &FONT_11pt8b, &FONT_10pt8b, &FONT_9pt8b});
  g.textFit(X, y + 68, CLIMATE_RIGHT - X, note, {&FONT_8pt8b, &FONT_7pt8b});
}

// Estimates of the weather service, always with their names. If the outdoor sensor is
// offline the forecast temperature is here, never in the place of the measured one.
String outdoorNote(const DashboardData &data, const Texts &t, Units units)
{
  String feels = NO_VALUE, forecast = NO_VALUE;
  if (usable(data))
  {
    const owm_current_t current = currentConditions(data);
    // The parser turns a missing value into 0 K.
    if (current.feels_like > 0) feels = degrees(kelvin_to_celsius(current.feels_like), units);
    if (current.temp > 0) forecast = degrees(kelvin_to_celsius(current.temp), units);
  }
  const String text = String(t.feelsLike) + " " + feels;
  if (data.outdoor.freshness != Freshness::Offline) return text + " (" + t.fromForecast + ")";
  return String(t.forecast) + " " + forecast + ", " + text;
}

const char *comfortText(const DashboardData::Climate &indoor, const Texts &t)
{
  if (indoor.freshness == Freshness::Offline) return t.comfortUnknown;
  switch (comfortOf(indoor.temperature, indoor.humidity))
  {
  case Comfort::Comfortable: return t.comfortable;
  case Comfort::Cold:        return t.cold;
  case Comfort::Hot:         return t.hot;
  case Comfort::Dry:         return t.dry;
  case Comfort::Humid:       return t.humid;
  case Comfort::Unknown:     break;
  }
  return t.comfortUnknown;
}

void drawDays(Graphics &g, const DashboardData &data, const Texts &t, Units units)
{
  constexpr int COLUMN = (WIDTH - DAYS_X) / DAYS;
  if (!usable(data))
  {
    g.icon(DAYS_X + 150, 44, wi_cloud_down_64x64, 64, "forecast not available");
    g.textFit(DAYS_X + 182, 131, WIDTH - DAYS_X - 8, t.forecastUnavailable,
              {&FONT_12pt8b, &FONT_10pt8b, &FONT_8pt8b}, Align::Center);
    g.textFit(DAYS_X + 182, 154, WIDTH - DAYS_X - 8, data.forecastProblem,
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
    g.text(center, 52, t.days[local(day.dt).tm_wday], FONT_11pt8b, Align::Center);
    g.icon(center - 32, 57, getDailyForecastBitmap64(day), 64, "day");
    g.textFit(center, 140, COLUMN - 8, limits[i], {font}, Align::Center);
    const float water = day.rain + day.snow;
    if (water > 0)
    {
      const String amount = units == Units::Imperial
                                ? String(millimeters_to_inches(water), 1) + " in"
                                : String(std::max(1L, std::lround(water))) + " mm";
      g.text(center, 158, amount, FONT_7pt8b, Align::Center);
    }
  }
  if (data.forecastState != Freshness::Old) return;
  if (*data.provider) g.text(DAYS_X, 178, data.provider, FONT_7pt8b);
  g.tag(DAYS_X + COLUMN * DAYS / 2, 178,
        String(t.forecast) + " " + ageText(data.forecastAge) + " " + t.old, FONT_8pt8b,
        Align::Center);
}

void drawWarnings(Graphics &g, const DashboardData &data, const Texts &t, Units units)
{
  const int x = SCREEN_MARGIN, w = WIDTH - 2 * SCREEN_MARGIN, base = STRIP_Y + 16;
  const bool official = usable(data) && !data.forecast->alerts.empty();
  if (!data.frost && !official)
  {
    g.surface.drawRect(x, STRIP_Y, w, STRIP_H, BLACK);
    g.text(x + w / 2, base,
           !usable(data)         ? t.warningsUnavailable
           : data.officialAlerts ? t.noWarnings
                                 : t.noFrost,
           FONT_9pt8b, Align::Center);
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
    const int start = data.frost ? x + 420 : left;
    if (data.frost) g.surface.drawFastVLine(start - 8, STRIP_Y + 3, STRIP_H - 6, WHITE);
    g.icon(start, STRIP_Y - 2, warning_icon_24x24, 24, "alert", WHITE);
    g.textFit(start + 30, base, right - start - 30, event,
              {&FONT_10pt8b, &FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b, &FONT_6pt8b},
              Align::Left, WHITE);
    right = start - 16;
  }
  if (data.frost)
  {
    const tm when = local(data.frostTime);
    g.icon(left, STRIP_Y - 2, warning_icon_24x24, 24, "frost", WHITE);
    left = g.text(left + 30, base, t.frostWarning, FONT_10pt8b, Align::Left, WHITE) + 12;
    g.textFit(left, base, right - left,
              degrees(data.frostTemperature, units) + " " +
                  t.expected + " " + t.days[when.tm_wday] + " " + clockTime(data.frostTime),
              {&FONT_10pt8b, &FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b},
              Align::Left, WHITE);
  }
}

// One detail: icon, value with unit and a second line. The name is optional: without it the
// values are centred on the icon.
void drawDetail(Graphics &g, int column, int row, const uint8_t *icon, const char *name,
                bool showName, const String &value, const String &unit, const String &note,
                int columns = 1)
{
  constexpr int COLUMN = 148, ROW = 76;
  const int x = column * COLUMN, y = DETAILS_Y + row * ROW;
  const int left = x + 52, width = COLUMN * (column + columns) - left - 2;
  g.icon(x, y + 8, icon, 48, name);
  if (showName) g.text(left, y + 11, name, FONT_8pt8b);
  const int base = y + (showName ? 38 : note.length() ? 31 : 42);
  const int end = g.textFit(left, base, width, value, {&FONT_14pt8b, &FONT_12pt8b});
  if (unit.length()) g.text(end + 4, base, unit, FONT_8pt8b);
  if (note.length())
    g.textFit(left, base + 21, width, note, {&FONT_9pt8b, &FONT_8pt8b, &FONT_7pt8b});
}

void drawDetails(Graphics &g, const DashboardData &data, const Texts &t,
                 const Settings &settings)
{
  const bool imperial = settings.units == Units::Imperial;
  const bool names = settings.descriptiveLabels;
  String sunrise = NO_VALUE, sunset = NO_VALUE, wind = NO_VALUE, windUnit, direction;
  if (usable(data))
  {
    const owm_daily_t &today = data.forecast->daily[dayIndex(data, data.now)];
    if (today.sunrise) sunrise = clockTime(today.sunrise);
    if (today.sunset) sunset = clockTime(today.sunset);
    const owm_current_t current = currentConditions(data);
    const float speed = current.wind_speed;
    const int from = current.wind_deg;
    if (!std::isnan(speed))
    {
      wind = String(std::lround(imperial ? meterspersecond_to_milesperhour(speed)
                                         : meterspersecond_to_kilometersperhour(speed)));
      windUnit = imperial ? "mph" : "km/h";
      // 8 points: each one is 4 steps of the original table of 32.
      direction = t.compass[((from % 360 + 360) % 360 * 2 + 45) / 90 % 8 * 4];
    }
  }
  drawDetail(g, 0, 0, wi_sunrise_48x48, t.sunrise, names, sunrise, "", "");
  drawDetail(g, 1, 0, wi_sunset_48x48, t.sunset, names, sunset, "", "");
  drawDetail(g, 0, 1, wi_strong_wind_48x48, t.wind, names, wind, windUnit, direction);

  // Measured by the indoor sensor.
  if (data.indoor.freshness == Freshness::Offline || std::isnan(data.pressure))
  {
    drawDetail(g, 1, 1, wi_barometer_48x48, t.pressure, names, NO_VALUE, "", t.offline);
  }
  else
  {
    const char *trend = data.trend == Trend::Rising    ? t.rising
                        : data.trend == Trend::Steady  ? t.steady
                        : data.trend == Trend::Falling ? t.falling
                                                       : t.trendUnknown;
    drawDetail(g, 1, 1, wi_barometer_48x48, t.pressure, names,
               imperial ? String(hectopascals_to_inchesofmercury(data.pressure), 1)
                        : String(std::lround(data.pressure)),
               imperial ? "inHg" : "hPa", trend);
  }

  // The level, then the name of the scale: numbers of different scales look alike.
  const bool eaqi = settings.airScale == AirScale::Eaqi;
  const char *scale = eaqi ? "EAQI" : "CAQI";
  String level = NO_VALUE, note = String(scale) + ": " + t.notAvailable;
  if (data.air && data.airState != Freshness::Offline)
  {
    const AirQuality air = airQuality(*data.air, settings.airScale);
    if (air.available)
    {
      level = (eaqi ? t.eaqi : t.caqi)[air.level];
      note = String(scale) + " " + air.value + (eaqi ? "/6" : "");
      if (data.airState == Freshness::Old) note += String(" (") + t.old + ")";
    }
  }
  drawDetail(g, 0, 2, air_filter_48x48, t.airQuality, names, level, "", note, 2);
}

// Samples of the lines and of the area, used by the graph and by its legend.
void drawDots(Graphics &g, int x0, int y0, int x1, int y1)
{
  for (int y = y1 - 2 + (y1 & 1); y > y0; y -= 2)
    for (int x = (x0 + 1) & ~1; x < x1; x += 2) g.surface.drawPixel(x, y, BLACK);
}

// Dashes are measured along the whole curve, so they stay regular across the points.
void drawDashed(Graphics &g, float x0, float y0, float x1, float y1, float &distance)
{
  constexpr float DASH = 7, PERIOD = 12;
  const float length = std::hypot(x1 - x0, y1 - y0);
  for (float d = 0; d < length; d += 0.5f)
  {
    if (std::fmod(distance + d, PERIOD) >= DASH) continue;
    const int x = std::lround(x0 + (x1 - x0) * d / length);
    const int y = std::lround(y0 + (y1 - y0) * d / length);
    g.surface.fillRect(x, y, 2, 2, BLACK);
  }
  distance += length;
}

void drawGraph(Graphics &g, const DashboardData &data, const Texts &t,
               const Settings &settings)
{
  const Units units = settings.units;
  const bool title = settings.descriptiveLabels;
  constexpr int X0 = GRAPH_X + 38, X1 = 752, Y0 = 240, Y1 = 426, TITLE = 228;
  constexpr int LINES = 5, ICON = 32;
  const int titleEnd =
      title ? g.text(GRAPH_X, TITLE, t.next12Hours, FONT_10pt8b) + 8 : GRAPH_X;
  if (!usable(data))
  {
    g.surface.drawRect(GRAPH_X, Y0 - 4, WIDTH - SCREEN_MARGIN - GRAPH_X, Y1 - Y0 + 18, BLACK);
    g.text((GRAPH_X + WIDTH) / 2, (Y0 + Y1) / 2 + 8, t.forecastUnavailable, FONT_14pt8b,
           Align::Center);
    return;
  }
  if (data.forecastState == Freshness::Old)
    g.tag(titleEnd, TITLE, ageText(data.forecastAge) + " " + t.old, FONT_8pt8b);

  const int first = firstHour(data);
  // 13 points for 12 hours. Fewer only if the forecast ends before.
  const int points = std::min(HOURS + 1, OWM_NUM_HOURLY - first);
  if (points < 2) return;
  const owm_hourly_t *hourly = data.forecast->hourly + first;
  float low = INFINITY, high = -INFINITY;
  std::vector<float> values;
  bool humidity = false;
  for (int i = 0; i < points; ++i)
  {
    values.push_back(toUnits(kelvin_to_celsius(hourly[i].temp), units));
    low = std::min(low, values[i]);
    high = std::max(high, values[i]);
    humidity = humidity || hourly[i].humidity > 0; // the parser turns missing into zero
  }

  // Legend, with a sample of each drawing. Without the title there is room for full names.
  const GFXfont &font = title ? FONT_7pt8b : FONT_8pt8b;
  const String names[] = {
      String(title ? t.temperatureShort : t.temperature) + " " + temperatureUnit(units),
      String(t.humidity) + (humidity ? " %" : String(" ") + NO_VALUE),
      String(title ? t.precipitationShort : t.precipitation) + " %"};
  int x = WIDTH - SCREEN_MARGIN;
  for (int i = 2; i >= 0; --i)
  {
    x -= g.width(names[i], font);
    g.text(x, TITLE, names[i], font);
    x -= 22;
    float distance = 0;
    if (i == 0) g.surface.fillRect(x, TITLE - 6, 18, 3, BLACK);
    if (i == 1) drawDashed(g, x, TITLE - 5, x + 18, TITLE - 5, distance);
    if (i == 2) drawDots(g, x, TITLE - 10, x + 18, TITLE + 1);
    x -= 9;
  }
  // With an old forecast this place is used by its age: see drawDays.
  if (data.forecastState != Freshness::Old && *data.provider)
    g.textFit(titleEnd, TITLE, x - titleEnd, data.provider, {&FONT_7pt8b, &FONT_6pt8b});

  // Five intervals, as in the original graph, multiples of the step also below zero. One
  // stays free above the line for the icons.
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
  const auto percentY = [&](float value) { return Y1 - value * (Y1 - Y0) / 100; };

  for (int i = 0; i < std::min(points, HOURS); ++i)
    drawDots(g, xOf(i) + 1, std::lround(percentY(hourly[i].pop * 100)), xOf(i + 1), Y1);
  for (int i = 0; i <= LINES; ++i)
  {
    const int y = Y1 - i * (Y1 - Y0) / LINES;
    const int value = bottom + i * stepSize;
    g.text(X0 - 7, y + 5, String(value) + DEGREE, FONT_8pt8b, Align::Right);
    g.text(X1 + 7, y + 5, String(i * 100 / LINES) + "%", FONT_8pt8b);
    if (!i) continue;
    // Zero degrees is a continuous line, if negative values are visible.
    if (value == 0) g.surface.drawFastHLine(X0, y, X1 - X0 + 1, BLACK);
    else for (int k = X0; k <= X1; k += 3) g.surface.drawPixel(k, y, BLACK);
  }
  g.surface.fillRect(X0, Y1, X1 - X0 + 1, 2, BLACK);

  // Forecast humidity, on the scale on the right. No line where it is missing.
  float distance = 0;
  for (int i = 0; i + 1 < points; ++i)
    if (hourly[i].humidity > 0 && hourly[i + 1].humidity > 0)
      drawDashed(g, xOf(i), percentY(hourly[i].humidity), xOf(i + 1),
                 percentY(hourly[i + 1].humidity), distance);

  for (int i = 0; i + 1 < points; ++i)
  {
    const int x0 = xOf(i), y0 = yOf(values[i]), x1 = xOf(i + 1), y1 = yOf(values[i + 1]);
    for (int k = -1; k <= 1; ++k) g.surface.drawLine(x0, y0 + k, x1, y1 + k, BLACK);
  }
  for (int i = 0; i <= HOURS; i += 2)
  {
    g.surface.fillRect(xOf(i), Y1 + 2, 2, 4, BLACK);
    g.text(xOf(i), Y1 + 19, clockTime(hourly[0].dt + i * HOUR), FONT_8pt8b, Align::Center);
  }
  // Icons above the temperature, clear of its highest point nearby.
  for (int i = 1; i + 1 < points; i += 2)
  {
    const int top = std::min({yOf(values[i - 1]), yOf(values[i]), yOf(values[i + 1])});
    const int64_t time = hourly[i].dt;
    g.icon(xOf(i) - ICON / 2, top - ICON - 1,
           getHourlyForecastBitmap32(hourly[i], data.forecast->daily[dayIndex(data, time)]),
           ICON, "hour", BLACK, true);
  }
}

String percent(int value)
{
  return value == UNKNOWN_PERCENT ? String(NO_VALUE) : String(value) + "%";
}

void batteryIcon(Graphics &g, int x, int y, int value, bool charging)
{
  if (value == UNKNOWN_PERCENT)
    g.icon(x, y, battery_alert_90deg_24x24, 24, "battery unknown");
  else
    g.icon(x, y, charging ? battery_charging_full_90deg_24x24 : getBatBitmap24(value), 24,
           "battery");
}

// The project icons have no plug. Crossed out: no external power.
void plugIcon(Graphics &g, int x, int y, bool crossed)
{
  g.mark(x, y, 16, 16, "external power");
  g.surface.fillRect(x + 4, y, 2, 5, BLACK);
  g.surface.fillRect(x + 10, y, 2, 5, BLACK);
  g.surface.fillRect(x + 2, y + 5, 12, 4, BLACK);
  g.surface.fillRect(x + 4, y + 9, 8, 3, BLACK);
  g.surface.fillRect(x + 7, y + 12, 2, 4, BLACK);
  if (!crossed) return;
  for (int i = 0; i < 16; ++i)
  {
    g.surface.drawFastHLine(x + i, y + 15 - i, 2, BLACK);
    if (i < 14) g.surface.drawFastHLine(x + i + 2, y + 15 - i, 2, WHITE);
  }
}

// Mostly icons. Words appear when an icon alone is not enough.
void drawStatus(Graphics &g, const DashboardData &data, const Texts &t)
{
  constexpr int Y = STATUS_LINE + 3, BASE = STATUS_LINE + 20;
  const GFXfont &font = FONT_8pt8b;
  g.surface.drawFastHLine(0, STATUS_LINE, WIDTH, BLACK);

  plugIcon(g, 6, Y + 3, data.power == Power::Battery);
  g.text(28, BASE,
         data.power == Power::Usb ? "USB" : data.power == Power::Battery ? t.noUsb : "USB ?",
         font);

  batteryIcon(g, 92, Y, data.battery, data.charge == Charge::Charging);
  String battery = String(t.in) + " " + percent(data.battery);
  if (data.battery != UNKNOWN_PERCENT)
  {
    if (data.charge == Charge::Charged) battery += String(" ") + t.charged;
    if (data.charge == Charge::Unknown) battery += " ?";
  }
  g.text(120, BASE, battery, font);

  const bool connected = data.wifi == Wifi::Connected;
  g.icon(244, Y, connected ? (data.rssi >= -50   ? wifi_24x24
                              : data.rssi >= -60 ? wifi_3_bar_24x24
                              : data.rssi >= -70 ? wifi_2_bar_24x24
                                                 : wifi_1_bar_24x24)
                 : data.wifi == Wifi::Disabled ? wifi_off_24x24
                                               : wifi_x_24x24, 24, "wifi");
  g.text(272, BASE,
         String("Wi-Fi") + (connected && data.rssi >= -70 ? String()
                            : connected                   ? String(" ") + t.weak
                            : data.wifi == Wifi::Disabled ? String(" ") + t.off
                                                          : String(" ") + t.offlineWord),
         font);

  // Link of the outdoor station: four bars, different from the Wi-Fi icon.
  const int bars = data.link == Link::Good ? 4 : data.link == Link::Fair ? 3
                   : data.link == Link::Weak ? 1 : 0;
  g.mark(378, BASE - 13, 19, 14, "ESP-NOW link");
  for (int i = 0; i < 4; ++i)
  {
    const int h = 5 + i * 3, x = 378 + i * 5, y = BASE + 1 - h;
    if (i < bars) g.surface.fillRect(x, y, 4, h, BLACK);
    else g.surface.drawRect(x, y, 4, h, BLACK);
  }
  g.text(402, BASE,
         String("ESP-NOW") + (bars ? String() : String(" ") + t.offlineWord), font);

  batteryIcon(g, 536, Y, data.outdoorBattery, false);
  g.text(564, BASE, String(t.out) + " " + percent(data.outdoorBattery), font);

  g.text(750, BASE,
         String(t.updated) + " " + (data.now ? clockTime(data.now) : String("--:--")), font,
         Align::Right);
  g.text(WIDTH - SCREEN_MARGIN, BASE, String(data.screen) + "/" + data.screens, FONT_10pt8b,
         Align::Right);
}
}

Comfort comfortOf(float temperature, float humidity)
{
  // Provisional limits, see docs/UI_DESIGN.md. Temperature comes first.
  if (std::isnan(temperature) || std::isnan(humidity)) return Comfort::Unknown;
  if (temperature < 18) return Comfort::Cold;
  if (temperature > 26) return Comfort::Hot;
  if (humidity < 30) return Comfort::Dry;
  if (humidity > 60) return Comfort::Humid;
  return Comfort::Comfortable;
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

void drawDashboard(Graphics &g, const DashboardData &data, const Texts &t,
                   const Settings &settings)
{
  const Units units = settings.units;
  drawHeader(g, data, t);
  drawCurrentIcon(g, data);
  drawClimate(g, 36, true, data.outdoor, t, settings, outdoorNote(data, t, units));
  drawClimate(g, 113, false, data.indoor, t, settings, comfortText(data.indoor, t));
  drawDays(g, data, t, units);
  drawWarnings(g, data, t, units);
  drawDetails(g, data, t, settings);
  drawGraph(g, data, t, settings);
  drawStatus(g, data, t);
}

}
