# Architecture

## Current runtime (M1)

ClimaInk M1 keeps the upstream design. Every wake-up is a full reboot:

```text
reset or timer wake-up
  -> LED off -> battery check (disabled on ClimaInk) -> Wi-Fi -> NTP
  -> OpenWeatherMap requests -> Wi-Fi off -> BME280 -> draw -> deep sleep
```

`loop()` is never reached. If Wi-Fi, NTP or an API request fails, an error screen
is drawn and the board sleeps, so the BME280 is not read in that cycle. RAM and
PSRAM contents are lost during deep sleep.

With the default settings the display updates every 30 minutes and pauses from
00:00 to 06:00 (`SLEEP_DURATION`, `BED_TIME`, `WAKE_TIME` in `config.cpp`).

## Source layout

| File | Responsibility |
|---|---|
| `src/main.cpp` | Program flow and deep sleep |
| `src/config.cpp`, `include/config.h` | Pins, options, locale, units |
| `src/client_utils.cpp` | Wi-Fi, NTP, HTTPS requests |
| `src/api_response.cpp` | JSON parsing |
| `src/weather.cpp` | Neutral weather data and conversions |
| `src/open_meteo.cpp` | Open-Meteo requests and JSON parsing, without network |
| `src/https_download.cpp` | HTTPS download with limits and repetitions |
| `src/weather_providers.cpp` | Open-Meteo and OpenWeatherMap behind common interfaces |
| `src/renderer.cpp` | Display setup and drawing |
| `src/display_utils.cpp` | Battery, LED, icons, text helpers |

## Design decisions

### Board profile macro

The `freenove_esp32s3_n16r8` environment defines `BOARD_CLIMAINK_S3`. ClimaInk
defaults are selected by that macro, so the upstream environments keep their
behavior and upstream changes remain easy to merge.

### RGB LED

On this board `LED_BUILTIN` is a virtual pin number (97) representing the
addressable LED on GPIO48. The Arduino API translates it, the ESP-IDF function
`gpio_hold_en()` does not, and reads past the end of an internal table. In a
trial build the value found there matched GPIO 27, 28, 33 and 36, which belong to
the flash and PSRAM bus. The hold calls are therefore skipped when `RGB_BUILTIN`
is defined.

### Battery monitoring

The board has no battery divider. A floating ADC pin can read as a critically low
battery, which makes the firmware sleep without a wake-up timer.
`BATTERY_MONITORING` is 0 for this board.

### Credentials

`config.cpp` includes `include/secrets.h` when present and otherwise uses public
placeholders. The project compiles in CI without private data.

## Planned: power profiles, Wi-Fi and button

**Decisions confirmed on 2026-12-24, nothing implemented.** Planned for M2, after M1 is
validated. Points marked *proposal* still need approval.

### Power profiles

| Setting | USB | Battery | Power saving |
|---|---|---|---|
| Local sensors | 5 min | 5 min | 15 min |
| Weather forecasts | 30 min | 60 min | 120 min |
| Wi-Fi mode, default | Always on | Always on | Always on |

All values are configurable.

- Power saving starts **manually or automatically**, below 20% of battery by default,
  configurable. *Proposal:* it ends above 25%, to avoid continuous switching, or when
  USB power returns.
- The hardware will detect power source, battery presence, percentage and charging
  state. Pins and options are in [HARDWARE.md](HARDWARE.md). Until it is built, the
  profile is selected manually and unknown values are shown as unknown.

### Wi-Fi modes

| Mode | Behavior | Deep sleep |
|---|---|---|
| Always on | Connected, web server reachable, reconnects by itself | Not possible |
| Periodic | Connects for forecasts, time and notifications, then disconnects | Possible between connections |
| Disabled | Never connects, except in maintenance mode or in the portal | Possible |

- When Wi-Fi is disabled there are no forecasts, NTP or Telegram. Local sensors keep
  working and the screen shows the age of the last forecast.
- In periodic mode the web interface is reachable only during a connection. To open
  it at any time, use the button.
- The forecast interval also sets the minimum connection frequency in periodic mode
  (*proposal*).

**Always on costs battery life.** The [ESP32-S3 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf)
gives 88 mA peak while receiving, 22 to 36 mA with the processor idle at 80 MHz in
modem sleep, and about 8 uA in deep sleep. As a rough estimate for the chip alone, a
3000 mAh battery lasts 1.5 to 6 days with Wi-Fi always on. The default stays as
required, but the web interface should show this warning. Actual consumption must be
measured on the board.

### Network and radio are separate

