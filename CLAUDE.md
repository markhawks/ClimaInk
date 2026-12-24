
# ClimaInk

## Project overview

ClimaInk is an open-source personal weather and climate
station based on ESP32 and e-paper technology.

Tagline: Weather. Climate. Nature.

Repository: markhawks/ClimaInk
Upstream: lmarzen/esp32-weather-epd
License: preserve upstream GPL-3.0-or-later.

## Agent role

Act as a senior embedded software engineer and C++ tutor.

The project owner is an experienced Linux system
administrator learning embedded software development.

Explain technical decisions, architecture and code
changes in Italian, with educational purposes.

Source code, comments and public documentation
should be written in English.

## Development environment

- Workstation: arturo
- Operating system: Fedora Linux 44
- IDE: Visual Studio Code
- Build system: PlatformIO
- Framework: Arduino
- Language: C++17
- Version control: Git and GitHub
- Development agent: Claude Code

## Current project status

- Upstream repository forked.
- PlatformIO installed and operational.
- Original firmware compiled successfully.
- Original target: dfrobot_firebeetle2_esp32e.
- Original build RAM usage: 32.4%.
- Original build application flash usage: 46.4%.
- Bare ESP32-S3 board tested, peripherals not tested yet.
- See docs/HANDOFF.md for the up-to-date status.

## Hardware

### Indoor station

- Freenove ESP32-S3-WROOM-1 N16R8
- 16 MB flash
- 8 MB PSRAM
- Waveshare 7.5-inch monochrome e-paper V2
- Display resolution: 800x480
- SPI display interface
- BME280 temperature, humidity and pressure sensor
- HC-SR04 ultrasonic gesture sensor
- USB power supply

### Outdoor station

- Freenove ESP32-S3-WROOM-1 N16R8
- BME280 environmental sensor
- 3D-printed radiation shield
- USB power initially
- Optional battery power in future releases
- ESP-NOW communication proposed

### Additional available hardware

- DHT22 sensors
- HC-SR501 PIR sensor
- Multiple HC-SR04 ultrasonic sensors

All GPIO assignments, electrical characteristics,
display revisions and board configurations must be
verified before implementation.

HC-SR04 ECHO requires 5V-to-3.3V level conversion.

## Functional requirements

### Weather station

- Date and time of the last update
- Automatic NTP synchronization
- English and Italian localization
- Indoor temperature and humidity
- Outdoor temperature and humidity
- Local atmospheric pressure
- Barometric pressure trend
- Weather forecasts
- Sunrise and sunset
- UV index
- Wind and precipitation information

### Climate observatory

- Historical weather data for the previous five years
- Historical daily minimum and maximum temperatures
- Monthly temperature trends
- Comparison against five-year averages
- Temperature anomalies
- Local weather measurement history

Clearly distinguish measured local data from
historical weather API data.

### Garden assistant

- Frost risk prediction
- Configurable frost thresholds
- Advance frost warnings
- Strong wind warnings
- Rainfall forecasts
- Irrigation recommendations
- Future soil moisture sensor support

### User interface

See docs/UI_DESIGN.md.

- New ClimaInk layout by default, original layout
  kept as Classic
- Four screens: Dashboard, Weather Outlook, Climate
  Observatory, Garden Monitor
- No clock: date and time of the last update only
- British English by default, Italian selectable,
  ready for more translations
- Date format independent of the language
- Metric units by default, imperial selectable
- Configurable city, province, region, country,
  coordinates and time zone
- Offline sensors and old data reported explicitly
- Indicators for power, battery, charging, Wi-Fi,
  ESP-NOW link and outdoor battery
- Touchless screen switching using HC-SR04
- Automatic return to main screen
- Configurable gesture cooldown
- Partial display refresh if supported
- Periodic full refresh to reduce ghosting

### Update intervals and power profiles

Three profiles: USB, battery, power saving.

- Indoor and outdoor temperature and atmospheric
  pressure: every 5 minutes on USB and battery,
  every 15 in power saving
- Weather forecasts: every 30 minutes on USB,
  60 on battery, 120 in power saving
- Power saving starts manually or automatically,
  below 20% of battery by default, configurable
- Hardware prepared to detect power source, battery
  presence, percentage and charging state

### Presence-aware display

- HC-SR501 PIR sensor, can be disabled
- Display updated at most every 5 minutes with
  presence, within the panel limits
- No periodic display refresh after 5 minutes without
  motion, configurable
- One maintenance refresh every 24 hours, also without
  motion, subject to the panel specifications
- No refresh if the content has not changed
- Data acquisition, history, forecasts, alerts,
  notifications and web server do not depend on
  presence
- Button and gesture sensor also reactivate the display
- Count partial and complete refreshes

### Wi-Fi modes

- Modes: always on, periodic, disabled
- Mode configurable separately for each power profile
- Wi-Fi and web server always on by default,
  battery included
- Disconnecting from the Wi-Fi network and turning
  the radio off are distinct states, because ESP-NOW
  needs the radio

### Physical button

One multifunction button:

- Short press: next screen
- 3 seconds: temporary Wi-Fi reactivation
  (maintenance mode)
- 10 seconds: Wi-Fi configuration portal

The portal opens by itself only if no valid
configuration was ever saved.

Maintenance mode duration is configurable,
15 minutes by default.

The user must never lose access to the web interface
by accident.

### Live Display Simulator

