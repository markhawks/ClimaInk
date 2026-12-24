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

**Provisional first graphic version, not approved yet.** The simulator draws it with invented
data. It is not in the firmware.

![ClimaInk Dashboard](../simulator/expected/climaink/normal.png)

All the cases, such as offline sensors and old forecasts, are in
[simulator/expected/climaink/](../simulator/expected/climaink/). Those images are only a
reference for the automatic tests: they change if the project owner asks for a different
layout. The code is in
`simulator/src/climaink/`. It depends only on the firmware headers and receives the data and
the drawing surface as parameters, to be moved to the firmware later.

| Element | Source | Notes |
|---|---|---|
| Current weather icon | Forecast service | Original icons |
| Outdoor temperature and humidity | Outdoor station | Measured value, never silently replaced, see below |
| Indoor temperature and humidity | BME280 | Measured value |
| Pressure and trend | BME280 | The upstream dashboard shows the pressure of the weather service. The local value must be corrected for altitude to be comparable |
| 12-hour graph | Forecast service | Temperature and precipitation |
| Five-day forecast | Forecast service | Icon, maximum, minimum, precipitation |
| Sunrise, sunset, wind | Forecast service | |
| Air quality | Air pollution service | Provisional: European scale, independent of the language. British English would select the British one. **Decision open** |
| Frost warning | ClimaInk calculation, M5 | The simulator uses a preview: lowest forecast temperature of the next 24 hours, if 0 °C or less. Without warnings the area says so |
| Official alerts | Forecast service | Next to the frost warning, in the language of the service. Only the first one, with the total number |

If the outdoor station is offline, its temperature is `--` and the forecast one is next to it,
with the label "Forecast": measured and estimated values are never confused (*proposal*).

With an old forecast, the icon, the wind and the graph start from the current hour, not from
the hour of the download.

**Texts.** Each text uses the largest font that fits its space. A test draws every scenario
in metric and imperial units and fails if a text is shortened, leaves the screen or is less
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

An unknown value is shown as unknown, never as zero or empty.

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
- "Updated" is the date and time of the last display update. **It never causes a refresh by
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
| Time format | 24 hours |
| City, province, region, country, coordinates | Not configured |
| Time zone | UTC until configured (*proposal*) |
| Return to the Dashboard | 2 minutes (*proposal*) |

After a change the display is redrawn once.

## Development in the simulator

The screens will be browsed in the [Live Display Simulator](LIVE_SIMULATOR.md), planned.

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

1. Approval of the provisional Dashboard drawn in the simulator.
2. Air quality scale: European, used now, or British, as in the original British English file.
3. Limits for old and offline data.
4. ESP-NOW quality from received messages.
5. Screens hidden until their data exists.
6. The earlier requirements included a screen for indoor comfort, which is not among the
   four. Proposed: include it in the Dashboard with a comfort indication.
