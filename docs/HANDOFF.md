# Session handoff

Read this file first when starting a session. It describes the state at the end of
the last one. Details are in the linked documents.

**Last session:** 2026-12-24 (session 003)
**Milestone:** M1 - Hardware porting, in progress

## Current state

The software downloads real forecasts and air quality from **Open-Meteo on the ESP32-S3**, with the
headless test program. The simulator draws those data with the ClimaInk Dashboard.

The ClimaInk firmware itself (`src/main.cpp`) has **not** run on the board: it needs the display
and the BME280, and it still uses OpenWeatherMap.

## Firmware on the board

**Headless test**, environment `freenove_esp32s3_n16r8_headless`, uploaded on 2026-12-24, same
sources as commit `d92ae23b`. It makes at most 12 cycles after each start and 20 a day, then only
prints the memory.

It contains private Wi-Fi credentials, the OpenWeatherMap key and the coordinates: do not share a
dump of the board. The original firmware was saved before the first upload, and its SHA256 was
checked again before this one, see [BACKUP.md](BACKUP.md).

## Completed

- ESP32-S3 environment, provisional GPIO map, 16 MB partition table.
- RGB LED out-of-bounds fix, battery monitoring disabled on the new board.
- Credentials in `secrets.h`, ignored by Git.
- Hardware diagnostics tool in `diagnostics/`.
- Neutral weather data, HTTPS download, Open-Meteo forecast and air quality, OpenWeatherMap behind
  the same interfaces. Progress in the [plan](WEATHER_PROVIDER_PLAN.md).
- Import of the data downloaded by the board into the simulator.
- Missing fields and repeated alerts of OpenWeatherMap, division by zero in the Classic graph.
- CI for all environments and the diagnostics: **successful on Linux, Windows and
  macOS** at commit `54dde31a`, see [DEVELOPMENT.md](DEVELOPMENT.md). For `df94b26d` see
  the results below.
- Research on [e-paper refresh](research/EPAPER.md).
- Linux display simulator: 14 scenarios pass, also with memory checks, see the
  [report](research/DISPLAY_SIMULATOR.md). The CI job passed on GitHub.
- Out-of-bounds writes in `drawOutlookGraph()` corrected.
- Requirements of the new user interface in [UI_DESIGN.md](UI_DESIGN.md).
- [Live Display Simulator](LIVE_SIMULATOR.md), Standalone mode on Linux. Automatic tests
  pass, also with memory checks. **Manual test by the owner: passed** on 2026-12-24, with the
  original dashboard and the placeholders.
- ClimaInk Dashboard, **frozen at revision 3** by the owner, in the simulator only. Added later: name of
  the provider and text for alerts not available, both to be checked by the owner.
- Central GPIO table in [HARDWARE.md](HARDWARE.md).
- Requirements for power profiles, Wi-Fi modes, button and NVS settings, documented in
  [ARCHITECTURE.md](ARCHITECTURE.md). Not implemented.
- Requirements for the presence-aware display with the HC-SR501, and evaluation of the
  `PresenceManager` and `DisplayScheduler` modules. Not implemented.
- End-of-session backup, `scripts/end-session.sh`.

## Results

Local builds on 2026-12-24, with `secrets.h`:

| Build | RAM | Flash |
|---|---|---|
| `freenove_esp32s3_n16r8` | 31.9% | 21.5% |
| `freenove_esp32s3_n16r8_headless` | 34.6% | 21.5% |
| `dfrobot_firebeetle2_esp32e` | 32.4% | 46.5% |

Simulator tests on 2026-12-24, all passed, without memory checks because the sanitizer libraries are not
installed on the workstation:

| Test | Result |
|---|---|
| Classic, 16 scenarios, approved images | PASS, unchanged |
| ClimaInk Dashboard, 21 scenarios with and without labels | PASS, unchanged |
| Dashboard layout | PASS, 357 layouts |
| Weather data and Open-Meteo parser | PASS, 68 checks |
| Firmware functions, viewer, window (32 actions) | PASS |
| 9 future scenarios for presence and battery | Not run, only the files are checked |

GitHub Actions:

| Commit | Result |
|---|---|
| `c247218b` | Ubuntu, Windows and simulator passed. macOS cancelled by GitHub, as before |
| `88ff5e51` | **Simulator failed** in compilation: the new limit on the local data of a function was applied also with the memory checks, which enlarge them. Corrected in the next commit, still to be confirmed by the CI |

Because of that failure **the weather tests have never run with the memory checks**.

Hardware tests, details in [HARDWARE.md](HARDWARE.md):

