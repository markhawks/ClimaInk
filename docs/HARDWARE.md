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
| RGB LED | PASS: red, green, blue, off. Confirmed visually on 2026-12-24 |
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

## GPIO assignments

Central table for the indoor station. Update it before using a new pin. **No assignment
has been tested with real peripherals yet.**

RTC pins (0 to 21) can wake the board from deep sleep.

| GPIO | Function | Direction | RTC | Status |
|---|---|---|---|---|
| 1 | Battery voltage | Analog input | Yes | Reserved, M2 |
| 4 | USB power present | Input, through a divider | Yes | Provisionally reserved, M2 |
| 5 | I2C SDA: BME280, battery gauge | Bidirectional | Yes | In the firmware |
| 6 | I2C SCL: BME280, battery gauge | Output | Yes | In the firmware |
| 7 | BME280 power | Output | Yes | In the firmware, not connected |
| 8 | HC-SR501 PIR output | Input, pull-down | Yes | **Approved**, subject to hardware test |
| 9 | Display RST | Output | Yes | In the firmware |
| 10 | Display CS | Output | Yes | In the firmware |
| 11 | Display DIN (MOSI) | Output | Yes | In the firmware |
| 12 | Display CLK (SCK) | Output | Yes | In the firmware |
| 13 | Display MISO | Input | Yes | In the firmware, not connected |
| 14 | Display DC | Output | Yes | In the firmware |
| 15 | HC-SR04 TRIG (gesture) | Output | Yes | Reserved, M3 |
| 16 | HC-SR04 ECHO (gesture) | Input, **from 5 V to 3.3 V** | Yes | Reserved, M3 |
| 17 | Display PWR | Output | Yes | In the firmware, not connected |
| 18 | Display BUSY | Input | Yes | In the firmware |
| 21 | Button, to GND | Input, pull-up | Yes | **Approved**, subject to hardware test |
| 42 | Charge complete | Input, pull-up | No | Provisionally reserved, M2 |
| 47 | Charging | Input, pull-up | No | Provisionally reserved, M2 |
| 48 | On-board RGB LED | Output | No | Tested |

Still free: 2 (shared with an on-board LED) and 41. Pins 7, 13 and 17 can be recovered if
their signals stay unconnected.

No pin is assigned twice. The I2C bus is shared by design: the BME280 uses address `0x76`
or `0x77`.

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

### Button pin

Approved, subject to the hardware test: **GPIO21**, with the button between the pin and GND.

It must be an RTC pin, 0 to 21 on ESP32-S3, because only those can wake the board from
deep sleep.

| GPIO | Wakes from deep sleep | Evaluation |
|---|---|---|
| **21** | Yes | Free on the header, no other function in the Freenove pinout |
| 4 | Yes | Alternative, now reserved for USB detection |
| 8 | Yes | Assigned to the PIR sensor |
| 2 | Yes | Connected to an on-board LED |
| 0 | Yes | BOOT button, strapping pin: held during a reset it starts download mode |
| 41, 42, 47 | No | Free, but cannot wake the board |

- The internal pull-up is enough on the bench. Add an external 10 kOhm pull-up to
  3.3 V for the final version: the internal one works in deep sleep only if the RTC
  peripherals stay powered.
- Contact bounce is handled in software. A 100 nF capacitor is optional.
- Never connect the button to 5 V.

GPIO21 has not been tested on the board yet.

## HC-SR501 motion sensor

