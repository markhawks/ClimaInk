# Hardware

> **Status: partially verified.** The board, its memory and Wi-Fi have been tested.
> The GPIO map, the display and the BME280 are still untested. Check the wiring
> against the delivered components before connecting power.

## Indoor station

| Component | Notes |
|---|---|
| Freenove ESP32-S3-WROOM-1 N16R8 | 16 MB quad flash, 8 MB octal PSRAM |
| Waveshare 7.5" e-paper V2 | 800x480, black and white |
| Waveshare e-Paper Driver HAT | Revision to be verified on delivery |
| BME280 | I2C, 3.3 V supply |

The camera connector must stay unused: several pins below are shared with it.

## Verified board data

Test 1, performed by the project owner on 2026-12-23 with esptool 4.11.0. The
board firmware was not overwritten.

| Item | Result |
|---|---|
| Chip | ESP32-S3 (QFN56), revision v0.2 |
| Embedded PSRAM | 8 MB (AP_3v3) |
| Flash size | 16 MB |
| Flash type (eFuse) | Quad SPI, 4 data lines |
| Flash voltage | 3.3 V |
| Crystal | 40 MHz |
| Serial at 115200 baud | Working |
| Automatic reset through RTS | Working |

These values match the `freenove_esp32s3_n16r8` environment: 16 MB, quad flash.

Results of ClimaInk Hardware Diagnostics on the bare board, 2026-12-23:

| Item | Result |
|---|---|
| CPU | PASS: 2 cores, 240 MHz |
| Flash and partitions | PASS: 16 MB, table ends at 0x1000000 |
| PSRAM | PASS: 8,257,524 bytes written and read back with two patterns, 0 errors |
| Heap | PASS: integrity ok |
| RGB LED | Waiting for visual confirmation |
| Wi-Fi scan and connection | PASS: 2.4 GHz network, connected in 3 to 5 s |
| NTP | PASS: synchronized in about 3 s, correct local time |
| I2C, BME280, display | SKIP: not connected, absence handled correctly |

### Stability test

10 minutes on the bare board, 2026-12-23, alternating heap monitoring and Wi-Fi
connections with the diagnostics firmware:

| Item | Result |
|---|---|
| Uptime, measured by the PC | 1 s at start, 619 s at end |
| Restarts, exceptions, watchdog events | None, last reset reason still "power on" |
| Free internal heap, first and last sample | 268,784 and 268,816 bytes |
| Lowest free internal heap | 245,824 bytes |
| Heap integrity | ok in 6 checks, 548 samples |
| Wi-Fi | 7 connections out of 7, 3.0 to 4.7 s, RSSI -42 to -58 dBm |

No memory leak was observed. Wi-Fi was reconnected at each cycle: a connection
kept open for a long time has not been tested.

## Wi-Fi

**ESP32-S3 supports 2.4 GHz Wi-Fi networks only.** It cannot see or join a 5 GHz
network, including the 5 GHz name of a dual-band router (often ending in
"5G"). Use the 2.4 GHz name, or a single name shared by both bands. This applies to
the indoor and the outdoor station.

## GPIO map (provisional)

| Signal | GPIO | Notes |
|---|---|---|
| EPD CS | 10 | Native FSPI pin |
| EPD DIN (MOSI) | 11 | Native FSPI pin |
| EPD CLK (SCK) | 12 | Native FSPI pin |
| EPD MISO | 13 | Reserved, not connected |
| EPD DC | 14 | |
| EPD RST | 9 | |
| EPD BUSY | 18 | Input |
| EPD PWR | 17 | Not connected in M1 |
| BME280 SDA | 5 | |
| BME280 SCL | 6 | |
| BME280 power | 7 | Not connected in M1 |
| HC-SR04 TRIG | 15 | Reserved for M3 |
| HC-SR04 ECHO | 16 | Reserved for M3, needs 5 V to 3.3 V conversion |
| Battery ADC | 1 | Reserved (ADC1) |

