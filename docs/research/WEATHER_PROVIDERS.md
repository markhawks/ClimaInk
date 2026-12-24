# Weather providers: Open-Meteo and OpenWeatherMap

Date: 2026-12-24. **Analysis approved, nothing here is in the firmware.**

The decisions taken after it are [at the end](#decisions).

- **[C]** confirmed: read in a cited source, or measured on 2026-12-24.
- **[H]** hypothesis: our deduction, still to be verified.

The test requests used the public coordinates of central Rome and of other large cities, never
the location of a user. They were made from a PC, **not from the ESP32-S3**.

## Summary

1. **Open-Meteo is suitable as the default** for personal use. It provides every weather value
   of the Dashboard, without key or registration.
2. **It has no official alerts** [C]. This is the only missing item. The frost warning is
   calculated by ClimaInk and is not affected.
3. **It also covers the Climate Observatory**: five years of history, from the same service.
4. **Attribution is mandatory**, next to the displayed data.
5. The current code cannot simply change address: the format is different, and answers arrive
   in chunks that the existing download code does not decode.
6. A common interface also solves the known problem of missing fields that become 0.

## Comparison

| | Open-Meteo | OpenWeatherMap |
|---|---|---|
| Key | None for non-commercial use [C] | Required, plus a separate One Call 3.0 subscription [C] |
| Free limit | 600 a minute, 5,000 an hour, 10,000 a day, 300,000 a month [C] | 1,000 One Call requests a day, according to the notes in `config.cpp` |
| Commercial use | Paid plan with key [C] | Allowed by their plans, terms not analysed |
| Guarantee | None on the free service [C] | Not analysed |
| Forecast | Up to 16 days, hourly [C] | 48 hours and 8 days [C] |
| Air quality | Concentrations and European index [C] | Concentrations and an index of its own [C] |
| Five years of history | Yes [C] | Not in the requests used today |
| Official alerts | **No** [C] | Yes, for Italy from the Air Force weather service [C] |
| Descriptions in Italian | No, only codes: translated by ClimaInk | Yes |

Today the key requirement is a real obstacle: during this analysis One Call was still refused
with error 401 for lack of the subscription.

## Terms of use

From the [terms](https://open-meteo.com/en/terms), the [licence](https://open-meteo.com/en/licence)
and the [prices](https://open-meteo.com/en/pricing) [C]:

- **Non-commercial:** private or non-profit sites and apps without subscriptions or
  advertising, and personal home automation. **Commercial:** services with subscriptions or
  advertising, and commercial products.
- **Limits apply to each IP address and application.** Each user has their own connection, so
  ClimaInk devices in different homes do not share one limit [H].
- **Data licence:** CC BY 4.0. Credit, link to the licence, and indication of changes. A link
  must be next to the displayed data. The server program is AGPL-3.0, but ClimaInk only uses
  the service, so its licence does not change [H].
- **Air quality:** also requires a clear attribution to the CAMS ENSEMBLE data providers.
  **History:** also requires the Copernicus Climate Change Service one.
- **Privacy:** logs can contain the coordinates and are deleted after 90 days.
- The service can block, without notice, applications that misuse it.

**Not explicit in the terms:** a free open-source device distributed to other people. It is
similar to the personal examples, but a person selling assembled ClimaInk stations would be
commercial [H]. Ask Open-Meteo before a public release.

*Proposal for the attribution.* On the display, "Open-Meteo.com" in small characters in the
status bar. In the web interface and in the README, the complete text with links:

> Weather data by [Open-Meteo.com](https://open-meteo.com/), CC BY 4.0. Air quality: CAMS
> ENSEMBLE data providers. History: Copernicus Climate Change Service. Values converted and
> rounded by ClimaInk.

An e-paper display cannot contain a link: check with Open-Meteo that this solution is enough.

### Cost of a request

A request with more than 10 variables or more than two weeks counts as several calls [C]. The
answer declares its cost in the header `X-RateLimit-Cost`. Measured values [C] agree with:

`max(1, variables / 10) x max(1, days / 14)`

| Request | Variables | Measured cost | Per day, every 30 minutes |
|---|---|---|---|
| Forecast, only the Dashboard values | 25 | 2.5 | 120 |
| Air quality, only the current hour | 11 | 1.1 | 53 |
| History, 1 year of temperatures | 3 | 7.8 | Once |

About 173 calls a day of 10,000. Five years of history cost about 39 calls, once.

## Dashboard data

| Data | Open-Meteo field | Notes |
|---|---|---|
| Temperature, feels like, humidity | `temperature_2m`, `apparent_temperature`, `relative_humidity_2m` | Already in °C |
| Pressure | `pressure_msl` | At sea level. The local sensor remains the source of the Dashboard |
| Wind | `wind_speed_10m`, `wind_gusts_10m`, `wind_direction_10m` | With `wind_speed_unit=ms`, as today |
| Hourly precipitation probability | `precipitation_probability` | **From 0 to 100**, OpenWeatherMap from 0 to 1 |
| Rain and snow | `precipitation`, `rain`, `showers`, `snowfall` | **Snowfall is in cm of snow**, not in mm of water. For the total use `precipitation` |
| Days | `temperature_2m_max`, `temperature_2m_min`, `sunrise`, `sunset`, `precipitation_sum` | With `timeformat=unixtime` |
| Conditions | `weather_code`, `is_day`, `cloud_cover` | See below |
| UV, visibility | `uv_index`, `visibility` | Classic and Weather Outlook |
| Moon, for the night icons | `moonrise`, `moonset`, `moon_phase` | Available [C] |
| Air quality | `pm2_5`, `pm10`, `nitrogen_dioxide`, `ozone`, `sulphur_dioxide`, `european_aqi` | See below |
| Official alerts | - | **Not available** |

The two services use different models: when the provider changes, small differences in all the
values are normal.

### European Air Quality Index

Open-Meteo provides [an index called European AQI](https://open-meteo.com/en/docs/air-quality-api),
from 0 to over 100 in steps of 20 for each level. The number is not the EAQI level from 1 to 6
that ClimaInk shows, but the levels are the same.

**Cross-check of the ClimaInk limits** [C]: 16,104 hourly values for each pollutant, in 11 cities,
compared with the index of Open-Meteo.

| Pollutant | Same level | Differences |
|---|---|---|
| O3 | 100% | None |
| SO2 | 99.0% | Just above a limit |
| NO2 | 97.7% | Just above a limit |
| PM10 | 97.0% | Just above a limit |
| PM2.5 | 96.5% | Just above a limit |

The differences come from the rounded index of Open-Meteo: 5.2 of PM2.5 is still 20, "good", for
them and already "fair" for ClimaInk. This confirms from a second source the NO2 and SO2 limits that
were still doubtful, except the last one of SO2, 275, never reached in the sample.

*Proposal:* always calculate the level from the concentrations, with the same code for all the
providers.

## Weather codes and icons

Open-Meteo uses [WMO codes](https://open-meteo.com/en/docs), OpenWeatherMap its own. The existing icons cover
all of them:

| WMO | Meaning | Common condition | Icon group, as the OpenWeatherMap code |
|---|---|---|---|
| 0 | Clear | Clear | 800 |
| 1 | Mainly clear | MostlyClear | 801 |
| 2 | Partly cloudy | PartlyCloudy | 802 |
| 3 | Overcast | Overcast | 804 |
| 45, 48 | Fog, rime fog | Fog | 741 |
| 51, 53, 55 | Drizzle | Drizzle | 300, 301, 302 |
| 56, 57, 66, 67 | Freezing drizzle and rain | FreezingRain | 511 |
| 61, 63, 65 | Rain | Rain | 500, 501, 502 |
| 71, 73, 75, 77 | Snow, snow grains | Snow | 600, 601, 602 |
| 80, 81, 82 | Rain showers | Showers | 520, 521, 522 |
| 85, 86 | Snow showers | SnowShowers | 600, 602. Not 621: it has the rain and snow icon |
| 95, 97 | Thunderstorm | Thunderstorm | 211, 212 |
| 96, 99 | Thunderstorm with hail | Hail | 211. The project also has unused hail icons |
| Others | - | Unknown | N/A icon |

- Codes 96 and 99 come only from the models that forecast hail.
- Smoke, dust, sand, squalls and tornadoes do not exist in this list: those icons would never
  appear with Open-Meteo.
- The day, night, clouds and wind variants still work, with `is_day`, `cloud_cover`,
  `cloud_cover_mean` for the days, and the wind.

## Network, RAM and flash

Measured on the PC with the ArduinoJson version of the firmware [C]:

| Answer | Size | Peak memory of the parser, PC |
|---|---|---|
| Open-Meteo forecast, only the Dashboard values | 3.7 KB | 14 KB |
| Open-Meteo forecast, 41 variables | 5.4 KB | 19 KB |
| Open-Meteo air quality, current hour | 0.8 KB | 5 KB |
| Open-Meteo history, 1 year | 9.7 KB | 25 KB |
| Open-Meteo history, 5 years with precipitation | 67 KB | 178 KB |
| OpenWeatherMap forecast, **simulator data** | 18.9 KB | 42 KB |
| OpenWeatherMap air quality, simulator data | 3.4 KB | 13 KB |

- The PC uses 64-bit pointers: the ESP32-S3 should need about half [H]. To be measured on the
  board.
- Traffic: about 0.24 MB a day for both answers every 30 minutes, without the TLS connection.
- **Permanent RAM:** the current structures use 7,408 bytes for the forecast and 1,064 for air
  quality [C], plus the texts in dynamic memory. The proposed ones use 3,600 and 32 bytes, with
  no texts [C, on the PC].
- **Flash:** the current parser and download function use about 6.5 KB [C]. A second provider with
  its certificate should add 10 to 20 KB [H], negligible in 6.25 MB.
- The history must be downloaded **one year at a time**, in PSRAM, then saved: past values
  do not change.

Technical points:

1. **Chunked answers.** The length is not declared [C]. `HTTPClient::getStream()`, used by
   the firmware, returns the raw stream with the chunk sizes [C]. The parser then reads the first
   size, such as `144`, as a valid number and **reports success with no data** [C, on the PC]. With HTTP/1.0 the answer is not
   chunked [C]: `http.useHTTP10(true)` is the simplest solution.
2. **Certificates.** Open-Meteo uses Let's Encrypt [C]. All three chains lead to ISRG Root X1, valid
   until 2035 as a root, but with new intermediate authorities. The
   library of the firmware supports TLS up to 1.2: all three servers accept it, and X1 alone is
   enough today [C, from the PC]. Include X1 and X2, 2.7 KB. The OpenWeatherMap root in the firmware is still
   valid [C].
3. **Three addresses:** `api`, `air-quality-api` and `archive-api`. Each new address needs a new
   TLS connection.
4. **Errors:** HTTP 400 with `{"error": true, "reason": ...}` [C]. Unlike OpenWeatherMap, one
   wrong name of a variable cancels the whole answer.

## Missing fields

Open-Meteo sends lists of the same length for all the variables, with `null` where a value does
not exist [C]. In the tests:

- the automatic choice of the model had no missing value, also at 16 days;
- the Italian model ARPAE, chosen explicitly, gives no precipitation probability and no
  visibility, and no temperature beyond its horizon;
- ERA5 has `null` for the last 5 days.

*Proposals:* use the automatic choice, do not select a single model. Read `null` and absent
fields as `NAN`, never as 0, for every provider. **This would also remove the present ambiguity of
OpenWeatherMap**, where wind, UV index, visibility, precipitation probability and pollutants
become 0 if they are missing. The renderer must accept `NAN` everywhere: Classic does not do so
today.

## Historical data

[Historical Weather API](https://open-meteo.com/en/docs/historical-weather-api), daily values, central Rome,
from 2021-12-24 to 2026-12-23 [C]:

| Data set | Resolution | Missing | Average |
|---|---|---|---|
| Automatic | Combination | None | 17.31 °C |
| ECMWF IFS | 9 km | Minimum and maximum for over 3 years | 17.31 °C |
| ERA5 | 25 km | Last 5 days | 17.95 °C |
| ERA5-Land | 11 km | Last 5 days, all precipitation | 17.21 °C |

**The data sets differ by up to 0.7 °C on the same place**, as much as many climate anomalies. So:

- choose one data set and never mix them. *Proposal:* ERA5, the same method since 1940;
- compare each value with the average **of the same data set**. The local BME280 compared with
  ERA5 would show the position of the sensor, not the climate;
- the last 5 days are shown as not available yet;
- these are model reconstructions for an area, not measurements of a station: the interface must
  say so.

## Official alerts

Open-Meteo has none. Options examined:

| Option | For | Against |
|---|---|---|
| **A. No alerts, declared explicitly** | Simple. The ClimaInk frost warning remains | No official alerts |
| B. OpenWeatherMap only for alerts | Existing code | Needs key and subscription: loses the main advantage |
| **C. MeteoAlarm** | No key. The Italian source is the same as OpenWeatherMap: Air Force weather service. Texts in Italian and English [C] | Only regions, not provinces. One more service and format |
| D. Civil Protection bulletins | Official, CC BY 4.0, 156 zones | Hydrogeological risk only, daily, format not documented in the page |

[MeteoAlarm feed for Italy](https://feeds.meteoalarm.org/feeds/meteoalarm-legacy-atom-italy) [C]:
31 KB of XML with 20 alerts, filtered by region code such as `IT001`. The Italian text is in a second
document for each alert, about 4 KB. The terms are "equivalent to CC BY 4.0" with additional
requirements for redistribution: **their page was not readable automatically and must be read
before using the service.**

*Proposal:* A in the first version, with the text "Official alerts not available with this provider"
and never "No weather warnings", which would be false. Then C as a separate module, usable with
both providers.

## Common interface

Principles:

- The rest of the program does not know which service is in use, nor its codes or units.
- One neutral model, with fixed sizes and no texts: Celsius, m/s, mm, Unix time.
- A missing value is `NAN`, never 0.
- After an error the last good data is still there, with its age.
- Forecast, air quality, history and alerts are four interfaces, with separate settings. One class
  can implement several of them.

Draft, compiled on the PC only:

```cpp
#pragma once
#include <cmath>
#include <cstdint>

namespace climaink
{

enum class Provider : uint8_t { None, OpenMeteo, OpenWeatherMap }; // the number is saved

// The meaning, not the code of a service. The renderer chooses the icon.
enum class Condition : uint8_t
{
  Unknown, Clear, MostlyClear, PartlyCloudy, Overcast, Fog, Drizzle, FreezingRain,
  Rain, Showers, Sleet, Snow, SnowShowers, Thunderstorm, Hail, Dust, Squall, Tornado
};

enum class FetchStatus : uint8_t
{
  Ok, NoNetwork, Timeout, Unauthorized, LimitReached, ServerError, BadRequest, Incomplete
};

// NAN or 0 seconds: the service did not provide the value. Never a zero instead.
// Celsius, %, hPa at sea level, m/s, mm, metres, ug/m3, Unix time in UTC.
struct Conditions
{
  int64_t time = 0;
  float temperature = NAN, feelsLike = NAN, humidity = NAN, pressure = NAN;
  float clouds = NAN, windSpeed = NAN, windGust = NAN, windDirection = NAN;
  float uvIndex = NAN, visibility = NAN;
  float precipitationProbability = NAN, rain = NAN, snowWater = NAN;
  Condition condition = Condition::Unknown;
  int8_t daylight = -1; // 1 day, 0 night, -1 unknown
};

struct Day
{
  int64_t time = 0, sunrise = 0, sunset = 0;
  float minimum = NAN, maximum = NAN, precipitationProbability = NAN;
  float rain = NAN, snowWater = NAN, uvIndex = NAN, clouds = NAN;
  Condition condition = Condition::Unknown;
};

struct Forecast
{
  static constexpr int HOURS = 48, DAYS = 8;
  int64_t received = 0; // the age of the data is calculated from here
  Provider source = Provider::None;
  Conditions current, hours[HOURS];
  Day days[DAYS];
  uint8_t hourCount = 0, dayCount = 0;
};

struct AirData
{
  int64_t time = 0, received = 0;
  Provider source = Provider::None;
  float pm2_5 = NAN, pm10 = NAN, no2 = NAN, o3 = NAN, so2 = NAN; // the index is ours
};

struct DailyHistory // one year at a time, from the oldest day
{
  static constexpr int DAYS = 366;
  int64_t firstDay = 0;
  uint16_t count = 0;
  float minimum[DAYS], maximum[DAYS], mean[DAYS];
};

struct ProviderInfo
{
  Provider id;
  const char *name, *attribution, *link; // the text required by the licence
  bool needsKey, commercialUse;
  uint16_t minimumMinutes; // shortest update interval allowed
};

// Four services with separate settings. A class can implement more than one of them.
// The result changes only with Ok: after an error the last good data is still there.
class ForecastProvider
{
public:
  virtual ~ForecastProvider() = default;
  virtual const ProviderInfo &info() const = 0;
  virtual FetchStatus fetchForecast(Forecast &result) = 0;
};

class AirQualityProvider
{
public:
  virtual ~AirQualityProvider() = default;
  virtual const ProviderInfo &info() const = 0;
  virtual FetchStatus fetchAir(AirData &result) = 0;
};

class HistoryProvider
{
public:
  virtual ~HistoryProvider() = default;
  virtual const ProviderInfo &info() const = 0;
  virtual FetchStatus fetchYear(int year, DailyHistory &result) = 0;
};

struct Alert
{
  int64_t start = 0, end = 0;
  uint8_t level = 0;
  char event[64] = "";
};

class AlertProvider
{
public:
  virtual ~AlertProvider() = default;
  virtual const ProviderInfo &info() const = 0;
  virtual FetchStatus fetchAlerts(Alert *alerts, int maximum, int &count) = 0;
};

}
```

Notes:

- `HTTPClient` and the parser stay inside each provider. Parsing is a separate function that receives
  a stream, so the simulator can test it with files, as today.
- For each service a function returns one of the static objects: no dynamic memory. No alert
  provider means "not available", never "no alerts".
- The provider sets the condition, and a single table chooses the icon and the translated text.
- `minimumMinutes` protects from excessive requests, whatever the user selects.
- The data must carry the provider that produced it. After a change of provider the old data is
  removed, not mixed.

### Selection, settings and migration

Moved to [ARCHITECTURE.md](../ARCHITECTURE.md#decided-weather-providers) and to the
[implementation plan](../WEATHER_PROVIDER_PLAN.md).

## Decisions

Taken by the project owner on 2026-12-24, after this analysis:

1. Open-Meteo is the default after the migration and its tests. OpenWeatherMap stays supported.
2. One neutral data model. Separate providers for forecast, air quality, history and alerts.
3. ERA5 is the first historical data set, with its resolution and delay documented.
4. No automatic change of provider. The previous data stays, with its age.
5. Without a dedicated service the official alerts are not available. The ClimaInk frost warning
   does not depend on them.
6. Attributions as required by the licences. Terms to be checked before a public release.

Still open: position of the attribution on the display, the question to Open-Meteo about devices
distributed to others, and the terms of MeteoAlarm.

## Sources

- Open-Meteo: [terms](https://open-meteo.com/en/terms), [licence](https://open-meteo.com/en/licence),
  [prices](https://open-meteo.com/en/pricing), [forecast](https://open-meteo.com/en/docs),
  [air quality](https://open-meteo.com/en/docs/air-quality-api),
  [history](https://open-meteo.com/en/docs/historical-weather-api)
- OpenWeatherMap: [One Call 3.0](https://openweathermap.org/api/one-call-3),
  [air pollution](https://openweathermap.org/api/air-pollution)
- MeteoAlarm: [feeds](https://feeds.meteoalarm.org/)
- Civil Protection:
  [bulletins](https://github.com/pcm-dpc/DPC-Bollettini-Criticita-Idrogeologica-Idraulica)
