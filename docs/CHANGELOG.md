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
- CI also compiles the new environment.

### Fixed

- Out-of-bounds read in `disableBuiltinLED()` on boards with an addressable RGB
  LED, which could freeze the flash and PSRAM pins.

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

- No hardware test has been performed yet.
- The GPIO map, HAT revision and panel version are provisional.
- Partial refresh and a clock updated every minute must be evaluated on hardware,
  see [ARCHITECTURE.md](ARCHITECTURE.md).
