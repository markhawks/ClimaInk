# ClimaInk display simulator

It draws the ClimaInk screens on Linux, saves them as 800x480 PNG files and checks how the
panel is used. Results and limits are in
[DISPLAY_SIMULATOR.md](../docs/research/DISPLAY_SIMULATOR.md).

The firmware renderer, fonts, icons, Adafruit GFX and GxEPD2 are the real ones, compiled
without changes. Only the hardware is simulated: the UC8179 display controller receives
the same bytes as the real one.

There are two programs: `climaink-sim`, without a window, for the tests, and
`climaink-live`, the [Live Display Simulator](../docs/LIVE_SIMULATOR.md).

## Requirements

`g++`, `make`, Python 3.11 or later, the `libpng` headers, and the libraries downloaded by
PlatformIO. If the firmware was never compiled:

```sh
pio pkg install -d platformio -e freenove_esp32s3_n16r8
```

## Live Display Simulator

It also needs SDL 3.4 or later, on Fedora the package `SDL3-devel`.

```sh
make live                 # opens the window
make live SCENARIO=frost
```

From Visual Studio Code: *Terminal > Run Task > ClimaInk: Live Display Simulator*.

| Key | Action |
|---|---|
| Left, Right, `1` to `4` | Change screen |
| Up, Down | Change scenario |
| `L` | Classic or ClimaInk layout |
| `D` | ClimaInk descriptive labels, on or off |
| `R`, `P` | Virtual refresh, full or partial |
| `S` | Save the screen as PNG in `out/` |
| `+`, `-`, `0` | Zoom, fit to window |
| `F11` or `F`, `Esc` | Full screen, leave |
| `Ctrl+Q` | Close |

Classic is the original dashboard. ClimaInk has a provisional version of its Dashboard, and
placeholders for the other three screens.

`make test-live` tests the window with simulated events, without a screen.

## Command line

```sh
cd simulator
make run SCENARIO=frost   # one Classic scenario and its ClimaInk version, in out/
make test                 # all the scenarios
./build/climaink-sim --climaink --labels --imperial scenarios/frost.json build/weather out
make update               # replace the approved images
```

After `make update`, look at the new images in `expected/` before a commit.

Memory checks, with the `libasan` and `libubsan` packages installed:

```sh
make clean && make test SANITIZE=1
```

## Tests

For each file in `scenarios/` the test checks:

- the image, pixel by pixel, against the approved one in `expected/`;
- the number and type of refreshes;
- that a partial refresh changes only a few pixels, where a limit is given;
- that the panel is used correctly;
- that two runs give the same image.

If an image is different, `out/diff/` shows the different pixels in black.

| Scenario | Content |
|---|---|
| `normal`, `normal_partial`, `unchanged_partial` | All data available, then a partial refresh with new or identical data |
| `frost` | Temperatures below zero, frost alert |
| `sensor_missing` | BME280 not found |
| `network_missing`, `wifi_failed`, `time_failed` | Network not found, connection failed, NTP failed |
| `forecast_unauthorized`, `forecast_timeout`, `air_unavailable` | Errors of the weather services |
| `stale_forecast` | Forecast 8 hours old |
| `misuse_lost_image`, `misuse_left_on` | Deliberate mistakes, which the simulator must report |
| `mild` | No warnings and no precipitation. It also protects from a division by zero in the original graph |
| `partial_data` | Fields missing in the answers of the weather services |
| `outdoor_old`, `outdoor_offline`, `on_battery`, `hardware_unknown`, `long_texts` | Only for ClimaInk: `layouts` in the file |

Every scenario is also drawn with the ClimaInk Dashboard and compared with
`expected/climaink/` and, with descriptive labels, `expected/climaink-labels/`: provisional
images not approved yet. The optional `climaink` object contains the simulated values of hardware
that does not exist yet. Another test checks that no text or icon overlaps or is shortened.

`scenarios/make_weather.py` generates the weather data: invented values, a fixed date and no
real location.

### Future scenarios

`scenarios/future/` describes presence and battery cases as a list of events and expected
results in words. They need modules that do not exist yet, so the test only checks that the
files are valid and reports them as **NOT RUN**.

### Parser and display fault

`climaink-firmware-test` checks the firmware functions with damaged data: answers without
essential fields are refused, warnings do not accumulate, and a BUSY signal that never ends
does not block the driver.

### Weather providers

`climaink-weather-test` checks the neutral data and the Open-Meteo parser: complete, chunked and
truncated answers, missing values, wrong units, all the weather codes. `recorded/` contains real answers
for a public place, from [Open-Meteo.com](https://open-meteo.com/), licence
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

To draw the data downloaded by the board see
[DEVELOPMENT.md](../docs/DEVELOPMENT.md#real-data-in-the-simulator).

## Privacy

`secrets.h` is never read: the build generates a replacement with public values.
Do not add scenarios with your real location.

## License

GPL-3.0-or-later, like the project.

No third-party code is copied here. The build uses the installed copies of GxEPD2
(GPL-3.0), Adafruit GFX (BSD), ArduinoJson (MIT), the Arduino core for ESP32
(LGPL-2.1-or-later) and the AQI library in the repository (LGPL-2.1).
