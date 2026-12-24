// SPDX-License-Identifier: GPL-3.0-or-later
// Texts of the ClimaInk screens. A new language is a new function that fills this
// structure, starting from the original locale file where it has the text.
#pragma once

namespace climaink
{

struct Texts
{
  // From the original locale files.
  const char *const *days;       // abbreviated, from Sunday
  const char *const *fullDays;
  const char *const *fullMonths;
  const char *const *compass;    // 32 points
  const char *const *caqi;       // 5 levels
  const char *sunrise, *sunset, *wind, *humidity, *pressure, *airQuality;
  const char *feelsLike;

  // New.
  const char *const *eaqi; // 6 levels
  const char *updated, *timeUnknown, *placeUnknown;
  const char *comfortable, *dry, *humid, *cold, *hot, *comfortUnknown;
  const char *outdoor, *indoor, *old, *offline, *forecast, *fromForecast;
  const char *frostWarning, *expected, *noWarnings, *noFrost, *warningsUnavailable;
  const char *rising, *steady, *falling, *trendUnknown;
  const char *next12Hours, *temperature, *temperatureShort;
  const char *precipitation, *precipitationShort;
  const char *forecastUnavailable, *notAvailable;
  const char *noUsb, *in, *out, *charged, *off, *offlineWord, *weak;
};

const Texts &textsEnGB();

}
