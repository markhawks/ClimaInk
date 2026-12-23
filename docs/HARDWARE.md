# Hardware

> **Status: provisional.** Nothing in this document has been tested on the real
> hardware yet. Check the wiring against the delivered components before
> connecting power.

## Indoor station

| Component | Notes |
|---|---|
| Freenove ESP32-S3-WROOM-1 N16R8 | 16 MB quad flash, 8 MB octal PSRAM |
| Waveshare 7.5" e-paper V2 | 800x480, black and white |
| Waveshare e-Paper Driver HAT | Revision to be verified on delivery |
| BME280 | I2C, 3.3 V supply |

The camera connector must stay unused: several pins below are shared with it.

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

| # | Test | Connected | Pass criteria |
|---|---|---|---|
| 1 | Identification with `esptool flash_id` | Board only | ESP32-S3, 16 MB flash, 8 MB PSRAM |
| 2 | Diagnostic: serial, memory, LED | Board only | Readable log, PSRAM about 8 MB, RGB LED off, no resets for 10 minutes |
| 3 | Diagnostic: Wi-Fi and NTP | Board only | IP address, correct local time |
| 4 | Diagnostic: I2C scan and BME280 | + BME280 | Address found, chip ID `0x60`, plausible values |
| 5 | Diagnostic: display full refresh | + display | Correct pattern, no `Busy Timeout!` |
| 6 | ClimaInk firmware, full cycle | All | Dashboard drawn, sleep, automatic wake-up |
| 7 | Partial refresh evaluation | All | See [ARCHITECTURE.md](ARCHITECTURE.md) |

Tests 2 to 5 and 7 need a small diagnostic program that does not exist yet.

## References

- [Freenove pinout](https://github.com/Freenove/Freenove_ESP32_S3_WROOM_Board/blob/main/ESP32S3_Pinout.png)
- [ESP32-S3 GPIO reference](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/gpio.html)
- [Waveshare 7.5" manual](https://www.waveshare.com/wiki/7.5inch_e-Paper_HAT_Manual)
- [Waveshare Driver HAT](https://www.waveshare.com/wiki/E-Paper_Driver_HAT)
