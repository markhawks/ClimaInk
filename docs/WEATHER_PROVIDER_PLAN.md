# Implementation plan: weather providers

**Approved on 2026-12-24, with Open-Meteo first.** Decisions in
[ARCHITECTURE.md](ARCHITECTURE.md#decided-weather-providers), measurements in
[WEATHER_PROVIDERS.md](research/WEATHER_PROVIDERS.md).

The OpenWeatherMap test on the board (step 0) is **not a prerequisite** any more: One Call 3.0 needs a
separate subscription. Steps 1, 3, 4 and 5 come first, on the headless program. Step 0 and the
comparison of step 8 follow when both services answer.

## Steps

Each step leaves a working firmware and can be a separate commit. "Images unchanged" means the
approved images of the simulator, pixel by pixel.

| # | Step | Finished when |
|---|---|---|
| 0 | Complete the headless test with OpenWeatherMap | Real data, memory and error results documented |
| 1 | Neutral model, with a conversion from the current OpenWeatherMap structures | Tests of the conversion, missing fields become `NAN`. Images unchanged |
| 2 | ClimaInk Dashboard from the neutral model | ClimaInk images unchanged, except cases with missing fields, to be approved |
| 3 | Common HTTPS download, used first by OpenWeatherMap | Headless test repeated, same results as step 0 |
| 4 | Open-Meteo parser, from recorded files only | PC tests below passed. No network and no board |
| 5 | Open-Meteo forecast and air quality on the board, headless | Acceptance values below. Default still OpenWeatherMap |
| 6 | Warning area with alerts not available, and attribution | New images approved |
| 7 | Separate settings in NVS, without the web server | Defaults, invalid values and change of provider tested |
| 8 | Comparison of the two providers for 7 days, then Open-Meteo as the default | Approval of the project owner |
| 9 | ERA5 history, with M4 | One year at a time, saved, without mixed data sets |

**Progress on 2026-12-24:** steps 1, 4 and 6 done. Step 2 is done with a conversion: the Dashboard
receives neutral data converted to the original structures, so its drawing did not change. Step 3 is
done for Open-Meteo, while OpenWeatherMap keeps its original download functions. Step 5 is in
progress: results in [DEVELOPMENT.md](DEVELOPMENT.md#results-on-2026-12-24). Steps 7 to 9 are to be done.

Classic stays on the original structures, filled by a conversion from the neutral model. In this way
`renderer.cpp` stays close to upstream. Before step 5 it must also show `--` for wind, UV index,
visibility and air quality when they are missing.

## HTTPS

| Point | Choice |
|---|---|
| Certificates | ISRG Root X1 and X2 for Open-Meteo, the current root for OpenWeatherMap. Verification is never disabled |
| TLS version | 1.2, the maximum of the installed library. Accepted by the three Open-Meteo servers from the PC |
| Clock | Certificates need the correct date: no download before NTP |
| Time limits | 10 s for connection and for reading, as today, plus a total limit for the operation |
| Connections | **One at a time**, closed before the next. Each one needs large buffers in internal RAM |
| Alternative | The certificate bundle exists in the library, but it is larger and must be embedded. Only if the roots change often |

To verify on the board: memory during the connection, and the negative test with a wrong authority,
already in the headless program.

## Chunked transfer

Open-Meteo sends the answer in chunks. `getStream()` gives them to the parser with their sizes, so the
parser reads `144`, **reports success and finds no data**. It was reproduced on the PC.

1. Use `http.useHTTP10(true)`: with HTTP/1.0 the server sends the plain answer and closes the connection.
   Verified from the PC.
2. Without a declared length, an interrupted answer is detected by the parser (`IncompleteInput`) and by
   the check of the essential fields. Both are necessary.
3. The simulator tests both cases: a chunked file must be refused, never accepted as empty.

If a server refuses HTTP/1.0 in the future, the alternative is a small stream that removes the chunk
sizes. Do not write it now.

## JSON parsing

- The parser receives a generic stream and knows nothing about the network, so it runs on the PC.
- Open-Meteo sends one list for each variable. Read the position of each hour from `time`, and use only
  positions that exist in every list. A shorter list gives `NAN`.
- `null`, absent field and wrong type become `NAN`.
- Request `timeformat=unixtime` and `wind_speed_unit=ms`. Check the units declared in the answer once: a
  different unit is an error, not a value.
- Conversions: precipitation probability is already in %, snowfall is in cm and not in mm of water. Use
  `precipitation` for totals.
- Essential fields: current time and temperature, at least 24 hours, 5 days with minimum and maximum.
  Without them the answer is `Incomplete` and the old data stays.
- An answer with `"error": true` is read separately, and its `reason` goes only to the log.
- Unknown WMO codes become `Unknown`, with the N/A icon.
- An ArduinoJson filter is not needed if only the necessary variables are requested.

## Memory

| Item | Value |
|---|---|
| Neutral forecast | 3.6 KB, fixed. Two copies during the download: current and new |
| Parser, forecast | 14 KB on the PC. To be measured on the board |
| Parser, one year of history | 25 KB on the PC |
| JSON blocks over 4 KB | Go to PSRAM with the current settings |
| TLS buffers | Internal RAM, up to 16 KB for each direction. Usually the largest use |

Rules:

- Parse into the **new copy**, check it, then replace the current one. An error never leaves half-updated
  data.
- No `String` in the model, no allocation that lasts between updates.
- Do not start a download if the largest free internal block is under a limit, to be decided from the
  measurements of step 0 (*proposal*).
- The history is read one year at a time and reduced to daily values before saving.

## Error handling

Numbers of attempts and waiting times are *proposals*.

| Case | Status | Action |
|---|---|---|
| No Wi-Fi, connection or time limit | `NoNetwork`, `Timeout` | Up to 3 attempts, waiting 2, 10 and 30 s |
| 401, 403 | `Unauthorized` | No repetition. Clear message: key or subscription |
| 429 | `LimitReached` | No repetition before the next hour |
| 500 to 599 | `ServerError` | As a network error |
| 400 | `BadRequest` | No repetition: it is an error of the program |
| Truncated or incomplete answer | `Incomplete` | One repetition |

- In every case: **old data with its age, no change of provider**, error visible in the web interface.
- Forecast and air quality are independent: an error in one does not stop the other. Today an air quality
  error hides everything.
- The automatic updates restart at a random moment of the interval, so that many devices do not call the
  service at the same second (*proposal*).
- Minimum interval 15 minutes, and a daily counter of the requests as in the headless test. Open-Meteo
  declares the cost of each request in `X-RateLimit-Cost`: write it in the log.
- The log never contains the key or the coordinates.

## Tests

**On the PC, with recorded answers for public coordinates:**

1. Complete forecast, air quality and history.
2. `null` in every variable, absent variable, lists of different lengths, wrong type.
3. Chunked, truncated and empty answer, HTML page instead of JSON, `error: true`.
4. All the WMO codes, by day and by night.
5. Change to and from daylight saving time, midnight, days without sunrise.
6. Negative temperatures, no precipitation, snow.
7. After each error the previous data is identical.

**On the board, headless (step 5):**

| Measure | To accept the step |
|---|---|
| Consecutive cycles | 12 without failures caused by the program |
| Internal memory after each cycle | Stable, no continuous decrease |
| Heap integrity | Always ok |
| Restarts | None |
| Wrong certificate, no Wi-Fi, missing network | Refused, previous data kept |
| Comparison with OpenWeatherMap at the same time | Differences documented, no wrong units |

## Before a public release

- [ ] Ask Open-Meteo about free devices distributed to others, assembled devices sold, and attribution on
      an e-paper display.
- [ ] Read the MeteoAlarm terms, if it is used.
- [ ] Check the terms of OpenWeatherMap.
- [ ] Attributions in the README, web interface and display.
- [ ] Declaration of non-commercial use in the configuration.