| State | Network | Radio | ESP-NOW |
|---|---|---|---|
| Connected | Yes | On | Yes, on the router's channel |
| Disconnected | No | On | Yes, on a chosen channel |
| Radio off | No | Off | No |

The code must not treat "Wi-Fi disabled" as "radio off". The Wi-Fi mode decides the
network state. The radio turns off only when nothing needs it, neither the network
nor ESP-NOW.

Consequences for the outdoor station:

- ESP-NOW uses one channel at a time. When the indoor station is connected, that is
  the router's channel, which can change. The outdoor station must be able to find it
  again.
- With the radio off or in deep sleep the indoor station does not receive anything.
  Periodic mode with deep sleep therefore needs agreed time windows, or a retry until
  the message is acknowledged.
- Modem sleep turns the radio off for short periods while connected, so messages can
  be lost. Reception must be tested, with acknowledgment and retries.

References: [ESP-NOW](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/network/esp_now.html),
[Wi-Fi](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/wifi.html),
[sleep modes](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/sleep_modes.html).

### Button

| Press | Action |
|---|---|
| Short | Next screen. In M2 there is only one screen, so it only reactivates the display |
| 3 seconds | Maintenance mode: Wi-Fi and web server on, 15 minutes by default |
| 10 seconds | Wi-Fi configuration portal |

*Proposals:*

- A short press is less than 1 second. From 1 to 3 seconds nothing happens, which
  avoids mistakes.
- The 3-second action starts on release, otherwise it would also run on the way to
  10 seconds. The portal starts as soon as 10 seconds are reached.
- The RGB LED confirms each threshold, because the e-paper is too slow for feedback.
- The button is read independently of the display: a refresh blocks the program for
  up to 4 seconds.
- The press that wakes the board from deep sleep counts as the start of the press.

Every screen change is also a display update and counts toward the panel life, see
[EPAPER.md](research/EPAPER.md). Pin selection is in [HARDWARE.md](HARDWARE.md).

### Maintenance mode

It works in every profile and Wi-Fi mode and does not change the saved settings. At
the end the station returns to the configured mode.

*Proposals:* duration from 5 to 120 minutes; pressing again for 3 seconds restarts the
time; the screen shows the address and the end time.

### Protection against losing web access

Approved:

1. The button always works. It cannot be disabled from the web interface.
2. Choosing "periodic" or "disabled" shows how to recover access and asks for
   confirmation.
3. New Wi-Fi credentials are tested before replacing the old ones. If the connection
   fails, the old ones remain active.
4. After a change that affects access, the user must confirm from the web interface
   within a few minutes. Otherwise the previous settings return.
5. Opening the portal does not delete the saved credentials.
6. The portal is protected by a password shown on the display and closes by itself.
7. The portal opens by itself only if no valid configuration has ever been saved. Later
   it opens only with the button. If the router is off, the station keeps retrying.
8. The web interface requires a password, because it is always reachable.

### Persistent settings

All settings are stored in NVS, which survives restarts, power loss and OTA updates.

*Proposals:*

- One settings module with defaults, limits and a version number, so future firmware
  can convert old settings.
- Write only when a value changes, to limit flash wear. Measurements and cached
  forecasts do not go in NVS: the partition is only 20 KB.
- Invalid or missing values return to the default, which keeps Wi-Fi always on.
- NVS is not encrypted by default: anyone with physical access to the board can read
  the Wi-Fi password. Encryption is to be evaluated in M6.

### Web interface in stages

M2 includes a basic web interface: status, Wi-Fi, language, units, location, layout, power
profiles, maintenance, presence and refresh counters. M6 completes it with calibration,
alerts, API and OTA.

## Planned: presence-aware display

**Decisions confirmed on 2026-12-24, nothing implemented.** Planned for M2, after M1 is
validated. Points marked *proposal* still need approval.

An HC-SR501 motion sensor (PIR) limits the display updates to when someone is in the
room. Everything else keeps working without presence.

| Activity | With presence | Without presence |
|---|---|---|
| Changed values on the display | At most every 5 minutes | Suspended |
| Sensor acquisition, climate history | Active | Active |
| Forecasts, alerts, Telegram | Active | Active |
| Web server | Active | Active |

"Active" still follows the power profile and the Wi-Fi mode: presence never changes
them.

- There is no clock. The screen shows the date and time of the last update, see
  [UI_DESIGN.md](UI_DESIGN.md).