| Test | Result |
|---|---|
| Board identification, flash 16 MB, PSRAM 8 MB | PASS |
| PSRAM write and read back | PASS |
| Wi-Fi scan, connection, NTP | PASS |
| 10-minute stability | PASS |
| RGB LED | PASS, confirmed visually by the owner on 2026-12-24 |
| Headless test: Wi-Fi, NTP, Open-Meteo, faults, missing display | PASS, 3 cycles |
| 12 consecutive cycles, about one hour | **Not completed**: recording stopped at the end of the session |
| BME280, display, full firmware cycle | Not run |

## Architecture decisions

| Decision | Reason |
|---|---|
| Board differences behind `BOARD_CLIMAINK_S3` | Upstream targets stay unchanged |
| Keep the upstream runtime with deep sleep in M1 | Validate the hardware first, event-driven runtime in M2 |
| Open-Meteo as the future default, OpenWeatherMap still supported | Free without a key for non-commercial use, see [ARCHITECTURE.md](ARCHITECTURE.md#decided-weather-providers) |
| One Call 3.0 is not a prerequisite | It needs a separate subscription |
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

On `develop`. The commits up to `88ff5e51` are on `origin`. `main` is unchanged:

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
| `c42ecf2a` | User interface and Live Display Simulator requirements |
| `e58a2ee4` | Live Display Simulator, Standalone mode |
| `dce038ad`, `583a3551` | ClimaInk Dashboard, up to revision 3 |
| `13bfc6b1`, `b3dd07dd` | Division by zero, missing fields and alerts |
| `63bd7f39` | Headless test |
| `7552b290`, `c247218b` | Analysis, decisions and plan for the weather providers |
| `662b1c54` | Neutral weather data and Open-Meteo |
| `40d1fca3` | Data of the board in the simulator |
| `d92ae23b` | Open-Meteo in the headless test |
| `88ff5e51` | Results of the first test |
| Next one | CI correction and this file |

Use `git log origin/develop..develop` to list commits not pushed yet.

## Open issues

1. The GPIO map is untested with real peripherals.
2. HAT revision and panel version are unknown until delivery. Upstream reports low
   contrast with HAT rev 2.3.
3. The diagnostics display detection is not validated on a real HAT.
4. The latest diagnostics changes are compiled but not tested on the board.
5. OpenWeatherMap One Call 3.0 answers 401: the "One Call by Call" subscription is missing. Air
   Pollution answers.
6. With the upstream runtime, the BME280 is read only if Wi-Fi, NTP and the weather
   API all work. To be solved in M2.
7. The GxEPD2 "full" refresh is the fast one. The complete refresh recommended by the
   vendors is never run, see [EPAPER.md](research/EPAPER.md). The driver change is
   postponed until the panel is identified.
8. The HC-SR501 is compatible according to its datasheet, but its output must be measured
   before connecting it, see [HARDWARE.md](HARDWARE.md).
9. The CI has no result on macOS: GitHub cancels the job in the queue.
10. The two services give very different air quality for the same place and hour. They are models: a
    local sensor is needed to judge.
11. With OpenWeatherMap, missing wind, UV index, visibility, precipitation probability and pollutants
    are still 0. The original Classic layout has the same limit with Open-Meteo.
12. The neutral data have no official alerts and no moon data: night icons are without the moon.

ESP32-S3 supports 2.4 GHz Wi-Fi only.

## Next activities, by priority

1. Check the CI after the correction, in particular the weather tests with the memory checks.
2. Repeat the 12 cycles of the headless test without interruptions, see
   [DEVELOPMENT.md](DEVELOPMENT.md#headless-test).
3. Visual check by the owner of the Dashboard with real data:
   `make -C simulator live SCENARIO=board/open-meteo`.
4. Provider settings in NVS (step 7 of the [plan](WEATHER_PROVIDER_PLAN.md)), then use of the neutral
   data in the firmware.
5. If One Call 3.0 is activated: restart the board, import the log and compare the two providers.
6. Before a public release: the [questions](WEATHER_PROVIDER_PLAN.md#before-a-public-release) about terms
   and attribution.
7. Send the [questions](research/VENDOR_QUESTIONS.md) to Waveshare and Good Display.
8. Confirm the points "Still open" in [ARCHITECTURE.md](ARCHITECTURE.md) and "Decisions needed" in
   [UI_DESIGN.md](UI_DESIGN.md).
9. Propose the `drawOutlookGraph()` corrections to the upstream project, if authorized.
10. On delivery: check HAT revision and panel label, wire and test the BME280, then the display with a full
    refresh. Then the complete firmware cycle, and close M1.
11. M2: event-driven runtime and Wi-Fi configuration through a web portal.

## Waiting for delivery

- Waveshare 7.5" e-paper V2 display with driver HAT
- BME280 sensor
