# Changelog

## Unreleased - M1 hardware porting

Based on upstream `lmarzen/esp32-weather-epd` at commit `c78ad15e`.

### Added

- PlatformIO environment `freenove_esp32s3_n16r8` (16 MB flash, 8 MB octal PSRAM,
  two OTA app slots).
- ClimaInk board profile, `BOARD_CLIMAINK_S3`: provisional GPIO map, Waveshare HAT
  driver, Italian locale, metric units, Europe/Rome time zone.
- Private configuration in `include/secrets.h`, ignored by Git, with the template
  `include/secrets.h.example`.
- Roadmap and technical documentation.
- CI compiles all three firmware environments and the diagnostics.
- ClimaInk Hardware Diagnostics, an independent project in `diagnostics/`.
- Roadmap: Wi-Fi configuration through a web portal in M2.
- End-of-session backup, `scripts/end-session.sh`, documented in
  [BACKUP.md](BACKUP.md).
- Linux display simulator in `simulator/`: 14 scenarios compared with approved images, 9
  future scenarios for presence and battery, CI job on Ubuntu.
- Central GPIO table in [HARDWARE.md](HARDWARE.md), and questions for the display
  [manufacturers](research/VENDOR_QUESTIONS.md).
- User interface requirements in [UI_DESIGN.md](UI_DESIGN.md): layouts, four screens,
  languages, units and location. Not implemented.
- [Live Display Simulator](LIVE_SIMULATOR.md), Standalone mode on Linux: SDL3 window with
  navigation, scenarios, zoom, full screen, PNG and virtual refresh counters.
- Provisional ClimaInk Dashboard, revision 3, not approved yet, in the simulator only: British
  English, metric units, old and offline data marked. Feels like, indoor comfort, forecast
  humidity, European Air Quality Index (EAQI) and compact status bar. Icons without names,
  which an option restores, also in the Live Display Simulator. The other screens are
  placeholders.
- Headless test of the firmware for a board without display and sensor, run on the board, see
  [DEVELOPMENT.md](DEVELOPMENT.md).
- Neutral weather data, common HTTPS download, Open-Meteo forecast and air quality, and the same
  interfaces for OpenWeatherMap. Used by the headless test only: the firmware still uses the
  original OpenWeatherMap functions.
- Simulator: real data downloaded by the board, and tests of the Open-Meteo parser with damaged
  answers.
- Dashboard, in the simulator: name of the provider in small text, and "Official alerts not
  available" instead of "No weather warnings" if there is no service of alerts.
- Fixed a division by zero in the original outlook graph: without precipitation in the next
  24 hours the drawing practically never ended.
- Weather answers without essential values are refused as incomplete. Missing feels like,
  humidity and pressure are `--` instead of -273°, 0% and 0 hPa. Wind, UV index, visibility,
  precipitation probability and pollutants still become 0 if they are missing.
- Weather alerts no longer accumulate when the board does not enter deep sleep.
- Research documents: [e-paper refresh](research/EPAPER.md),
  [display simulator](research/DISPLAY_SIMULATOR.md) and
  [weather providers](research/WEATHER_PROVIDERS.md).
- Decisions and [implementation plan](WEATHER_PROVIDER_PLAN.md) for the weather providers:
  neutral data model, Open-Meteo as the future default, separate providers for forecast, air
  quality, history and alerts, no automatic change.
- Requirements and design for power profiles, Wi-Fi modes, button, presence-aware
  display and persistent settings, see [ARCHITECTURE.md](ARCHITECTURE.md). Not implemented.
- Session start and end procedures in `CLAUDE.md`, and [HANDOFF.md](HANDOFF.md).

### Fixed

- Out-of-bounds read in `disableBuiltinLED()` on boards with an addressable RGB
  LED, which could freeze the flash and PSRAM pins.
- Out-of-bounds writes in `drawOutlookGraph()`: the coordinate vectors reserved memory
  but had size zero. Found with the simulator, confirmed with AddressSanitizer. The
  dashboard image is unchanged.

### Changed

- Battery monitoring is disabled on the new board only.

### Build results

Local builds on 2026-12-23, without `secrets.h`:

| Environment | RAM (bytes) | Flash (bytes) |
|---|---|---|
| `dfrobot_firebeetle2_esp32e` | 106,112 / 327,680 (32.4%) | 1,460,121 / 3,145,728 (46.4%) |
| `firebeetle32` | 106,112 / 532,480 (19.9%) | 1,460,121 / 3,145,728 (46.4%) |
| `freenove_esp32s3_n16r8` | 104,584 / 327,680 (31.9%) | 1,407,541 / 6,553,600 (21.5%) |

RAM and flash usage of the two upstream environments is the same as before the
changes.

### Known issues

- Only the bare board has been tested, with the diagnostics (see
  [HARDWARE.md](HARDWARE.md)). The ClimaInk firmware has not run on it yet.
- ESP32-S3 supports 2.4 GHz Wi-Fi only. This is a hardware limit.
- The GPIO map, HAT revision and panel version are provisional.
- `drawOutlookGraph()` divides by zero when no precipitation is forecast. On Linux it blocks
  the simulator with Classic. The effect on the ESP32 has not been verified.
- Partial refresh must be evaluated on hardware. The clock was removed from
  the requirements to protect the panel, see [EPAPER.md](research/EPAPER.md).
