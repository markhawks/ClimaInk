# Architecture

## Current runtime (M1)

ClimaInk M1 keeps the upstream design. Every wake-up is a full reboot:

```text
reset or timer wake-up
  -> LED off -> battery check (disabled on ClimaInk) -> Wi-Fi -> NTP
  -> OpenWeatherMap requests -> Wi-Fi off -> BME280 -> draw -> deep sleep
```

`loop()` is never reached. If Wi-Fi, NTP or an API request fails, an error screen
is drawn and the board sleeps, so the BME280 is not read in that cycle. RAM and
PSRAM contents are lost during deep sleep.

With the default settings the display updates every 30 minutes and pauses from
00:00 to 06:00 (`SLEEP_DURATION`, `BED_TIME`, `WAKE_TIME` in `config.cpp`).

## Source layout

| File | Responsibility |
|---|---|
| `src/main.cpp` | Program flow and deep sleep |
| `src/config.cpp`, `include/config.h` | Pins, options, locale, units |
| `src/client_utils.cpp` | Wi-Fi, NTP, HTTPS requests |
| `src/api_response.cpp` | JSON parsing |
| `src/renderer.cpp` | Display setup and drawing |
| `src/display_utils.cpp` | Battery, LED, icons, text helpers |

## Design decisions

### Board profile macro

The `freenove_esp32s3_n16r8` environment defines `BOARD_CLIMAINK_S3`. ClimaInk
defaults are selected by that macro, so the upstream environments keep their
behavior and upstream changes remain easy to merge.

### RGB LED

On this board `LED_BUILTIN` is a virtual pin number (97) representing the
addressable LED on GPIO48. The Arduino API translates it, the ESP-IDF function
`gpio_hold_en()` does not, and reads past the end of an internal table. In a
trial build the value found there matched GPIO 27, 28, 33 and 36, which belong to
the flash and PSRAM bus. The hold calls are therefore skipped when `RGB_BUILTIN`
is defined.

### Battery monitoring

The board has no battery divider. A floating ADC pin can read as a critically low
battery, which makes the firmware sleep without a wake-up timer.
`BATTERY_MONITORING` is 0 for this board.

### Credentials

`config.cpp` includes `include/secrets.h` when present and otherwise uses public
placeholders. The project compiles in CI without private data.

## Open question: display refresh and the clock

A clock updated every minute is not possible with the M1 runtime and needs a
decision before M2.

Known facts:

- A full refresh flashes the whole panel. The GxEPD2 driver declares about 1.2 s,
  the Waveshare manual about 4 s.
- A partial refresh is declared at about 0.45 s by GxEPD2 and 0.4 s by Waveshare.
- Waveshare recommends at least 180 s between refreshes, with an exception for
  panels that support local partial refresh, and a full refresh at least every
  24 hours.
- Waveshare warns that using partial refresh continuously, without periodic full
  refreshes, can degrade the display irreversibly.
- A clock updated every minute means 1440 updates per day.

To verify on hardware:

1. The delivered panel supports partial refresh with `GxEPD2_750_GDEY075T7`.
2. Actual refresh times and ghosting after 5, 10, 30 and 60 partial updates.
3. How many partial updates are acceptable between full refreshes.
4. Partial refresh after `hibernate()`: the controller loses its image memory and
   the driver performs a full refresh first. A per-minute clock probably needs
   the ESP32 to stay awake, which is acceptable on USB power.
5. Written guidance from Waveshare on 1440 partial updates per day.

If the results are poor, the alternatives are updating the time every 5 or 10
minutes, or showing only the time of the last update.
