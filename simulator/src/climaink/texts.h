// SPDX-License-Identifier: GPL-3.0-or-later
// Texts of the ClimaInk screens. A new language is a new function that fills this
// structure, starting from the original locale file where it has the text.
#pragma once

namespace climaink
{

struct Texts
{
  // From the original locale files.
  const char *const *days;     // abbreviated, from Sunday
  const char *const *months;   // abbreviated
  const char *const *compass;  // 32 points
  const char *const *european; // European air quality, 5 levels
  const char *sunrise, *sunset, *wind, *humidity, *pressure, *airPollution;
  const char *wifiExcellent, *wifiGood, *wifiFair, *wifiWeak;

  // New.
  const char *updated, *timeUnknown;
  const char *outdoor, *indoor, *old, *offline, *forecast;
  const char *frostWarning, *expected, *noWarnings, *warningsUnavailable;
  const char *rising, *steady, *falling, *trendUnknown;
  const char *next12Hours, *temperature, *precipitation;
  const char *forecastUnavailable, *notAvailable;
  const char *usb, *battery, *powerUnknown;
  const char *charging, *charged, *unknown;
  const char *wifiDisconnected, *wifiDisabled;
  const char *linkGood, *linkFair, *linkWeak;
};

const Texts &textsEnGB();

}
