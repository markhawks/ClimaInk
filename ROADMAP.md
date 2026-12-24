# ClimaInk Roadmap

*Weather. Climate. Nature.*

Status legend: `[x]` done, `[ ]` to do. Hardware items are checked only after a
test on the real device.

## M1 - Hardware porting (in progress)

Software:

- [x] Analyze the upstream firmware
- [x] Verify the ESP32-S3 board configuration
- [x] Add the `freenove_esp32s3_n16r8` PlatformIO environment
- [x] Preserve the original PlatformIO environments
- [x] Fix the RGB LED handling on ESP32-S3
- [x] Disable battery monitoring on the new board
- [x] Move credentials out of tracked files
- [x] Compile for ESP32-S3 N16R8

Hardware (procedures in [docs/HARDWARE.md](docs/HARDWARE.md)):

- [x] ClimaInk Hardware Diagnostics tool written and compiled
      ([diagnostics/](diagnostics/README.md))
- [x] Board identification with esptool: serial, 16 MB flash, 8 MB PSRAM
- [x] PSRAM initialization, allocation and memory test
- [x] Wi-Fi (2.4 GHz only) and NTP
- [x] 10-minute stability test on the bare board
- [x] RGB LED, visual confirmation
- [ ] BME280
- [ ] E-paper display, full refresh
- [ ] Complete update cycle with deep sleep
- [ ] E-paper partial refresh evaluation (input for M2 and M3)

M1 keeps the upstream runtime (everything in `setup()`, then deep sleep) and
OpenWeatherMap as the weather provider.

## M2 - Local weather station

- [ ] Event-driven runtime for the indoor station
- [ ] Local sensor acquisition, time synchronization without a displayed clock
- [ ] Outdoor ESP32 communication (ESP-NOW proposed)
- [ ] Offline operation with cached data
- [ ] Power profiles (USB, battery, power saving) with separate intervals
- [ ] Wi-Fi modes for each profile: always on, periodic, disabled. Network and radio
      state are separate, for ESP-NOW
- [ ] Multifunction button: next screen, maintenance mode, configuration portal
- [ ] ClimaInk Dashboard as the default layout, original layout kept as Classic
      ([design](docs/UI_DESIGN.md))
- [ ] Language (British English by default, Italian), date format, units (metric by default,
      imperial) and location selectable at runtime
- [ ] Explicit indication of offline sensors and old data
- [ ] Status indicators: power, battery, Wi-Fi, ESP-NOW link, outdoor battery
- [ ] Presence-aware display with the HC-SR501: updates at most every 5 minutes with
      presence, display standby after 5 minutes without motion
- [ ] `PresenceManager` and `DisplayScheduler` modules, with acquisition, processing and
      rendering separated
- [ ] Partial and complete refresh counters
- [ ] Complete (slow) refresh: driver change postponed until the panel is identified.
- [x] Classic: division by zero in the graph when no precipitation is forecast
- [ ] Maintenance mode, 15 minutes by default, and protection of web access
- [ ] Persistent settings in NVS
- [ ] Basic web interface: status, Wi-Fi, language, units, location, layout, power profiles,
      maintenance, presence, refresh counters
- [ ] Automatic power saving below 20% of battery, and detection of power source, battery
      and charging state (hardware to be chosen)
- [ ] Wi-Fi configuration through a web portal. It opens by itself only if no valid
      configuration was ever saved, later only with the button.
      Credentials are stored in NVS, `secrets.h` remains as a development default
- [x] Evaluate Open-Meteo as an alternative to OpenWeatherMap
      ([analysis](docs/research/WEATHER_PROVIDERS.md))
- [ ] Weather providers, see the [plan](docs/WEATHER_PROVIDER_PLAN.md): neutral data model,
      Open-Meteo, separate settings, then Open-Meteo as the default after its tests.
      Done: model, HTTPS download, parser and first test on the board

Development tool, to be authorized separately:

- [x] Linux display simulator with scenarios, approved images and CI job
      ([report](docs/research/DISPLAY_SIMULATOR.md))
- [ ] Simulator: presence and battery events, together with their modules
- [x] Live Display Simulator, Standalone mode on Linux: SDL window with navigation, zoom,
      full screen, virtual refresh and PNG export ([requirements](docs/LIVE_SIMULATOR.md))
- [ ] ClimaInk Dashboard in the simulator: provisional revision 3 drawn and tested, visual
      approval pending
- [ ] Live Display Simulator on Windows and macOS
- [ ] Hardware Live mode with a Developer firmware, after M1 and with `DisplayScheduler`
- [ ] Graphic test mode, virtual display only

## M3 - Interactive interface

- [ ] Multiple screens, also with the M2 button: Weather Outlook first
- [ ] Touchless gestures with the HC-SR04
- [ ] Display refresh optimization
- [ ] Gesture sensor also reactivates the display

## M4 - Climate observatory

- [x] Historical weather API evaluation: ERA5 through Open-Meteo
      ([analysis](docs/research/WEATHER_PROVIDERS.md#historical-data))
- [ ] Comparison with five-year averages
- [ ] Climate trend visualization
- [ ] Climate Observatory screen

## M5 - Garden assistant

- [ ] Frost detection and forecasts
- [ ] Garden recommendations
- [ ] Garden Monitor screen
- [ ] Telegram notifications

## M6 - Administration

Extends the basic web interface of M2 to the complete web administration.

- [ ] Complete web interface: sensor calibration, display, alerts, API
- [ ] Complete configuration from the web, using the M2 persistent settings
- [ ] OTA updates (the partition table already has two app slots)

Later milestones start only after the M1 hardware tests have passed.
