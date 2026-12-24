# Display simulator research

Date: 2026-12-24. **The feasibility test succeeded** and the simulator now has 14
scenarios with automatic tests. The code and the instructions are in
[simulator/](../../simulator/README.md). This document contains the scenario results, the
report of the first test and the evaluation written before it.

Goal: design the 800x480 screens on Linux, without the panel, using the same C++
drawing code as the firmware.

Each statement is marked **[C]** confirmed, by a cited source or by reading the
code, or **[H]** hypothesis, still to be verified.

## Scenarios and tests

All 14 scenarios pass on Fedora with GCC 16, also with AddressSanitizer and
UndefinedBehaviorSanitizer. The steps
of the CI job were rehearsed in a clean Ubuntu 24.04 container with GCC 13: same images, all
scenarios pass. The job then **passed on GitHub** at commit `df94b26d`. With the `drawOutlookGraph()` defect restored on purpose, 8 scenarios fail,
so the job would have found it.

The approved images are in [simulator/expected/](../../simulator/expected/).

### What the scenarios show about the current firmware

1. **An old forecast looks current.** In `stale_forecast` the status bar shows 18:00, but the
   data is from 10:00 and nothing says so. Today it cannot happen, because the firmware
   draws only just downloaded data. M2 will use cached data and must show its age.
2. **A network error hides everything else**, including the indoor sensors, which are not
   read. Already planned for M2.
3. **Some messages are not translated**: "BME not found", "Unauthorized", "Read Timeout",
   "Service Unavailable". They come from the upstream Italian locale.
4. **Drawing identical content twice changes no pixels**, but it is still a refresh for the
   panel. Skipping it is a task of the future `DisplayScheduler`.

### Future scenarios

Nine scenarios for presence and battery are ready as descriptions: empty house, short
passage, long presence, button in standby, PIR disabled, end of daylight saving time, power
saving, return of USB power and unknown battery. They are **not run**: `PresenceManager`,
`DisplayScheduler` and the power management do not exist yet.

## Feasibility test report

![Original dashboard drawn by the simulator](images/simulator_dashboard.png)

Original upstream dashboard with the ClimaInk Italian profile. The weather data is
invented.

### Result

| Question | Answer |
|---|---|
| Does the renderer compile on Linux without changes? | Yes, no firmware file was modified |
| Original fonts and icons? | Yes |
| Original JSON parser and Italian locale? | Yes |
| Is the result repeatable? | Yes, identical files on repeated runs, with another system time zone and with a different compiler configuration |
| Are private credentials included? | No: `secrets.h` is not read, and none of its values is in the program |
| Time | About 6 s for a complete build, 0.1 s to draw |

### Better than planned

The evaluation proposed a replacement for the GxEPD2 class and for the Arduino `String`.
Neither was needed:

- `String`, `Print` and `Stream` are compiled from the installed Arduino core;
- the real GxEPD2 driver runs, and only the UC8179 controller is simulated, in about 200
  lines. It receives the same bytes as the real one.

So the simulator also checks how the panel is used.

### Refreshes observed

| Refresh | Pixels changed | Note |
|---|---|---|
| First drawing | 36,127 | Recognized as **fast**, which confirms the finding in [EPAPER.md](EPAPER.md) |
| Five minutes later | 256, less than 0.1% | Partial: indoor temperature, humidity and update time |

In a deliberate misuse test, deep sleep without restoring the previous image and no power
off after a partial refresh, the simulator reported both mistakes.

### Defects found

1. **Upstream, `renderer.cpp`, `drawOutlookGraph()`:** the vectors `x_t` and `y_t` use
   `reserve()` and are then written with `[]`, but their size is still zero. This is
   undefined behavior. It works because the memory exists, so there is no visible
   effect. **Corrected** by
   using `resize()`. AddressSanitizer reports `container-overflow` before the change and
   nothing after it, and the image is identical.
2. **GxEPD2 1.6.8:** `_pulldown_rst_mode` is copied before being initialized. Harmless,
   because `init()` sets it later.

After the correction, AddressSanitizer and UndefinedBehaviorSanitizer report nothing in any
scenario.

### Limits

- The PNG has not been compared with the real panel, which has not been delivered. The
  layout matches the upstream photos by eye.
- Ghosting, contrast, colors and actual refresh times are not simulated: the times are the
  nominal ones.
- `setup()` in `main.cpp` is not executed: the simulator repeats its drawing sequence,
  which must be kept aligned by hand.
- Only the commands used by this driver are simulated, and window refresh is not.
- `long` has 64 bits instead of 32. No differences were seen in this scenario.
- Tested only on Fedora. It needs the libraries downloaded by a PlatformIO build.
- There is no presence management to simulate yet: it does not exist in the firmware.

### Recommended next steps

1. Done: scenarios, comparison with approved images, CI job for Linux.
2. More scenarios when needed: heat, long texts, many alerts, low battery screen.
3. `PresenceManager` and `DisplayScheduler` developed here first, with simulated time and
   events, then on the board.

4. A window to browse the screens: requirements in
   [LIVE_SIMULATOR.md](../LIVE_SIMULATOR.md).

Each step needs authorization.

---

# Evaluation before the test

## Summary

1. **It looks feasible without changing the renderer** [H]. `renderer.cpp` only uses
   Adafruit GFX style drawing calls and the GxEPD2 paging calls [C].
2. **Fonts and icons can be reused as they are**: they are C arrays [C].
3. **Recommended:** a small independent project, `simulator/`, that compiles the real
   renderer for Linux and writes PNG files. A live window can be added later.
4. It shows layout, text and icons faithfully. It **cannot** predict ghosting,
   contrast or panel life.

## What the existing code needs

Read in the current source, all [C]:

