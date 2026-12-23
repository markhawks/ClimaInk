# Session handoff

Read this file first when starting a session. It describes the state at the end of
the last one. Details are in the linked documents.

**Last session:** 2026-12-23
**Milestone:** M1 - Hardware porting, in progress

## Current state

The firmware compiles for the Freenove ESP32-S3 N16R8 and the bare board has been
tested. The ClimaInk firmware itself has **not** run on the board yet: this needs
the display, the BME280 and an OpenWeatherMap key.

## Firmware on the board

**ClimaInk Hardware Diagnostics**, uploaded on 2026-12-23, built before commit
`16caccae`. Compared with the repository it lacks the full chip revision and the
detailed Wi-Fi error messages.

It contains private Wi-Fi credentials: do not share a dump of the board. The
original firmware was saved before the upload, see [BACKUP.md](BACKUP.md).

## Completed

- ESP32-S3 environment, provisional GPIO map, 16 MB partition table.
- RGB LED out-of-bounds fix, battery monitoring disabled on the new board.
- Credentials in `secrets.h`, ignored by Git.
- Hardware diagnostics tool in `diagnostics/`.
- CI configured for all environments and the diagnostics. GitHub Actions was enabled
  on the fork on 2026-12-23: check the results with `gh run list` or in the Actions
  tab.
- End-of-session backup, `scripts/end-session.sh`.

## Results

Builds on 2026-12-23, without `secrets.h`, all successful:

| Build | RAM | Flash |
|---|---|---|
| `dfrobot_firebeetle2_esp32e` | 32.4% | 46.4% |
| `firebeetle32` | 19.9% | 46.4% |
| `freenove_esp32s3_n16r8` | 31.9% | 21.5% |
| Diagnostics | 28.6% | 11.8% |

Hardware tests, details in [HARDWARE.md](HARDWARE.md):

| Test | Result |
|---|---|
| Board identification, flash 16 MB, PSRAM 8 MB | PASS |
| PSRAM write and read back | PASS |
| Wi-Fi scan, connection, NTP | PASS |
| 10-minute stability | PASS |
| RGB LED | **Not confirmed**, needs the owner to look at it |
| BME280, display, full firmware cycle | Not run |

## Architecture decisions

| Decision | Reason |
|---|---|
| Board differences behind `BOARD_CLIMAINK_S3` | Upstream targets stay unchanged |
| Keep the upstream runtime with deep sleep in M1 | Validate the hardware first, event-driven runtime in M2 |
| Keep OpenWeatherMap in M1 | Open-Meteo to be evaluated later |
| Two 6.25 MB app slots | Ready for OTA in M6 |
| Diagnostics share `config.cpp` with the firmware | Pins are tested exactly as used |
| Partial refresh only with explicit confirmation | Risk of permanent panel damage |
| Wi-Fi portal in M2, full administration in M6 | Setup without recompiling |

More in [ARCHITECTURE.md](ARCHITECTURE.md).

## Commits

On `develop`, pushed to `origin` on 2026-12-23. `main` is unchanged:

| Commit | Content |
|---|---|
| `9a28151a` | ESP32-S3 support and documentation |
| `16caccae` | Hardware diagnostics, CI, test results |
| `b5dd2634` | Session procedures, backup script, this file |
| Next one | Update of this file, first CI run |

Use `git log origin/develop..develop` to list commits not pushed yet.

## Open issues

1. The GPIO map is untested with real peripherals.
2. HAT revision and panel version are unknown until delivery. Upstream reports low
   contrast with HAT rev 2.3.
3. The diagnostics display detection is not validated on a real HAT.
4. The latest diagnostics changes are compiled but not tested on the board.
5. `secrets.h` still needs an OpenWeatherMap key with One Call 3.0 and the real
   location.
6. With the upstream runtime, the BME280 is read only if Wi-Fi, NTP and the weather
   API all work. To be solved in M2.

ESP32-S3 supports 2.4 GHz Wi-Fi only.

## Next activities, by priority

1. Confirm the RGB LED: diagnostics menu, option 5. Expected: red, green, blue, off.
2. Study the documentation on e-paper partial refresh: Waveshare manual, panel
   controller datasheet, GxEPD2 driver. No hardware needed.
3. Assess the feasibility of an HH:MM clock updated every minute, 1440 updates per
   day, using the result of the previous point.
4. Evaluate an 800x480 graphical simulator on Linux, to design the screens without
   the panel.
5. On delivery: check HAT revision and panel label, wire and test the BME280, then
   the Waveshare display with a full refresh.
6. Run the complete ClimaInk firmware cycle and close M1.
7. M2: event-driven runtime and Wi-Fi configuration through a web portal.
8. Later: evaluate Open-Meteo as an alternative to OpenWeatherMap.

Points 7 and 8 start only after M1 has been validated.

## Waiting for delivery

- Waveshare 7.5" e-paper V2 display with driver HAT
- BME280 sensor
