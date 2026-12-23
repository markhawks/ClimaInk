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
- [ ] RGB LED, visual confirmation
- [ ] BME280
- [ ] E-paper display, full refresh
- [ ] Complete update cycle with deep sleep
- [ ] E-paper partial refresh evaluation (input for M2 and M3)

M1 keeps the upstream runtime (everything in `setup()`, then deep sleep) and
OpenWeatherMap as the weather provider.

## M2 - Local weather station

- [ ] Event-driven runtime for the indoor station
- [ ] Clock and local sensor acquisition
- [ ] Outdoor ESP32 communication (ESP-NOW proposed)
- [ ] Offline operation with cached data
- [ ] Wi-Fi configuration through a web portal: when no network is configured or
      reachable, the station opens its own access point with a setup page.
      Credentials are stored in NVS, `secrets.h` remains as a development default
- [ ] Evaluate Open-Meteo as an alternative to OpenWeatherMap

## M3 - Interactive interface

- [ ] Multiple screens
- [ ] Touchless gestures with the HC-SR04
- [ ] Display refresh optimization

## M4 - Climate observatory

- [ ] Historical weather API evaluation
- [ ] Comparison with five-year averages
- [ ] Climate trend visualization

## M5 - Garden assistant

- [ ] Frost detection and forecasts
- [ ] Garden recommendations
- [ ] Telegram notifications

## M6 - Administration

Extends the M2 Wi-Fi portal to the complete web administration.

- [ ] Local web interface: location, sensor calibration, display, alerts, API
- [ ] Persistent configuration
- [ ] OTA updates (the partition table already has two app slots)

Later milestones start only after the M1 hardware tests have passed.