- Standby starts after 5 minutes without motion. The time is configurable.
- New motion, the button or the gesture sensor reactivate the display.
- The PIR can be disabled from the web interface.
- Nothing is drawn if the content has not changed.
- In power saving the sensors are read every 15 minutes, so the display changes at most at
  that rate.

### Data flow

```text
sensors, forecasts, NTP --> data model --> alerts, Telegram, history, web
                                |
                                v  "data changed"
PIR, button, gesture --> PresenceManager --> DisplayScheduler --> renderer --> panel
```

Acquisition writes the data model and does not know about the display. The renderer
reads the model and does not start measurements or downloads. This also replaces the
upstream sequence, where each step waits for the previous one.

### Modules evaluated

Both modules are useful and should be **separate**, because they answer different
questions and change for different reasons.

| | PresenceManager | DisplayScheduler |
|---|---|---|
| Question | Is someone here? | Should the panel be updated now, and how? |
| Input | PIR, button, gesture, time | Presence, changed data, current screen, time |
| Output | Present or absent, and the change between them | Nothing, partial or complete refresh |
| Owns | Timeout, PIR enabled, sensor warm-up | Panel limits, refresh counters |
| Does not know | The display | Which sensor detected the presence |

*Proposal:* both are small plain C++ classes, without Arduino calls. They receive the
time and the events from outside, so the same code runs on the board and in the Linux
simulator. The actual refresh runs in its own task, because GxEPD2 blocks for up to
4 seconds.

A single module would be shorter, but it would mix sensor problems with panel
protection. A general event framework is not needed.

### DisplayScheduler rules

Required:

1. With presence, the display is updated at most every 5 minutes, and only if a visible
   value has changed. The time of the last update never causes a refresh by itself.
2. If the content has not changed, there is no refresh.
3. Complete and partial refreshes are counted.
4. Reactivation respects the panel limits.
5. One maintenance refresh every 24 hours, even without presence, subject to the
   specifications of the delivered panel. It is the only exception to rule 2 and to the
   standby.

*Proposals:*

6. **At most 5 partial refreshes in a row**, then a complete one. With continuous changes
   it falls every 30 minutes, and respects the strictest vendor recommendation.
7. **Complete refresh when standby starts**, if there were partial ones: it cleans the panel
   when probably nobody is watching.
8. On reactivation, refresh only if a visible value has changed. The button and the gesture
   sensor change the screen without waiting.
9. A daily warning limit of 548 refreshes, shown in the web interface. Normal use cannot
   reach it: it reveals errors in the software or very frequent screen changes.
10. Button or gesture in standby: the first action only reactivates the display and does not
    change the screen. The 3 and 10 second presses work as usual.

Navigation requests from the [Live Display Simulator](LIVE_SIMULATOR.md) to the future
Developer firmware follow the same rules. No command can force a refresh.

New alerts without presence go to Telegram. The display shows them when someone returns
(*proposal*).

### Refresh counters

*Proposal:* count partial, fast and complete refreshes separately: total, today, and
partial ones since the last complete refresh. The web interface shows them.

The totals must survive restarts, but writing to flash at every refresh is wasteful.
They are kept in RAM and saved in NVS once per hour and when standby starts. A power
loss can lose up to one hour of counting. They are reset only when the panel is
replaced.

### Dependency on the display driver

The complete refresh needs a change to the GxEPD2 driver, postponed until the panel is
identified. Until then rules 5, 6 and 7 can only use the fast refresh, which Good Display
counts like a partial one.

### Limits of the PIR

- It detects **motion, not presence**. A person sitting still is considered absent
  after the timeout. If this happens often, increase the timeout.
- It needs about one minute after power-on and can give false signals during it.
  *Proposal:* consider someone present at startup and ignore the sensor for 60 seconds.
- Heat, air currents, sunlight and radio interference can trigger it, see
  [HARDWARE.md](HARDWARE.md).
- If the PIR is disabled, the display follows the same rules as with continuous presence: at
  most 288 updates per day, acceptable for the panel.
- Without the clock the PIR saves fewer refreshes than originally planned. It remains useful
  to avoid updates that nobody sees.

With Wi-Fi always on, the board stays awake and only the display is in standby. In deep
sleep, possible in the other Wi-Fi modes, the PIR (high level, `ext1`) and the button
(low level, `ext0`) can both wake the board. The image in PSRAM is lost, so the first
refresh must be a full one.

### Simulation

The Linux simulator will replay a list of events with an accelerated clock: motion,
button, gesture, new data. It will report the refreshes of a whole day in a short time.
Cases to cover: empty house, short passages, long presence, a sensor always on or always
off, startup, midnight and daylight saving time.