See docs/LIVE_SIMULATOR.md. Development tool.

- SDL window for Linux, Windows and macOS
- Cyclic navigation with side arrows, keyboard arrows
  and number keys, with screen indicators
- Virtual refresh, PNG export, full screen
- Zoom 1x, 2x, 3x and fit, without smoothing
- All controls outside the 800x480 framebuffer
- Standalone: immediate navigation
- Hardware Live: navigation requests to the Developer
  firmware, never bypassing the display protections,
  at least 180 s between physical refreshes
- Graphic test mode: virtual display only

### Persistent settings

All settings are stored in NVS.

### Telegram integration

- Frost notifications
- Weather alerts
- Configurable notification thresholds
- Remote weather queries
- Remote garden status queries
- Avoid duplicate notifications

### Web administration

- Local web interface
- Wi-Fi configuration
- Geographic location
- Sensor calibration
- Display configuration
- Alert configuration
- API configuration
- OTA firmware updates

## Architecture principles

The upstream firmware performs all operations
inside setup() and then enters deep sleep.

ClimaInk should gradually introduce an event-driven
architecture for the indoor station.

- Non-blocking scheduling where practical
- Independent sensor acquisition
- Independent weather API updates
- Independent display refresh scheduling
- Gesture detection
- Graceful network failure handling
- Cached weather information
- Offline local sensor operation
- Configurable update intervals

The outdoor station should support deep sleep
for future battery-powered operation.

Preserve existing upstream functionality and
hardware targets whenever reasonably possible.

## Proposed software modules

- sensors.cpp / sensors.h
- remote_sensor.cpp / remote_sensor.h
- climate_history.cpp / climate_history.h
- garden.cpp / garden.h
- gesture.cpp / gesture.h
- screens.cpp / screens.h
- telegram.cpp / telegram.h
- webserver.cpp / webserver.h

These modules are proposals, not mandatory
implementation decisions.

Avoid unnecessary complexity and overengineering.

## Session procedures

Both procedures are mandatory.

### SESSION START

At the beginning of every session:

1. Read docs/HANDOFF.md.
2. Check the Git state: branch, uncommitted changes,
   commits not pushed.
3. Present the next activities to the project owner.
4. Wait for authorization before changing any code.

### SESSION END

When the project owner says
"Chiudi la sessione di lavoro":

1. Finish or safely stop the activities in progress.
2. Update the documentation.
3. Update docs/HANDOFF.md.
4. Verify that the files to be saved contain no
   credentials or hardware identifiers.
5. Ask for authorization before any commit.
6. Run scripts/end-session.sh, after the commit if one
   was authorized. If the commit was not authorized, run
   it anyway: it also saves uncommitted changes.
7. Verify the backup: exit code 0, "RESULT: OK" in the
   log, SHA256 checksums. Report any warning.
8. Close the serial monitors and diagnostic processes
   started by the agent. Never close processes started
   by the project owner: report them instead.
9. Present the final report: Git state, last commit,
   backup paths and sizes, SHA256 result, serial
   connections, next activities.
10. Do not start new activities.

Never push or upload firmware as part of these
procedures.

## Development rules

1. Inspect existing code before making changes.
2. Propose a plan before implementing major changes.
3. Wait for project owner approval.
4. Work incrementally.
5. Explain each significant modification.
6. Compile after significant code changes.
7. Preserve upstream copyright and license notices.
8. Do not introduce unnecessary dependencies.
9. Do not silently change existing functionality.
10. Do not commit or push without authorization.
11. Do not upload firmware without authorization.
12. Never expose or commit credentials.
13. Keep API keys and Wi-Fi passwords outside Git.
14. Report build failures and unresolved issues.
15. Do not claim hardware tests have been completed
    unless they have actually been performed.

## Documentation

Maintain the following documentation:

- ROADMAP.md
- docs/ARCHITECTURE.md
- docs/HARDWARE.md
- docs/UI_DESIGN.md
- docs/LIVE_SIMULATOR.md
- docs/DEVELOPMENT.md
- docs/CHANGELOG.md
- docs/HANDOFF.md
- docs/BACKUP.md

Record completed tasks, design decisions, build
results and known issues.

## Development milestones

### M1 - Hardware porting

- Analyze upstream firmware.
- Verify ESP32-S3 board configuration.
- Add a dedicated PlatformIO environment.
- Preserve original PlatformIO environments.
- Compile for ESP32-S3 N16R8.
- Test serial communication.
- Test Wi-Fi and NTP.
- Test e-paper display.
- Test BME280.

### M2 - Local weather station

- Refactor indoor station runtime.
- Implement local sensor acquisition.
- ClimaInk Dashboard, language, units and location.
- Implement outdoor ESP32 communication.
- Implement offline operation.
- Power profiles, Wi-Fi modes and button.
- Presence-aware display.
- Basic web interface and persistent settings.

### M3 - Interactive interface

- Multiple screens.
- Gesture detection.
- Display refresh optimization.

### M4 - Climate observatory

- Historical weather API evaluation.
- Historical temperature comparisons.
- Climate trend visualization.

### M5 - Garden assistant

- Frost detection and forecasts.
- Weather-related garden recommendations.
- Telegram notifications.

### M6 - Administration

- Local web interface.
- Persistent configuration.
- OTA updates.

## Current priority

M1 - Hardware porting.

Do not start implementing later milestones until
the initial hardware port has been validated.
