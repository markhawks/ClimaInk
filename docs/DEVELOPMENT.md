# Development

## Requirements

Visual Studio Code with the PlatformIO extension. If `pio` is not in the `PATH`,
use `~/.platformio/penv/bin/pio`. Run the commands below from `platformio/`.

Verified setup: Fedora Linux 44, PlatformIO Core 6.2.0, esptool 4.11.0.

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

The default environment is still the upstream one, so always pass `-e`:

```sh
pio run -e freenove_esp32s3_n16r8
```

## Upload and serial monitor

Use the USB-C port labeled "UART". On Fedora the kernel driver `cdc_acm` handles it
without extra software and creates `/dev/ttyACM0`. The number can change if other
serial devices are connected: check it with `pio device list`. The user must be in
the `dialout` group.

Serial communication at 115200 baud and automatic reset through RTS are verified,
so pressing the buttons on the board should not be necessary. If an upload does
not start, hold BOOT, press and release RST, then release BOOT.

Uploading replaces the firmware on the board.

```sh
pio run -e freenove_esp32s3_n16r8 -t upload
pio device monitor -b 115200
```

## Hardware diagnostics

`diagnostics/` is an independent PlatformIO project that tests the board and the
peripherals from a serial menu. It reads pins and credentials from `platformio/`.
See [its README](../diagnostics/README.md).

## End of session

Run `scripts/end-session.sh` to save and verify a backup, see [BACKUP.md](BACKUP.md).

## Before a commit

1. Compile all three environments and the diagnostics project.
2. Check that `git status` does not list `secrets.h`.
3. Update [CHANGELOG.md](CHANGELOG.md).