GPIOs to avoid:

| GPIO | Reason |
|---|---|
| 0, 3, 45, 46 | Strapping pins, sampled at reset |
| 19, 20 | Native USB |
| 22 to 25 | Do not exist on ESP32-S3 |
| 26 to 37 | Flash and octal PSRAM |
| 38 to 40 | On-board SD card |
| 43, 44 | UART0, serial console |
| 48 | On-board RGB LED |

## E-paper wiring

| HAT pin | Connect to |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| DIN, CLK, CS, DC, RST, BUSY | See the GPIO map |
| PWR (rev 2.3 only) | 3.3 V |

HAT switches, from the upstream README:

- Display Config: position B
- Interface Config: position 0

Upstream considers the Waveshare HAT deprecated because of low contrast reported
with rev 2.3, and recommends the DESPI-C02 adapter. To switch adapter, change the
driver selection in the `BOARD_CLIMAINK_S3` branch of `include/config.h`.

Check on delivery:

- [ ] HAT revision printed on the board
- [ ] Panel label and version. Waveshare separates V2 panels sold before
      September 2023. If yours is older, `GxEPD2_750_T7` is the driver to try.
- [ ] Switch positions

## BME280 wiring

Connect VCC to 3.3 V, GND, SDA and SCL. The address is `0x76` with SDO to GND and
`0x77` with SDO to VCC. BMP280 modules are often sold as BME280 but do not measure
humidity: the chip ID is `0x60` for BME280 and `0x58` for BMP280.

## Flash layout

`default_16MB.csv` from the Arduino core:

| Partition | Offset | Size |
|---|---|---|
| nvs | 0x009000 | 20 KB |
| otadata | 0x00E000 | 8 KB |
| app0 | 0x010000 | 6.25 MB |
| app1 | 0x650000 | 6.25 MB |
| spiffs | 0xC90000 | 3.375 MB |
| coredump | 0xFF0000 | 64 KB |

The table ends exactly at 16 MB. The maximum firmware size is one app slot,
6,553,600 bytes, not the whole flash.

## Test plan

Each step requires the previous one to pass. Every upload needs the project
owner's authorization. Connect peripherals with the board unpowered.

| # | Test | Connected | Pass criteria | Status |
|---|---|---|---|---|
| 1 | Identification with `esptool flash_id` | Board only | ESP32-S3, 16 MB flash, 8 MB PSRAM | Passed |
| 2 | Diagnostic: serial, memory, LED | Board only | Readable log, PSRAM about 8 MB with 0 wrong words, RGB LED sequence, no resets for 10 minutes | Passed, except the RGB LED: waiting for visual confirmation |
| 3 | Diagnostic: Wi-Fi and NTP | Board only | IP address, correct local time | Passed |
| 4 | Diagnostic: I2C scan and BME280 | + BME280 | Address found, chip ID `0x60`, plausible values | To do |
| 5 | Diagnostic: display full refresh | + display | Correct pattern, no `Busy Timeout!` | To do |
| 6 | ClimaInk firmware, full cycle | All | Dashboard drawn, sleep, automatic wake-up | To do |
| 7 | Partial refresh evaluation | All | See [ARCHITECTURE.md](ARCHITECTURE.md) | To do |

Tests 2 to 5 and 7 use [ClimaInk Hardware Diagnostics](../diagnostics/README.md).
In test 7 the tool performs only 5 partial updates. Longer series need a separate
decision, after checking the panel specifications.

## References

- [Freenove pinout](https://github.com/Freenove/Freenove_ESP32_S3_WROOM_Board/blob/main/ESP32S3_Pinout.png)
- [ESP32-S3 GPIO reference](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/gpio.html)
- [Waveshare 7.5" manual](https://www.waveshare.com/wiki/7.5inch_e-Paper_HAT_Manual)
- [Waveshare Driver HAT](https://www.waveshare.com/wiki/E-Paper_Driver_HAT)
