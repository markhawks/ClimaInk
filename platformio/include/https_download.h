// SPDX-License-Identifier: GPL-3.0-or-later
// HTTPS download shared by the weather providers. See docs/WEATHER_PROVIDER_PLAN.md.
#pragma once
#include <Arduino.h>
#include <functional>
#include "weather.h"

namespace climaink
{

struct DownloadReport
{
  int httpStatus = 0; // negative: error of the HTTP library
  int attempts = 0;
  uint32_t milliseconds = 0; // of the last attempt
  size_t bytes = 0;          // read by the parser
  String cost;               // X-RateLimit-Cost, if the service declares it
};

// One connection at a time, closed at the end. The certificate is always verified, so the time
// must be known. It repeats only the errors that can disappear alone. The path contains the
// coordinates: it is never printed.
FetchStatus httpsDownload(const char *host, const String &path, const char *authorities,
                          const std::function<FetchStatus(Stream &)> &parse,
                          DownloadReport &report);

}
