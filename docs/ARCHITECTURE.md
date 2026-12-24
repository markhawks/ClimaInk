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

M2 includes a basic web interface: status, Wi-Fi, power profiles, maintenance, presence
and refresh counters. M6 completes it with location, calibration, alerts, API and OTA.

## Planned: presence-aware display

**Decisions confirmed on 2026-12-24, nothing implemented.** Planned for M2, after M1 is
validated. Points marked *proposal* still need approval.

An HC-SR501 motion sensor (PIR) limits the display updates to when someone is in the
room. Everything else keeps working without presence.

| Activity | With presence | Without presence |
|---|---|---|
| Clock on the display | Every minute | Suspended |
| Temperature and pressure on the display | Every 5 minutes | Suspended |
| Sensor acquisition, climate history | Active | Active |
| Forecasts, alerts, Telegram | Active | Active |
| Web server | Active | Active |

"Active" still follows the power profile and the Wi-Fi mode: presence never changes
them.

- Standby starts after 5 minutes without motion. The time is configurable.
- New motion, the button or the gesture sensor reactivate the display.
- The PIR can be disabled from the web interface.
- Nothing is drawn if the content has not changed.
- In power saving the sensors are read every 15 minutes, so temperature and pressure
  change on the display at that rate.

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

1. With presence, the clock changes every minute. New temperature and pressure values
   are drawn with the first clock update after they are measured, so they add no
   refresh.
2. If the content has not changed, there is no refresh.
3. Complete and partial refreshes are counted.
4. Reactivation respects the panel limits.

*Proposals:*

5. **Complete refresh when standby starts.** It cleans the panel when probably nobody
   is watching.
6. **At most 10 partial refreshes in a row**, then a complete one, even with presence.
7. **The standby screen does not show the clock**, which would soon be wrong. It shows
   "Updated at HH:MM" instead.
8. **One maintenance refresh every 24 hours**, even without presence. *Confirmed on
   2026-12-24*, subject to the specifications of the delivered panel. It is the only
   exception to rule 2 and to the standby.
9. On reactivation, at least 60 seconds after the previous refresh. The button and the
   gesture sensor are not delayed.
10. A configurable daily limit. Once it is reached, the clock slows down to every
    5 minutes and the web interface shows a warning.
11. Button or gesture in standby: the first action only reactivates the display and
    does not change the screen. The 3 and 10 second presses work as usual.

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
identified. Until then rules 5 and 6 can only use the fast refresh, which Good Display
counts like a partial one. **The per-minute clock must not be used continuously on the
real panel before this is solved.** The simulator is not affected.

### Limits of the PIR

- It detects **motion, not presence**. A person sitting still is considered absent
  after the timeout. If this happens often, increase the timeout.
- It needs about one minute after power-on and can give false signals during it.
  *Proposal:* consider someone present at startup and ignore the sensor for 60 seconds.
- Heat, air currents, sunlight and radio interference can trigger it, see
  [HARDWARE.md](HARDWARE.md).
- *Proposal:* if the PIR is disabled, the clock changes every 5 minutes. Updating every
  minute all day would exhaust the rated panel life in about 1.9 years.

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

1. Rules 5 and 6: when to run the complete refresh. To be decided with the answers of the
   [manufacturers](research/VENDOR_QUESTIONS.md) and the tests on the panel.
2. Rule 7: what to show in standby.
3. Clock interval with the PIR disabled. Proposed: 5 minutes.
4. Rule 10: the daily limit. Proposed: 548 refreshes.
5. Pause from 00:00 to 06:00 inherited from upstream. Proposed: remove it in M2.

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
- A clock updated every minute all day would mean 1440 updates. With presence it is 60
  per hour of activity.

To verify on hardware:

1. The delivered panel supports partial refresh with `GxEPD2_750_GDEY075T7`.
2. Actual refresh times and ghosting after 5, 10, 30 and 60 partial updates.
3. How many partial updates are acceptable between full refreshes.
4. Partial refresh after `hibernate()`: the controller loses its image memory, so the
   previous image must be saved and sent again. Keeping the ESP32 awake avoids this
   and is acceptable on USB power.
5. Written guidance from the manufacturers, see
   [VENDOR_QUESTIONS.md](research/VENDOR_QUESTIONS.md).

The M1 runtime sleeps between updates and cannot run a clock every minute. If the
hardware results are poor, the alternatives are updating the time every 5 or 10
minutes, or showing only the time of the last update.
