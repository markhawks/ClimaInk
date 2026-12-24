# Session handoff

Read this file first when starting a session. It describes the state at the end of
the last one. Details are in the linked documents.

**Last session:** 2026-12-24 (session 002)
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
- CI for all environments and the diagnostics: **successful on Linux, Windows and
  macOS** at commit `54dde31a`, see [DEVELOPMENT.md](DEVELOPMENT.md). At `df94b26d` Linux and
  Windows pass. The macOS job never started, for lack of GitHub machines: result pending.
- Research on [e-paper refresh](research/EPAPER.md).
- Linux display simulator: 14 scenarios pass, also with memory checks, see the
  [report](research/DISPLAY_SIMULATOR.md). The CI job passed on GitHub.
- Out-of-bounds writes in `drawOutlookGraph()` corrected.
- Requirements of the new user interface in [UI_DESIGN.md](UI_DESIGN.md). Not implemented.
- [Live Display Simulator](LIVE_SIMULATOR.md), Standalone mode on Linux. Automatic tests
  pass, also with memory checks, and the owner tested it by hand on 2026-12-24.
- Central GPIO table in [HARDWARE.md](HARDWARE.md).
- Requirements for power profiles, Wi-Fi modes, button and NVS settings, documented in
  [ARCHITECTURE.md](ARCHITECTURE.md). Not implemented.
- Requirements for the presence-aware display with the HC-SR501, and evaluation of the
  `PresenceManager` and `DisplayScheduler` modules. Not implemented.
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
| RGB LED | PASS, confirmed visually by the owner on 2026-12-24 |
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
| Basic web interface in M2, full administration in M6 | Setup without recompiling |
| Sensors every 5 minutes, 15 in power saving | Confirmed on 2026-12-24 |
| Power saving manual or automatic below 20% | Confirmed on 2026-12-24 |
| Portal automatic only without a valid configuration | A router failure must not open it |
| No clock, updates at most every 5 minutes with presence (HC-SR501) | Panel life |
| ClimaInk layout by default, original kept as Classic | New features without losing the original |
| British English and metric by default, Italian and imperial selectable, also in Classic | See [UI_DESIGN.md](UI_DESIGN.md) |
| Button on GPIO21 and PIR on GPIO8, subject to hardware test | Free pins, wake from deep sleep |
| One maintenance refresh every 24 hours without presence | Required by the manufacturers, subject to the panel specifications |
| Simulator with the real GxEPD2 driver | Also checks how the panel is used |

More in [ARCHITECTURE.md](ARCHITECTURE.md).

## Commits

On `develop`. The commits up to `df94b26d` are on `origin`. `main` is unchanged:

| Commit | Content |
|---|---|
| `9a28151a` | ESP32-S3 support and documentation |
| `16caccae` | Hardware diagnostics, CI, test results |
| `b5dd2634` | Session procedures, backup script, this file |
| `e4638403` | Update of this file |
| `54dde31a` | Python 3.13 in CI |
| `936c0de1` | Simulator, research, M2 requirements |
| `27c0498c` | Fix in the outlook graph |
| `df94b26d` | Simulator scenarios, tests and CI job |
| `c42ecf2a` | User interface and Live Display Simulator requirements (local) |
| Next one | Live Display Simulator, Standalone mode (local) |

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
7. The GxEPD2 "full" refresh is the fast one. The complete refresh recommended by the
   vendors is never run, see [EPAPER.md](research/EPAPER.md). The driver change is
   postponed until the panel is identified.
8. The HC-SR501 is compatible according to its datasheet, but its output must be measured
   before connecting it, see [HARDWARE.md](HARDWARE.md).

ESP32-S3 supports 2.4 GHz Wi-Fi only.

## Next activities, by priority

1. Draft of the ClimaInk Dashboard in the Live Display Simulator, if authorized.
   Answer the "Decisions needed" in [UI_DESIGN.md](UI_DESIGN.md).
2. Send the [questions](research/VENDOR_QUESTIONS.md) to Waveshare and Good Display.
3. Confirm the points "Still open" in [ARCHITECTURE.md](ARCHITECTURE.md).
4. Propose the `drawOutlookGraph()` correction to the upstream project, if authorized.
5. On delivery: check HAT revision and panel label, wire and test the BME280, then
   the Waveshare display with a full refresh.
6. Run the complete ClimaInk firmware cycle and close M1.
7. M2: event-driven runtime and Wi-Fi configuration through a web portal.
8. Later: evaluate Open-Meteo as an alternative to OpenWeatherMap.

Points 7 and 8 start only after M1 has been validated.

## Waiting for delivery

- Waveshare 7.5" e-paper V2 display with driver HAT
- BME280 sensor
