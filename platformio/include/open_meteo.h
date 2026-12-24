// SPDX-License-Identifier: GPL-3.0-or-later
// Open-Meteo requests and answers. No network here: the same code runs in the tests on a PC.
#pragma once
#include <Arduino.h>
#include "weather.h"

namespace climaink
{

String openMeteoForecastPath(const String &latitude, const String &longitude);
String openMeteoAirPath(const String &latitude, const String &longitude);

// The result changes only with FetchStatus::Ok.
FetchStatus parseOpenMeteoForecast(Stream &json, int64_t received, Forecast &result);
FetchStatus parseOpenMeteoAir(Stream &json, int64_t received, AirData &result);

Condition fromWmo(int code); // weather codes of the World Meteorological Organization

}