### Still open

1. Rules 6 and 7: when to run the complete refresh. To be confirmed with the answers of the
   [manufacturers](research/VENDOR_QUESTIONS.md) and the tests on the panel.
2. Pause from 00:00 to 06:00 inherited from upstream. Proposed: remove it in M2.

## Decided: weather providers

**Decisions of 2026-12-24.** Implemented: neutral model, Open-Meteo forecast and air quality, used
only by the headless test. Not implemented: settings, history, alerts, use in the firmware. Analysis in
[WEATHER_PROVIDERS.md](research/WEATHER_PROVIDERS.md), steps in
[WEATHER_PROVIDER_PLAN.md](WEATHER_PROVIDER_PLAN.md). Points marked *proposal* still need approval.

```text
Open-Meteo -----+
OpenWeatherMap -+--> neutral data model --> renderers, frost, history, Telegram, web
others ---------+    values, source, time
```

1. The rest of the program uses only the **neutral model**: Celsius, m/s, mm, Unix time, common
   weather conditions. No code, unit or structure of a service leaves its provider.
2. A missing value is `NAN`, never 0.
3. Four services have **separate providers and settings**:

| Service | Default after the migration | Alternatives |
|---|---|---|
| Forecast | Open-Meteo | OpenWeatherMap |
| Air quality | Open-Meteo | OpenWeatherMap |
| Climate history | Open-Meteo, ERA5 | None for now |
| Official alerts | None: "not available" | OpenWeatherMap, MeteoAlarm to be evaluated |

4. **Never an automatic change of provider.** After an error the previous data stays, with its
   source and its age, until the limits for offline data in [UI_DESIGN.md](UI_DESIGN.md).
5. If the user changes provider, the data of the old one is removed when the first answer of the
   new one arrives. Until then it stays, with the old source (*proposal*).
6. **The frost warning is calculated by ClimaInk**, from the forecast and in the future from the
   outdoor sensor. It never waits for the official alerts and never uses them.
7. The air quality level is calculated by ClimaInk from the concentrations, for every provider
   (*proposal*).
8. Official alerts from OpenWeatherMap need its forecast request: with Open-Meteo for the forecast
   this means one more download, with its key and subscription.

Settings in NVS: one provider for each service, the OpenWeatherMap key, never shown again in full by
the web interface, and the declaration of non-commercial use, asked when Open-Meteo is configured
(*proposal*).

### Climate history

The first data set is **ERA5**, through Open-Meteo:

| Item | Value |
|---|---|
| Resolution | 0.25°, about 25 km: an area, not the garden of the user |
| Period | From 1940, hourly and daily |
| Delay | 5 days. The missing days are shown as not available yet |
| Nature | Reconstruction with a model, not measurements of a station |

ERA5 values are compared only with ERA5 averages. Local measurements are a separate series. The
name of the data set is saved with the data, so different sets can never be mixed.

### Attribution

Each provider has its own text and link, required by its licence. The web interface shows them
complete, the display in short form next to the data (*proposal*, to be checked with Open-Meteo).
The terms of every service must be checked again before a public release of ClimaInk, in particular
for devices given or sold to other people.

## Display refresh: known facts

The research is in [EPAPER.md](research/EPAPER.md).

- A full refresh flashes the whole panel. The Waveshare manual declares about
  4 s. GxEPD2 declares 1.2 s because it uses the fast waveform, not the complete one.
- A partial refresh is declared at about 0.45 s by GxEPD2 and 0.4 s by Waveshare.
- Waveshare recommends at least 180 s between refreshes, with an exception for
  panels that support local partial refresh, and a full refresh at least every
  24 hours.
- Waveshare warns that using partial refresh continuously, without periodic full
  refreshes, can degrade the display irreversibly.
- Without the clock there are at most 12 updates per hour, 288 per day.

To verify on hardware:

1. The delivered panel supports partial refresh with `GxEPD2_750_GDEY075T7`.
2. Actual refresh times and ghosting after 5, 10, 30 and 60 partial updates.
3. How many partial updates are acceptable between full refreshes.
4. Partial refresh after `hibernate()`: the controller loses its image memory, so the
   previous image must be saved and sent again. Keeping the ESP32 awake avoids this
   and is acceptable on USB power.
5. Written guidance from the manufacturers, see
   [VENDOR_QUESTIONS.md](research/VENDOR_QUESTIONS.md).

If the results of partial refresh are poor, a complete refresh every 15 or 30 minutes remains
possible.
