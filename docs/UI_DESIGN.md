# User interface design

**Requirements registered on 2026-12-24.** The first version of the Dashboard exists in the
simulator only. The firmware still draws the original dashboard.

Points marked *proposal* are not requirements and need the project owner's approval.

## Requirements

| Area | Requirement |
|---|---|
| Language | British English by default, Italian selectable from the web server, ready for more translations |
| Units | Metric by default, imperial selectable |
| Date format | Configurable independently of the language |
| Location | City, province, region, country, coordinates and time zone, all configurable |
| Layouts | New **ClimaInk** layout by default, original layout kept as **Classic**. Both follow the language and units selected from the web server |
| Clock | No clock and no refresh every minute. Date and time of the last update stay visible |
| Screens | Dashboard, Weather Outlook, Climate Observatory, Garden Monitor, with navigation |
| Reliability | Offline sensors and old data are always reported explicitly |

## Layouts

| | ClimaInk | Classic |
|---|---|---|
| Default | Yes | No |
| Content | The four screens below | The original upstream dashboard, one screen |
| Main graph | 12 hours | 24 hours, as today |
| Purpose | ClimaInk features | Continuity with the upstream project |

Classic keeps the original appearance. *Proposal:* it shows old data and offline sensors in
the original status bar, which already has room for a message. The simulator images in
`simulator/expected/` are the reference for Classic.

## Screens

The button and the gesture sensor move to the next screen, in this order. After a
configurable time the display returns to the Dashboard. The current position is always
visible, for example `1/4`.

| # | Screen | Content | Data available from |
|---|---|---|---|
| 1 | Dashboard | See below | M2, frost calculation from M5 |
| 2 | Weather Outlook | Longer hourly graph, daily details, wind, rain, UV, visibility | M3 |
| 3 | Climate Observatory | Comparison with the previous five years, monthly trends, anomalies, local history | M4 |
| 4 | Garden Monitor | Frost risk, wind, rain, irrigation advice, soil moisture in the future | M5 |

*Proposal:* a screen joins the navigation only when its data exists. Until then the counter
shows the available screens only, for example `1/2`.

*Proposal:* returning to the Dashboard takes 2 minutes and uses a refresh only if the
display is not in standby.

### Dashboard

**Revision 3, provisional, not approved yet.** The simulator draws it with invented data. It
is not in the firmware.

![ClimaInk Dashboard](../simulator/expected/climaink/normal.png)

**Icons first.** By default the Dashboard shows icons and values, without names. The setting
*Show descriptive labels* restores them:

| | Off, default | On |
|---|---|---|
| Outdoor and indoor | Tree and house | Also the names |
| Sunrise, sunset, wind, pressure, air quality | Icons | Also the names |
| Graph | Full names in the legend | "Next 12 hours" and a shorter legend |

Units, wind direction, pressure trend, air quality level and scale, comfort, feels like and
every message about old or missing data are information, not labels: they are always visible.
The images with the names are in
[simulator/expected/climaink-labels/](../simulator/expected/climaink-labels/).

The two modes differ only in `descriptiveLabels`, in the `Settings` structure that the
renderer receives. The future web server only has to save that value in NVS and pass it to
the renderer. The choice is independent of language, units and air quality scale.

The outdoor icon is a tree because a sun or a cloud would look like the weather. The project
icons have no tree, so it is drawn by the code.

All the cases, such as offline sensors and old forecasts, are in
[simulator/expected/climaink/](../simulator/expected/climaink/). Those images are only a
reference for the automatic tests: they change if the project owner asks for a different
layout. The code is in
`simulator/src/climaink/`. It depends only on the firmware headers and receives the data and
the drawing surface as parameters, to be moved to the firmware later.