**Evaluated from documentation only, not connected or measured.** Values from the
[HC-SR501 datasheet](https://courses.ece.cornell.edu/ece5990/ECE5725_Spring2020_Projects/May_15_Demo/Smart%20Lock/W_pp445_yl656/datasheet/31227sc.pdf)
and the [ESP32-S3 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf).

| Item | HC-SR501 | ESP32-S3 | Compatible |
|---|---|---|---|
| Supply | 4.5 to 20 V | 5 V pin of the board | Yes, on USB |
| Output high | 3.3 V | Needs at least 2.48 V, at most 3.6 V | Yes, no level conversion |
| Output low | 0 V | At most 0.83 V | Yes |
| Current when idle | Less than 50 uA | - | Negligible |

The datasheet also lists "65 mA" consumption, which contradicts the 50 uA value and is
probably a mistake: measure it.

| HC-SR501 pin | Connect to |
|---|---|
| VCC | 5 V |
| OUT | GPIO8 |
| GND | GND |

Read the pin names on the module: the order can differ between producers.

**Before connecting OUT to the board**, power the module alone and measure OUT with a
multimeter while moving in front of it. It must never exceed 3.3 V: ESP32-S3 inputs do
not tolerate 5 V and clones may differ.

Settings:

- Jumper on **H**, repeatable trigger: the output stays high while there is motion.
- Delay potentiometer at the minimum. The 5-minute timeout is handled in software.
- Sensitivity from about 3 to 7 m, to be adjusted in the room.

Practical notes:

- After power-on it needs about one minute and can give 0 to 3 false signals.
- Keep it away from heat sources, air currents and direct sunlight.
- Some users report false signals near ESP boards, caused by
  [radio or power supply noise](https://community.home-assistant.io/t/hc-sr501-no-good-for-esphome-change-the-docs/168483).
  These are personal reports, not measurements. Place it away from the antenna, keep
  the power wires short and, if needed, add a capacitor near the module.
- With battery power, 5 V must be generated by the power circuit. The AM312 is a similar
  sensor that works at 3.3 V, to be considered if the HC-SR501 is unsuitable.

### PIR pin

Approved, subject to the hardware test: **GPIO8**, with the internal pull-down so that a disconnected sensor reads as
"no motion".

| GPIO | Wakes from deep sleep | Evaluation |
|---|---|---|
| **8** | Yes | Free: only shared with a data line of the unused camera |
| 4 | Yes | Camera I2C line, now reserved for USB detection |
| 2 | Yes | Connected to an on-board LED |
| 47, 41, 42 | No | Free, but cannot wake the board |

GPIO8 has not been tested on the board yet.

## Power and battery (future)

Preparation only: no component has been chosen or bought.

| Information | How | Pin |
|---|---|---|
| USB power present | 5 V from the USB side, through a resistor divider | 4 |
| Battery percentage | Fuel gauge on I2C, for example a MAX17048 | 5, 6 |
| Battery voltage, simpler alternative | Resistor divider, percentage only estimated | 1 |
| Battery present | Fuel gauge answering on I2C, or a plausible voltage | 5, 6 or 1 |
| Charging, charge complete | Status outputs of the charger | 47, 42 |

Recommended: **charger with power path and status outputs, plus an I2C fuel gauge.** A
lithium battery keeps an almost constant voltage for most of its charge, so a 20%
threshold based only on voltage would be inaccurate.

Rules for the design:

- No battery, charger or USB signal may exceed 3.3 V on a GPIO.
- Measure USB power before the point where USB and battery join. The 5 V pin of the board
  may also be powered by the battery converter, and would always read as "USB present".
- GPIO1 belongs to ADC1, which works with Wi-Fi active.
- With a charger connected, the voltage alone does not prove that a battery is present.
- Status outputs are often open-drain: they need a pull-up to 3.3 V, never to 5 V.
- The HC-SR501 and HC-SR04 need 5 V also on battery.
- Use a protected cell and never connect it directly to the board.

GPIO4 is a camera I2C line: check for an on-board pull-up before using it.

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
| 2 | Diagnostic: serial, memory, LED | Board only | Readable log, PSRAM about 8 MB with 0 wrong words, RGB LED sequence, no resets for 10 minutes | Passed |
| 3 | Diagnostic: Wi-Fi and NTP | Board only | IP address, correct local time | Passed |
| 4 | Diagnostic: I2C scan and BME280 | + BME280 | Address found, chip ID `0x60`, plausible values | To do |
| 5 | Diagnostic: display full refresh | + display | Correct pattern, no `Busy Timeout!` | To do |
| 6 | ClimaInk firmware, full cycle | All | Dashboard drawn, sleep, automatic wake-up | To do |
| 7 | Partial refresh evaluation | All | See [EPAPER.md](research/EPAPER.md) | To do |

Tests 2 to 5 and 7 use [ClimaInk Hardware Diagnostics](../diagnostics/README.md).
In test 7 the tool performs only 5 partial updates. Longer series need a separate
decision, after checking the panel specifications.

## References

- [Freenove pinout](https://github.com/Freenove/Freenove_ESP32_S3_WROOM_Board/blob/main/ESP32S3_Pinout.png)
- [ESP32-S3 GPIO reference](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/gpio.html)
- [Waveshare 7.5" manual](https://www.waveshare.com/wiki/7.5inch_e-Paper_HAT_Manual)
- [Waveshare Driver HAT](https://www.waveshare.com/wiki/E-Paper_Driver_HAT)
