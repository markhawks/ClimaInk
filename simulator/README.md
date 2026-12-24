# ClimaInk display simulator

Feasibility test: it draws the original ClimaInk dashboard on Linux and saves it as an
800x480 PNG. Results and limits are in
[DISPLAY_SIMULATOR.md](../docs/research/DISPLAY_SIMULATOR.md).

The firmware renderer, fonts, icons, Adafruit GFX and GxEPD2 are the real ones, compiled
without changes. Only the hardware is simulated: the UC8179 display controller receives
the same bytes as the real one.

## Use

Requirements: `g++`, `make`, `libpng` headers, and the firmware compiled at least once
with PlatformIO, which downloads the libraries and the Arduino core.

```sh
cd simulator
make run
```

Output in `out/`:

- `dashboard.png`: the dashboard after a full refresh;
- `dashboard_partial.png`: five minutes later, after a partial refresh.

The program prints each refresh with its type and the changed area. It ends with an
error if the panel is used incorrectly.

Other scenarios: `make run SCENARIO=<directory>`, with `onecall.json` and
`air_pollution.json` in OpenWeatherMap format. `scenarios/make_winter.py` generates the
example, with invented data.

## Privacy

`secrets.h` is never read: the build generates a replacement with public values.
Do not add scenarios with your real location.

## License

GPL-3.0-or-later, like the project.

No third-party code is copied here. The build uses the installed copies of GxEPD2
(GPL-3.0), Adafruit GFX (BSD), ArduinoJson (MIT), the Arduino core for ESP32
(LGPL-2.1-or-later) and the AQI library in the repository (LGPL-2.1).
