# Development

## Requirements

Visual Studio Code with the PlatformIO extension. If `pio` is not in the `PATH`,
use `~/.platformio/penv/bin/pio`. Run the commands below from `platformio/`.

## Private configuration

```sh
cp include/secrets.h.example include/secrets.h
```

Fill in Wi-Fi, OpenWeatherMap key and location. Then check that Git ignores it:

```sh
git check-ignore -v include/secrets.h
```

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

Use the USB-C port labeled "UART". On Linux the user must be in the `dialout`
group.

```sh
pio run -e freenove_esp32s3_n16r8 -t upload
pio device monitor -b 115200
```

## Before a commit

1. Compile all three environments.
2. Check that `git status` does not list `secrets.h`.
3. Update [CHANGELOG.md](CHANGELOG.md).
