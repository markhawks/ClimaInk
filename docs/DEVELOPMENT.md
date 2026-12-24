# Development

## Requirements

Visual Studio Code with the PlatformIO extension. If `pio` is not in the `PATH`,
use `~/.platformio/penv/bin/pio`. Run the commands below from `platformio/`.

Verified setup: Fedora Linux 44, PlatformIO Core 6.2.0, esptool 4.11.0.

The workstation has two PlatformIO installations: 6.2.0 in `~/.platformio/penv` and
6.1.19 from the Fedora package, in `/usr/bin/pio`. Check which one is in use with
`pio --version`.

## Private configuration

```sh
cp include/secrets.h.example include/secrets.h
```

Fill in Wi-Fi, OpenWeatherMap key and location. Then check that Git ignores it:

```sh
git check-ignore -v include/secrets.h
```

- **Use the name of a 2.4 GHz network.** ESP32-S3 does not support 5 GHz: with a
  5 GHz name the connection fails with "network not found".
- Without `secrets.h` the project compiles with placeholders, and the ClimaInk
  environment prints a warning.
- Do not share `.bin` or `.elf` files: they contain your secrets in clear text.
- The serial log hides the API key but shows the SSID and the coordinates.

## Environments

| Environment | Board | Purpose |
|---|---|---|
| `dfrobot_firebeetle2_esp32e` | FireBeetle 2 ESP32-E | Upstream, default |
| `firebeetle32` | FireBeetle ESP32 | Upstream |
| `freenove_esp32s3_n16r8` | Freenove ESP32-S3 N16R8 | ClimaInk indoor station |
| `freenove_esp32s3_n16r8_headless` | Same board | Temporary bench test, see below |

The default environment is still the upstream one, so always pass `-e`:

```sh
pio run -e freenove_esp32s3_n16r8
```

## Upload and serial monitor

Use the USB-C port labeled "UART". On Fedora the kernel driver `cdc_acm` handles it
without extra software and creates `/dev/ttyACM0`. The number can change if other
serial devices are connected: check it with `pio device list`.

Access to the port depends on the system:

- By default the user must be in the `dialout` group.
- The Fedora package `platformio` installs
  `/usr/lib/udev/rules.d/99-platformio-udev.rules`. For the USB chip of this board
  (`1a86:55d3`) it sets permissions `0666`: every local user can open the port. This
  is the standard PlatformIO rule and it is active on the workstation.

Serial communication at 115200 baud and automatic reset through RTS are verified,
so pressing the buttons on the board should not be necessary. If an upload does
not start, hold BOOT, press and release RST, then release BOOT.

Uploading replaces the firmware on the board.

```sh
pio run -e freenove_esp32s3_n16r8 -t upload
pio device monitor -b 115200
```

## Headless test

`platformio/headless/main.cpp` tests the software on a board without display and BME280. It
downloads forecast and air quality from **Open-Meteo**, tries OpenWeatherMap once for the
comparison, calls the drawing functions, prints the data on the serial port and stays awake. It
replaces `src/main.cpp` only in its own environment: **the firmware still uses OpenWeatherMap**.

- Every line says `[PROVIDER]` for the weather service or `[LOCAL]` for the sensor.
- One cycle every 5 minutes, at most 12, then only the memory is monitored. A counter in NVS
  allows 20 cycles a day even with restarts. Downloads stop if the limit of the service is
  reached.
- The first cycle causes some faults on purpose: wrong certificate authority, no Wi-Fi, missing
  network, missing display.
- The program prints network name, address and coordinates. Record the log with the script, which
  replaces them. Check the log before sharing it: the weather suggests the location.

```sh
pio run -e freenove_esp32s3_n16r8_headless -t upload
~/.platformio/penv/bin/python headless/monitor.py /dev/ttyACM0 600 ../../headless.log
```

### Real data in the simulator

The log contains the downloaded data in the neutral format, without coordinates. Import them and
open the window, from `platformio/`:

```sh
python3 headless/import.py ../../headless.log
make -C ../simulator live SCENARIO=board/open-meteo
```

The scenarios are in `simulator/scenarios/board/`, ignored by Git. When OpenWeatherMap answers
too, `board/openweathermap` appears next to the other one: the Up and Down keys show the two
providers on the same Dashboard. The data are those of the download, they do not update alone.

### Results on 2026-12-24

First download from the board: forecast 5.1 KB in 1.2 s, air quality 1.4 KB in 1.2 to 1.6 s, with
certificate verification. Cost declared by the service: 3.6 and 1.0 requests.

| Test | Result |
|---|---|
| Flash, PSRAM, NVS, Wi-Fi, NTP | Passed |
| 48 hours, 8 days, 24 hours of air quality | Passed |
| Wrong certificate, no Wi-Fi: refused, old data kept | Passed |
| Missing network | Passed, 10 s |
| Missing display | Passed, 31 s, of which 28 ms of drawing |
| Lowest free internal memory | 158,900 bytes |
| Lowest free stack | 2,836 of 8,192 bytes |
| OpenWeatherMap air quality | Answers |
| OpenWeatherMap One Call 3.0 | 401, the subscription is missing |

The first version restarted in the display test: `result = {}` on a structure of 7.4 KB needs a copy
on the stack, which has 8 KB. Corrected, and the simulator build now refuses functions of these
files with more than 4 KB of local data.

The two air quality services gave very different values for the same hour and place, for example
PM2.5 33.4 and 8.6 ug/m3. They are models with different resolution, not measurements: neither
can be declared right without a local sensor.

**Without a display the firmware does not block**, but each wait on the BUSY pin can last
10 seconds, the limit of the driver: about 30 seconds in the simulator for each screen.

## Hardware diagnostics

`diagnostics/` is an independent PlatformIO project that tests the board and the
peripherals from a serial menu. It reads pins and credentials from `platformio/`.
See [its README](../diagnostics/README.md).

## Continuous integration

GitHub Actions compiles the three firmware environments and the diagnostics on every
push. [Run 51421085352](https://github.com/markhawks/ClimaInk/actions/runs/51421085352)
at commit `54dde31a`:

| System | Firmware | Diagnostics |
|---|---|---|
| Ubuntu | Success | Success |
| Windows | Success | Success |
| macOS | Success | Success |

RAM and flash usage matches the local builds. CI uses Python 3.13: version 3.9 is not
available on the current Ubuntu runner, and the first run failed for this reason.

A second job, on Ubuntu only, runs the display simulator tests with memory checks and saves
the images as the `simulator-images` artifact. It passed on GitHub at commit
`df94b26d`.

At `df94b26d` Ubuntu and Windows passed too. macOS has no result: GitHub cancelled the job twice
after 15 minutes in the queue, without starting it.

CI does not test the hardware.

## Display simulator

`simulator/` draws the screens on Linux without the board and compares them with approved
images. Run `make -C simulator test` after every change to the renderer. See
[its README](../simulator/README.md).

`make -C simulator live` opens the [Live Display Simulator](LIVE_SIMULATOR.md), also
available as a Visual Studio Code task in `.vscode/tasks.json`. It needs SDL 3.4 and is not
built in CI, which runs the tests without a window.

## End of session

Run `scripts/end-session.sh` to save and verify a backup, see [BACKUP.md](BACKUP.md).

## Before a commit

1. Compile all three environments and the diagnostics project.
2. Run `make -C simulator test`, and `test-live` if the window has changed.
3. Check that `git status` does not list `secrets.h`.
4. Update [CHANGELOG.md](CHANGELOG.md).