| Element | Source | Notes |
|---|---|---|
| Product name, location, date | Settings, NTP | "ClimaInk" is separate from the configured location. Without one: "Location not set" |
| Current weather icon | Forecast service | Original icon, reduced by 15% while drawing |
| Outdoor temperature and humidity | Outdoor station | One group: humidity is below the unit of the temperature. Measured value, never silently replaced, see below |
| Feels like | Forecast service | Marked "(forecast)": it is an estimate of the service, not a measurement |
| Indoor temperature and humidity | BME280 | As above |
| Indoor comfort | Calculated from the BME280 values | Provisional limits, see below |
| Pressure and trend | BME280 | See below |
| 12-hour graph | Forecast service | Temperature, humidity, precipitation probability, see below |
| Five-day forecast | Forecast service | Icon, maximum, minimum, precipitation |
| Sunrise, sunset, wind | Forecast service | |
| Air quality | Air pollution service | EAQI by default, see below |
| Frost warning | ClimaInk calculation, M5 | Full width, 21 pixels high. The simulator uses a preview: lowest forecast temperature of the next 24 hours, if 0 °C or less. Without warnings the area says so |
| Official alerts | Dedicated service, optional | See [the states](#warning-area). Only the first one, with the total number |
| Last update | Display | Time in the status bar, date at the top |

If the outdoor station is offline, its values are `--` and the forecast temperature is in the
line below, with the label "Forecast": measured and estimated values are never confused
(*proposal*).

With an old forecast, the icon, the wind and the graph start from the current hour, not from
the hour of the download.

#### Warning area

The frost warning of ClimaInk and the official alerts are **independent**: one never replaces or
hides the other.

| Frost, calculated by ClimaInk | Official alerts | Text |
|---|---|---|
| Expected | Present | Both, side by side |
| Expected | None, or no service | Frost only |
| Not expected | Present | Official alert only |
| Not expected | None | "No weather warnings" |
| Not expected | **No service** | "No frost expected", and "Official alerts not available" |
| Forecast missing | Any | "Frost risk not available", with the alerts if present |

"No weather warnings" is allowed only if a service of official alerts has really answered.
The row "no service" is drawn with the data of the board. **The last row is not drawn yet**: without
a forecast the area says "Warnings not available".

#### Source of the data

The Dashboard shows the attribution required by the provider in short form, for example
"Open-Meteo.com": small text on the left of the legend of the graph or, with an old forecast, below the
five days, next to its age (position to be approved). The complete
texts are in the web interface. After an error the previous data stays, with its age: the provider
never changes by itself.

#### Indoor comfort

A word below the indoor temperature. The first true condition decides:

| Word | Condition, on the unrounded values |
|---|---|
| Cold | Below 18 °C |
| Hot | Above 26 °C |
| Dry | Humidity below 30% |
| Humid | Humidity above 60% |
| Comfortable | All the other cases |

These limits are **provisional** and chosen for this project: they are a simple indication,
not a comfort standard or health advice. They do not consider season, clothing or air speed.
In the future they should be configurable, with a small margin that stops the word from
changing at every reading near a limit. Without both values, or with the sensor offline, the
Dashboard shows "Comfort not available".

#### Pressure trend

The real trend **must be calculated from the history of the local sensor**, never from the
weather service. In the simulator it is only a value written in the scenario. In the firmware:

- compare readings of the same BME280, for example over 3 hours (*proposal*);
- show "Trend unknown" until the history is long enough, after a restart or with gaps;
- use the same altitude correction for all the readings.

The upstream dashboard shows the pressure of the weather service. The local value must be
corrected for altitude to be comparable with it.

#### 12-hour graph

| Quantity | Drawing | Scale |
|---|---|---|
| Temperature | Thick continuous line | Left, dynamic |
| Forecast humidity | Thin dashed line | Right, 0-100% |
| Precipitation probability | Dotted area for each hour | Right, 0-100% |

- The temperature scale follows the data in regular steps, also below zero. When 0° is
  inside the graph its line is continuous.
- Missing humidity gives no line, and the legend shows "Humidity --".
- The upstream parser turns a missing field into 0. ClimaInk treats 0% humidity and 0 K as
  missing. A missing precipitation probability cannot be told apart from a real 0%: the
  firmware parser must be extended for this.

#### Air quality index

The default is the **European Air Quality Index (EAQI)** of the European Environment Agency.
The scale is a setting of its own, `AirScale`, independent of language and units, ready to be
selected from the web server. The screen always shows the name of the scale.

Three different indices are easy to confuse:

| Index | Values | Use in ClimaInk |
|---|---|---|
| EAQI, European Environment Agency | 6 levels, from Good to Extremely poor | Default, calculated by ClimaInk |
| CAQI, in the upstream library and in the ["Europe" table of OpenWeatherMap](https://openweathermap.org/api/air-pollution-index-levels) | 0 to over 100, 5 levels | Second scale already prepared, always named CAQI. Classic uses the scale of its language |
| `main.aqi` of OpenWeatherMap | 1 to 5 | Not used |

EAQI limits, hourly concentrations in µg/m³. The worst pollutant decides the level:

| Level | PM2.5 | PM10 | NO2 | O3 | SO2 |
|---|---|---|---|---|---|
| 1 Good | 0-5 | 0-15 | 0-10 | 0-60 | 0-20 |
| 2 Fair | 6-15 | 16-45 | 11-25 | 61-100 | 21-40 |
| 3 Moderate | 16-50 | 46-120 | 26-60 | 101-120 | 41-125 |
| 4 Poor | 51-90 | 121-195 | 61-100 | 121-160 | 126-190 |
| 5 Very poor | 91-140 | 196-270 | 101-150 | 161-180 | 191-275 |
| 6 Extremely poor | over 140 | over 270 | over 150 | over 180 | over 275 |

**Source, 2026-12-24:** [AQI Hub](https://aqihub.info/indices/eu), which reports the current
hourly method of the agency. The [official page](https://airindex.eea.europa.eu/AQI/index.html)
was not reachable that day. A search extract of it confirmed all the PM2.5, PM10 and O3
limits, but only the first and the last limit of NO2 and SO2. A comparison with the
index of Open-Meteo then confirmed all the limits except the last one of SO2, see
[WEATHER_PROVIDERS.md](research/WEATHER_PROVIDERS.md#european-air-quality-index). **Check the
official table before using it in the firmware.** The "1/6" number is a ClimaInk notation for the level.

**Compatibility of the provider.** The
[Air Pollution API](https://openweathermap.org/api/air-pollution) of OpenWeatherMap provides
the five pollutants, every hour and in µg/m³: units and period are those required. The
firmware already downloads them. Limits of the result:

- The concentrations are for the coordinates, not readings of an official station. The result
  can differ from the map of the agency: it is an EAQI calculated by ClimaInk.
- Values between two bands, such as 5.4, belong to the worse one. This is a ClimaInk choice.
- If PM2.5, PM10 or NO2 is missing, the index is not available, because it could look better
  than it is. A missing O3 or SO2 cannot be told apart from a real zero with the current
  parser, to be extended in the firmware.

**Texts.** Each text uses the largest font that fits its space. A test draws every scenario
in metric and imperial units, with both air quality scales, with and without
descriptive labels, and fails if a text is shortened, leaves the screen or is less
than 2 pixels from another element. The text of an official alert is free: if it is too long
even for the smallest font, it ends with "...".

### Status indicators

| Indicator | States | Available with |
|---|---|---|
| Power source | USB, battery, unknown | Future power hardware |
| Battery | Percentage, unknown | Future power hardware |
| Charging | Charging, complete, not charging | Future power hardware |
| Wi-Fi | Excellent, good, fair, weak, disconnected, disabled | Today, except "disabled" |
| ESP-NOW link | Good, fair, weak, offline | Outdoor station, M2 |
| Outdoor battery | Percentage, unknown | Outdoor station with battery |

The bar uses compact icons. A word is added only where the icon is not enough:

| Indicator | Drawing |
|---|---|
| Power source | Plug and "USB", crossed plug and "No USB", "USB ?" if unknown |
| Indoor battery | "In" and percentage. A bolt while charging, "full" when complete, "?" if the charging state is unknown |
| Wi-Fi | Arcs for the signal, with "weak", "offline" or "off" when needed |
| ESP-NOW link | Four bars, empty with "offline" |
| Outdoor battery | "Out" and percentage |
| Last update | "Updated" and time, `--:--` if the time is unknown |
| Screen | Number and total, such as `1/4` |

An unknown value is shown as `--` or `?`, never as zero or empty.

**ESP-NOW quality.** In the installed ESP-IDF 4.4.7 the ESP-NOW receive function provides
sender, data and length, but not the signal strength. Options:

1. *Proposal:* number each message and measure how many arrive. It also detects losses that
   the signal strength does not explain, and needs no special radio mode.
2. Read the signal strength in promiscuous mode: possible, but more complex and with more
   radio activity.
3. Update to a newer ESP-IDF, which provides it: a large change, not for this purpose.

The outdoor station sends its battery level in the same message.

## Old data and offline sensors

"Old" means that the last value is still shown but is late. "Offline" means that there is no
usable value.

| Data | Old after | Offline after | Shown as |
|---|---|---|---|
| Indoor sensor | - | First failed reading, repeated once | `--` and "Sensor offline" |
| Outdoor station | 3 missed messages | 6 missed messages | Old: value with age. Offline: `--` |
| Forecast | 2 update intervals | 12 hours | Old: "Forecast 3 h old". Offline: message instead of the graph |
| Air quality | 2 update intervals | 24 hours | As the forecast |

The limits are a *proposal*. They follow the configured intervals, so power saving does not
create false reports.

This is needed: the simulator scenario `stale_forecast` shows that the original dashboard
draws an 8-hour-old forecast as if it were current.

A network error must not hide valid data. The full-screen errors of upstream are kept only
when there is nothing to show, for example at the first start.

## Refresh without the clock

- The display changes only when a visible value changes, at most every 5 minutes with
  presence. In power saving, at most every 15.
- "Updated" is the time of the last display update, and the date at the top is its date. **It never causes a refresh by
  itself**, otherwise it would be a clock again.
- When a value has been verified but has not changed, the time on the screen stays the old
  one. This is correct and is not a sign of old data, which has its own indication.
- Changing screen is a refresh. *Proposal:* use a full refresh, since almost all the pixels
  change.
- Numbers and decimals are those shown: if 20.61 becomes 20.64 and the screen shows 20.6,
  there is no refresh.

The effect on the panel is in [EPAPER.md](research/EPAPER.md): at most 288 updates per day,
within all the vendor limits known so far.

## Localization

### What the original project offers

Verified in the source at commit `df94b26d`:

| Item | Finding |
|---|---|
| Languages | 10 files in `platformio/include/locales/`, including British and American English and Italian |
| Selection | At **compile time**, with `LOCALE` in `config.h`. One language in each firmware |
| Content | Interface texts, day and month names, date formats, air quality texts, alert keywords |
| Italian translation | Complete for the dashboard. Some messages are still in English, such as "not found" and "read failed". Air quality texts are in Italian only for the European scale, in French for the others |
| Characters | Fonts contain 0x20 to 0xFF, Western European encoding. No Cyrillic, Greek or Asian alphabets |
| Weather alerts | According to the upstream notes, always in English |
| New texts | "Offline", "old data", power, ESP-NOW and garden texts do not exist |

### How to select the language at runtime

The text tables can be reused, the selection method cannot. In a test outside the project,
**the original British and Italian files, unmodified, were compiled together in the same
program** and gave "Thursday, Feels Like" and "giovedì, Percepiti". The air quality tables
needed different names, obtained with macros, because they are declared for C.

*Proposal:*

1. Keep the original files as the source of the translations and load several of them.
2. A `Localization` module returns the texts of the selected language. ClimaInk texts are in
   a separate file for each language.
3. If a text is missing, use English and never an empty string.
4. Correct the missing Italian texts, and offer the corrections to upstream.
5. New Western European languages need only their files. Other alphabets also need fonts.

The space is small: a few tens of KB for some languages, with more than 5 MB free in the app
partition.

The default is **British** English (`en_GB`). The date format is a separate setting: today
it is part of each language file, so it must be separated from the texts.

The logs on the serial port and the source code stay in English.

## Units

Verified in the source: `conversions.cpp` already contains all the conversions needed, but
the units are selected at **compile time**. `renderer.cpp` contains 62 conditional
directives on them.

| Quantity | Metric, default | Imperial |
|---|---|---|
| Temperature | °C | °F |
| Wind | km/h | mph |
| Pressure | hPa | inHg |
| Precipitation | mm | in |
| Visibility | km | mi |

*Proposals:*

- Data is always stored in one internal unit. Conversion happens only when drawing.
- The conversion functions are reused. New code formats the values for the ClimaInk
  screens, without conditional directives.
- Units are independent of the language. The 12 or 24-hour format is also a separate
  setting, 24 hours by default.
- Frost thresholds are stored in °C and shown in the selected unit.

**Classic and runtime selection.** The original renderer cannot change units or language
while running. Options:

| Option | Advantages | Disadvantages |
|---|---|---|
| **A. Replace its directives with runtime checks** | One Classic screen with all the settings | Changes many lines of an upstream file: future updates are harder to merge |
| B. Classic with units fixed at compile time | No changes to the file | Web settings have no effect on Classic |
| C. Compile it twice, metric and imperial | Small changes | Duplicated code and fonts |

The project owner requires language and units selectable at runtime from the web server also
in Classic, which excludes B. **A** is the planned solution, in small steps, checking at each step that the simulator images do not
change. Upstream could accept it as an improvement.

## Location

| Setting | Use |
|---|---|
| City, province, region, country | Shown on the display and in the web interface |
| Latitude, longitude | Weather services, sunrise and sunset |
| Time zone | Local time and daylight saving time |

- Today the city, the coordinates and the time zone are fixed at compile time. Province,
  region and country do not exist.
- The displayed names are independent of the coordinates: only the coordinates decide the
  forecast.
- The ESP32 needs the time zone as a rule, for example `CET-1CEST,M3.5.0,M10.5.0/3`.
  *Proposal:* the user selects `Europe/Rome` and the web interface saves both the name and
  the rule. The upstream configuration refers to a
  [list of rules](https://github.com/nayarsystems/posix_tz_db).
- *Proposal:* a city search with the OpenWeatherMap
  [geocoding service](https://openweathermap.org/api/geocoding-api) fills in the
  coordinates and some names. The user can correct every field, and the province must be
  entered by hand if the service does not return it.
- The real location is private: it stays in NVS, never in the repository, in the logs or in
  the simulator scenarios.

## Settings

Saved in NVS and changed from the web server.

| Setting | Default |
|---|---|
| Layout | ClimaInk |
| Language | British English |
| Date format | Day, month, year (*proposal*) |
| Units | Metric |
| Air quality scale | EAQI |
| Provider of forecast, air quality, history and alerts | Separate settings, see [ARCHITECTURE.md](ARCHITECTURE.md#decided-weather-providers) |
| Show descriptive labels | No |
| Time format | 24 hours |
| City, province, region, country, coordinates | Not configured |
| Time zone | UTC until configured (*proposal*) |
| Return to the Dashboard | 2 minutes (*proposal*) |

After a change the display is redrawn once.

## Development in the simulator

The screens can be browsed in the [Live Display Simulator](LIVE_SIMULATOR.md).

The simulator can validate the new screens before the display arrives. *Proposal*, each step
to be authorized:

1. Classic images in English and Italian, metric and imperial.
2. Done, to be approved: Dashboard in British English with metric units, and scenarios for
   offline outdoor station, weak links, unknown battery and long names.
3. Italian texts and warnings in both languages.
4. The other screens, when their data is available.

Long texts are the main risk for the layout: Italian labels are often longer than the
English ones.

## Decisions needed

1. Approval of revision 3 of the Dashboard drawn in the simulator.
2. Final limits of the indoor comfort, provisional now.
3. Limits for old and offline data.
4. ESP-NOW quality from received messages.
5. Screens hidden until their data exists.

Decided on 2026-12-24: EAQI as the default air quality scale; indoor comfort as an indication
in the Dashboard, not as a separate screen.