| Part | Depends on | Needed on Linux |
|---|---|---|
| `renderer.cpp` | Adafruit GFX methods, GxEPD2 paging, SPI and GPIO only to power the display | Fake display, empty GPIO and SPI functions |
| `display_utils.cpp` | ADC and `gpio_hold` functions, Wi-Fi and HTTP error codes | Stub headers |
| `api_response.cpp` | ArduinoJson reading from a `WiFiClient` | Fake client that reads a file |
| Locale, conversions, `_strftime` | Mostly standard C++ | Little or nothing |
| Fonts, icons | `PROGMEM` | An empty macro |
| All | Arduino `String`, `Print`, `Serial` | Compatible implementation |
| Adafruit GFX | `Arduino.h`, `Print.h`, Adafruit BusIO headers | Stub headers |

## How it would work

```text
JSON files, fake sensors, fixed time
              |
   real renderer, fonts, icons, locale
              |
        real Adafruit GFX
              |
 fake GxEPD2_BW: 800x480, 1 bit, 48,000 bytes
              |
     PNG file        window (later)
```

The key is a replacement `GxEPD2_BW.h`, found first by the compiler, with a class
that has the same name and methods. The firmware source then stays the same [H].

## Alternatives

| Option | Advantages | Disadvantages |
|---|---|---|
| **A. Native build with a small Arduino layer of our own** | Real renderer, few dependencies, works in CI | We write and maintain the layer |
| B. Native build with [EpoxyDuino](https://github.com/bxparks/EpoxyDuino) | `String`, `Print`, `Serial` and PlatformIO support ready, MIT [C] | Last updated January 2025 [C]; ESP32 headers still missing; compatibility with our code unknown [H] |
| C. [display-sim](https://github.com/dmatking/display-sim) | SDL2 window, PNG, runs without a screen [C] | **No license found in the repository** [C]: we should not include it. C only, and it still needs an Arduino layer |
| D. [Wokwi](https://docs.wokwi.com/getting-started/supported-hardware) | Runs the real ESP32-S3 firmware [C] | CI runs in the cloud and receives the firmware [C]; support for this 7.5" panel not found |
| E. [Espressif QEMU](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/tools/qemu.html) | Official, emulates the ESP32-S3, has a virtual framebuffer [C] | The framebuffer is not the UC8179: it needs a different display driver |
| F. Redraw the screens with HTML or another library | Quick mock-ups | Two versions of the same screen, different fonts and measurements |

D and E test the firmware on the processor, a different goal from designing screens.

## Requested features

| Feature | Feasible | Notes |
|---|---|---|
| 800x480 monochrome framebuffer | Yes | Same format as the panel, 1 bit per pixel |
| Existing C++ renderer | Likely [H] | To be proven with a first compilation |
| Original fonts and icons | Yes | Same data and same drawing library |
| Simulated sensors and forecasts | Yes | Scenarios: normal, frost, heat, alerts, missing sensor, network error |
| Simulated partial refresh | In part | See below |
| PNG export | Yes | `libpng` is already installed; [stb_image_write](https://github.com/nothings/stb) is an alternative |
| CI | Yes | Linux job, no screen needed for PNG |

### Partial refresh

Useful and realistic:

- compare two images and highlight the pixels that change;
- show the changed area, aligned to 8 pixels horizontally;
- count partial and full refreshes, per day and since the last full one;
- report an error if `powerOff()` is missing after a partial refresh, or if more than
  5 partial refreshes run in a row.

These checks implement the rules in [EPAPER.md](EPAPER.md). A ghosting effect could
be drawn, but only as an illustration: we have no data to calibrate it.

### Automatic comparison in CI

Each scenario produces a PNG that is compared with an approved reference. A
difference fails the job and saves both images. This needs a fixed time, time zone
and language, and test data without real coordinates or keys. Results should be
identical on every run because fonts are bitmaps, without smoothing [H].

## Risks

| Risk | Mitigation |
|---|---|
| `long` is 32 bits on ESP32 and 64 on Linux: some conversions may differ | Compile early, compare results with the board |
| Our `String` behaves differently from the Arduino one | Tests on the methods actually used, about a dozen |
| The simulator is trusted too much | Every layout is approved on the real panel |
| Upstream updates break the stub headers | CI compiles the simulator |
| Time spent on tools instead of M1 | Small steps, stop after the first if it does not work |

## Recommendations

Option A, in steps, each one approved separately:

1. **Feasibility test.** Compile the renderer on Linux and save one PNG of the current
   dashboard from sample data. If the renderer needs invasive changes, stop and
   evaluate option B.
2. **Scenarios.** Sample forecasts, sensors, errors, Italian texts.
3. **Refresh checks.** Differences between images, counters and rules.
4. **CI.** Compilation, then image comparison.
5. **Window**, only if PNG files are not enough. It needs SDL, not installed on the
   workstation.

Suggested choices:

- An independent `simulator/` directory, like `diagnostics/`, reading the source from
  `platformio/`. Firmware environments are not affected.
- PlatformIO [`native`](https://docs.platformio.org/en/latest/platforms/native.html)
  platform: same tool, and it uses the system GCC, already installed [C].
- The simulator is distributed under GPL-3.0-or-later like the project. Adafruit GFX
  is BSD, ArduinoJson and EpoxyDuino are MIT.

**When:** the simulator does not depend on the hardware, so step 1 can use the wait
for the delivery. It is a development tool, but not listed in M1: starting now is the
project owner's decision.

## Sources

Consulted on 2026-12-24: the links above, the ClimaInk source at commit `54dde31a`,
and the Adafruit GFX and GxEPD2 1.6.8 sources installed by PlatformIO. A GitHub
search for "GxEPD2 simulator" returned no projects.
