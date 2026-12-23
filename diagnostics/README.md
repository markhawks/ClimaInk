# ClimaInk Hardware Diagnostics

An interactive tool that tests the ClimaInk indoor station from a serial terminal.
Use it to check a new board, a new wiring or a suspected hardware fault.

It is an independent PlatformIO project, but it compiles the firmware
configuration (`../platformio/src/config.cpp`). Pins, credentials, time zone and
NTP servers are therefore always those of the firmware.

> **Status:** run on a bare Freenove ESP32-S3 N16R8. The tests that need the BME280
> or the display have not been validated on real peripherals yet. The detailed
> chip revision and Wi-Fi error messages were added later and are only compiled.

## Usage

For the Wi-Fi and NTP tests, first create `platformio/include/secrets.h` as
described in [DEVELOPMENT.md](../docs/DEVELOPMENT.md). **ESP32-S3 supports 2.4 GHz Wi-Fi networks only.** It cannot see or join a 5 GHz network.
Then, from `diagnostics/`:

```sh
pio run                      # compile
pio run -t upload            # upload, USB-C port labeled "UART"
pio device monitor -b 115200
```

**Uploading replaces the ClimaInk firmware on the board.** To go back, upload the
firmware again from `platformio/`.

Type an option and press Enter. If the menu is not visible, press Enter.

| Option | Test | In automatic run |
|---|---|---|
| 1 | CPU model, frequency, last reset reason | Yes |
| 2 | Flash size and partition table | Yes |
| 3 | PSRAM initialization, size, allocation and memory test | Yes |
| 4 | Free and minimum heap (live when started from the menu) | Yes |
| 5 | RGB LED | Yes |
| 6 | Wi-Fi scan | Yes |
| 7 | Wi-Fi connection | Yes |
| 8 | NTP synchronization | Yes |
| 9 | I2C bus scan | Yes |
| 10 | BME280 identification and reading | Yes |
| 11 | E-paper full refresh | Yes |
| 12 | E-paper partial refresh | No, needs confirmation |
| a | Run all non-destructive tests | |
| r | Restart the board | |

## Results

| Result | Meaning |
|---|---|
| PASS | Verified by the program, or confirmed by you |
| CHECK | Completed, but you must verify the outcome yourself |
| SKIP | Peripheral or configuration missing, or test cancelled |
| FAIL | A problem was found, the reason is printed above |

The automatic run never asks questions, so the LED and the display report CHECK.
Start those tests from the menu to record a PASS.

## Wiring

Provisional, see [HARDWARE.md](../docs/HARDWARE.md) for notes and HAT switches.
Connect peripherals with the board unpowered. Do not use the camera connector.

| Peripheral pin | ESP32-S3 |
|---|---|
| HAT VCC, and PWR on rev 2.3 | 3.3 V |
| HAT GND | GND |
| HAT DIN | GPIO 11 |
| HAT CLK | GPIO 12 |
| HAT CS | GPIO 10 |
| HAT DC | GPIO 14 |
| HAT RST | GPIO 9 |
| HAT BUSY | GPIO 18 |
| BME280 VCC | 3.3 V |
| BME280 GND | GND |
| BME280 SDA | GPIO 5 |
| BME280 SCL | GPIO 6 |

## Expected results

| Test | Bare board | Everything connected |
|---|---|---|
| CPU | PASS: ESP32-S3, 2 cores, 240 MHz | Same |
| Flash | PASS: 16 MB, partitions end at 0x1000000 | Same |
| PSRAM | PASS: about 8 MB, 0 wrong words | Same |
| Heap | PASS: integrity ok, stable values | Same |
| RGB LED | Red, green, blue, off | Same |
| Wi-Fi scan | PASS: your network is listed | Same |
| Wi-Fi connection | PASS, or SKIP without `secrets.h` | Same |
| NTP | PASS with correct local time, or SKIP | Same |
| I2C scan | SKIP: 0 devices | PASS: 0x76 |
| BME280 | SKIP: no sensor | PASS: chip ID 0x60, plausible values |
| Full refresh | SKIP: BUSY floating | Sharp pattern with a complete frame |
| Partial refresh | SKIP | Counter from 12:00 to 12:05 without flashing |

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Wi-Fi: `NO_AP_FOUND` | 5 GHz network (not supported), wrong name, or out of range |
| Wi-Fi: `AUTH_FAIL`, handshake timeout | Wrong password, or weak signal |
| Last reset: BROWNOUT | Weak USB cable or power supply |
| Flash not 16 MB, or PSRAM not initialized | The module is not an N16R8 |
| SDA or SCL stuck low | Short circuit, swapped wires, unpowered sensor |
| Chip ID 0x58 | The module is a BMP280, without humidity |
| Sensor at 0x77 | SDO is high: change the wiring or `BME_ADDRESS` |
| Display not detected although connected | Ribbon cable, power, RST or BUSY wire |
| BUSY timeout | Wrong wiring or panel version |
| Low contrast | HAT Display Config switch |

Display detection resets the panel and checks whether BUSY is actively driven. It
has not been validated on a real HAT yet. If it is wrong, start test 11 from the
menu and type `FORCE`.

## Safety

- **Flash:** the tests contain no flash write or erase. Wi-Fi credentials are kept
  in RAM. The Arduino core itself may still write small amounts to the `nvs`
  partition: it initializes it at boot, formats it if it is unusable, and stores
  radio calibration data.
- **Full refresh:** Waveshare recommends at least 180 s between refreshes. The tool
  enforces it in the automatic run and asks from the menu. The timer restarts from
  zero when the board is reset.
- **Partial refresh:** repeated partial refreshes without full refreshes can
  damage the panel permanently. The test never runs automatically, asks you to
  confirm that you checked the panel specifications, and requires typing
  `PARTIAL`. It performs 5 partial updates between two full refreshes.
- **Privacy:** the log shows nearby network names, your SSID and the local IP
  address. The password is never printed. Review logs before sharing them.
