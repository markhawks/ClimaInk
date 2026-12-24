# E-paper research: Waveshare 7.5" V2

Date: 2026-12-24. **Desk research only: the display has not been delivered and
nothing here has been measured.**

> **Decision of 2026-12-24, after this research: no clock.** The display shows the date and
> time of the last update and changes at most every 5 minutes. The analysis of the clock is
> kept because it explains the decision. The current values are in
> [Updates without the clock](#updates-without-the-clock).

Original question: can ClimaInk show an HH:MM clock updated every minute, 1440 updates per
day, without damaging the panel?

Each statement is marked:

- **[C]** confirmed: written in a cited source, or read in the source code. For
  vendor figures it means "the vendor states it", not "we measured it".
- **[H]** hypothesis: our deduction, still to be verified.

## Summary

1. **Technically yes.** The current panel supports partial refresh in 0.3 to 0.4 s
   [C].
2. **Not advisable all day, every day.** The panel is rated for 1,000,000 updates
   or 5 years [C]. At 1440 updates per day the count is reached in about 1.9 years.
3. **Without the clock the problem disappears.** At most 288 updates per day, every 5
   minutes, respect the rated life, the 180 s interval and the strictest full refresh
   recommendation.
4. **The GxEPD2 "full" refresh is the fast one** [C]. The complete refresh that the
   vendors recommend for cleaning the panel is never run by the current firmware.
   This should be solved before using partial refresh regularly.

## Panel and controller

| Item | Value | Status |
|---|---|---|
| V1 / V2 | 640x384 / 800x480; the V2 label is on the back | [C] [1] |
| V2 sold after September 2023 | Waveshare program `7.5V2` | [C] [1] |
| V2 sold before September 2023 | Waveshare program `7.5V2_old` | [C] [1] |
| Recent V2 = Good Display GDEY075T7 | GxEPD2 class `GxEPD2_750_GDEY075T7` | [H] |
| Older V2 = Good Display GDEW075T7 | GxEPD2 class `GxEPD2_750_T7` | [H] |
| GDEY075T7 controller | UC8179 | [C] [4] |

The match with GDEY075T7 is likely because the new Waveshare code and the GxEPD2
driver force the same temperature values, `0x5A` and `0x6E`, with command `0xE5`
[C] [6][8]. Only the label on the delivered panel can confirm it.

The Waveshare V2 datasheet still linked today is dated 2019-06-28 [C] [2], before
the 2023 change. It may not describe the panel we receive [H].

## Refresh modes

| Mode | Waveshare [1] | Good Display, 25 °C [4] | GxEPD2 nominal [8] | Flashing |
|---|---|---|---|---|
| Full | 4 s | 3 s | not used, see below | Several |
| Fast | 1.5 s | 1.5 s | 1.2 s | One |
| Partial | 0.4 s | 0.3 s | 0.45 s | None |
| 4 grays | 2.1 s | supported | not in this class | - |

With the older panel, GxEPD2 declares about 4.2 s for full and 1.6 s for partial
refresh [C] [8].

## What the vendors say

| Topic | Statement | Source |
|---|---|---|
| Life | 1,000,000 updates or 5 years | [2][3] |
| Interval | At least 180 s | [1][2][5] |
| Interval, exception | "Except for products that support the local brush function" (partial refresh) | [1] |
| Minimum frequency | At least one refresh every 24 hours | [1][2][3] |
| Partial only | Not allowed: without periodic full refreshes the display becomes abnormal, "which cannot be repaired" | [1] |
| Full refresh frequency | After 5 partial or fast refreshes | [4][5] |
| Full refresh frequency | Every 5 to 10 partial refreshes, or for example once per hour | [7] |
| After a refresh | Sleep or power off: prolonged high voltage damages the panel | [1] |
| Temperature | Partial refresh is best above 20 °C, not supported below 0 °C | [5] |

All statements are [C] as vendor claims. Two points are unclear:

- **The 180 s exception.** The manual exempts panels with partial refresh. The 2019
  datasheet links 180 s to the life rating, without exceptions. The two numbers fit
  together: one update every 180 s for 5 years is 876,000 updates. So the rating may
  assume that rhythm [H].
- **What counts as an update.** No source says whether a partial refresh wears the
  panel as much as a full one, or what happens after 1,000,000 updates. We count
  them equally, as a precaution [H].

## GxEPD2 1.6.8 driver

Read in the source of `GxEPD2_750_GDEY075T7` [8], all [C]:

- **Full refresh is the fast one.** `useFastFullUpdate = true` forces the controller
  temperature to 90 to select a short waveform. With `false` the driver uses the
  internal sensor and the complete waveform. It is a `static const` in the library
  and the related methods are private: it cannot be changed from our code.
- **Partial refresh scans the whole screen.** `usePartialUpdateWindow = false`, "set
  false for better image". Pixels that do not change receive the "no change"
  waveform, but updating a small area is not faster.
- **The panel stays powered after a partial refresh.** Only the full refresh calls
  `powerOff()`. Our code must call it after each partial refresh.
- `powerOff()` keeps the image in the controller memory. `hibernate()` loses it.
- **Partial refresh after hibernate is possible**, by calling `init()` with
  `initial = false` and sending the previous image again, for example with
  `writeImageToPrevious()`. The previous image takes 48,000 bytes and must survive
  the ESP32 sleep. PSRAM does not keep it in deep sleep.
- Some earlier batches need `useFastPartialUpdateFromOTP = false` and then take
  about 1.6 s.

Consequences for ClimaInk:

- The upstream firmware wakes up every 30 minutes and always performs a fast
  refresh. Good Display asks for a complete one after 5 fast refreshes [5].
- The partial refresh test in the diagnostics starts and ends with a fast refresh,
  not a complete one.

## Can we sustain 1440 updates per day?

Calculated as 1,000,000 / updates per day. Full refreshes replace a partial one, so
they do not change the total.

| Clock | Updates per day | 1,000,000 reached after | Full refreshes per day, 1 in 6 |
|---|---|---|---|
| Every minute | 1440 | 1.9 years | 240 |
| Every minute, 06:00 to 24:00 | 1080 | 2.5 years | 180 |
| Every 2 minutes | 720 | 3.8 years | 120 |
| Every 3 minutes (180 s) | 480 | 5.7 years | 80 |
| **Every 5 minutes** | **288** | **9.5 years** | **48** |
| Every 10 minutes | 144 | 19 years | 24 |

The 5-year limit applies in any case. To stay within both limits the maximum is
about 548 updates per day, one every 2.6 minutes.

With a clock every minute, following the 1 in 6 rule also means a flash of 3 to 4 s
every 6 minutes. One per hour is less intrusive, but it goes beyond the 5 to 10
updates suggested by the vendors.

Experience from other projects:

- One author uses partial refresh every minute, fast every 10 minutes and full every
  hour. After sleep the image was corrupted until the previous image was sent again
  [C] [9].
- ESPHome supports the panel "manufactured after September 2023" and defaults to one
  full update every 30 [C] [10]. Its code also uses the fast waveform [C] [11].
- A per-minute clock with a full update every 30 is reported as working, after only
  two days of use [C] [12].
- **We found no reports covering months or years.** Long-term behavior is unknown.

## Updates without the clock

Current requirement: with presence, at most one update every 5 minutes and only if a visible
value has changed. See [UI_DESIGN.md](../UI_DESIGN.md) and
[ARCHITECTURE.md](../ARCHITECTURE.md).

Worst case, every update changes something:

| Active hours per day | Updates per day | 1,000,000 reached after |
|---|---|---|
| 8 | 96 | 28 years |
| 16 | 192 | 14 years |
| 24, or PIR disabled | 288 | 9.5 years |

The 5-year limit is always reached first. Screen changes with the button or the gesture
sensor are additional: 50 per day would not change the conclusion.

| Vendor limit | Without the clock |
|---|---|
| 1,000,000 updates or 5 years | About 526,000 in 5 years in the worst case |
| At least 180 s between updates | Respected at 300 s, except when changing screen by hand |
| Full refresh after 5 partial ones | Possible: one every 30 minutes |
| At least one refresh every 24 hours | Maintenance refresh, also without presence |

## Per-minute clock with presence (superseded)

Evaluated before the decision to remove the clock: a clock changing every minute only with
presence, and a display that stops after 5 minutes without motion.

Calculated with 60 updates per hour of display activity. Hours include the 5 minutes
after the last motion.

| Active hours per day | Updates per day | 1,000,000 reached after |
|---|---|---|
| 4 | 240 | 11.4 years |
| 6 | 360 | 7.6 years |
| 8 | 480 | 5.7 years |
| **9.1** | **548** | **5 years, both limits together** |
| 12 | 720 | 3.8 years |
| 16 | 960 | 2.9 years |

- Actual hours are unknown and depend on the room [H]. The refresh counters will show
  them.
- Each standby and each return adds about one refresh. Many short passages can cost more
  than one long presence: 5 minutes of standby timeout means 5 clock updates for each
  passage.
- Temperature and pressure every 5 minutes add nothing if they are drawn together with
  the clock.
- While someone is present the interval is 60 s, less than the general 180 s. The
  Waveshare exception for partial refresh applies, but it is still to be confirmed.
- Standby must not stop the refresh required every 24 hours.

### When to run the complete refresh

| Policy | With presence | Vendor guidance |
|---|---|---|
| 1 every 5 partial | Flash every 6 minutes | Respects all sources |
| **1 every 10 partial, plus one when standby starts** | Flash every 11 minutes | Within Waveshare's 5 to 10, beyond Good Display's 5 |
| One per hour, plus one when standby starts | Flash every hour | Only the hourly example of the Waveshare tutorial |
| Only when standby starts | Never | Not acceptable: no limit for long presence |

Using the fast refresh instead does not solve the problem: Good Display counts it like a
partial one [C] [5].

## Alternatives

Options evaluated for the clock.

| Option | Advantages | Disadvantages |
|---|---|---|
| A. Clock every minute | Real clock | About 1.9 years of rated life, frequent flashes or more ghosting |
| B. Every minute by day, slower at night | Real clock when it is seen | About 2.5 years or more |
| C. Every 5 minutes | Within rated life and the 180 s interval | The time can be up to 5 minutes old |
| **D. No clock, only "updated at"** | Minimum wear | No clock. **Chosen on 2026-12-24** |
| E. Small separate display for the clock | The e-paper only shows weather | More hardware, GPIO and enclosure work |

## Recommendations

1. **No clock**, option D: decided by the project owner. Updates at most every 5 minutes.
2. **Complete refresh after at most 5 partial ones and when standby starts.**
3. **Provide a real complete refresh.** Postponed until the panel is identified, by
   decision of the project owner. Options:
   - a ClimaInk copy of the driver class with `useFastFullUpdate = false`: small, and
     isolated from the library (GPL-3.0, compatible);
   - a patch applied to the library at build time: fragile when it is updated;
   - a request to the GxEPD2 author for a runtime option, as other classes already
     have with `selectFastFullUpdate()`: the cleanest, but the timing is unknown.
4. **Call `powerOff()` after every partial refresh.**
5. **Keep the ESP32 awake** in the M2 indoor station. It is USB powered, and this
   avoids restoring the previous image after each sleep.
6. **Do not use partial refresh if the panel is the older version** until it has been
   evaluated separately.
7. **Count every refresh** and warn above 548 per day.
8. **Ask the manufacturers in writing.** The messages
   are ready in [VENDOR_QUESTIONS.md](VENDOR_QUESTIONS.md). Main points:
   - Does the 180 s interval apply to partial refresh on the current V2?
   - Do partial refreshes count toward the 1,000,000 updates?
   - Can the user change screen with less than 180 s between two refreshes?

## To verify on hardware

1. Panel label, HAT revision and purchase batch.
2. Actual duration of full, fast and partial refresh.
3. Ghosting after 5, 10 and 30 partial refreshes, with photos taken in the same
   light. Series longer than 5 need the project owner's authorization.
4. Difference between the fast and the complete refresh in removing ghosting.
5. Ghosting after 5 partial refreshes, the proposed limit.
6. `powerOff()` after each partial refresh, then a correct next partial refresh.

## Sources

Consulted on 2026-12-24.

1. [Waveshare 7.5" e-Paper HAT manual](https://www.waveshare.com/wiki/7.5inch_e-Paper_HAT_Manual)
2. [Waveshare 7.5" V2 specification, 2019-06-28](https://files.waveshare.com/upload/6/60/7.5inch_e-Paper_V2_Specification.pdf)
3. [Good Display GDEY075T7 specification, 2021-03-10, copy hosted by LaskaKit](https://www.laskakit.cz/user/related_files/gdey075t7.pdf)
4. [Good Display GDEY075T7 product page](https://www.good-display.com/product/396.html)
5. Good Display FAQ: [part 1](https://www.good-display.com/news/238.html),
   [part 2](https://www.good-display.com/news/240.html)
6. [Waveshare V2 driver](https://raw.githubusercontent.com/waveshareteam/e-Paper/master/RaspberryPi_JetsonNano/c/lib/e-Paper/EPD_7in5_V2.c)
   and [older V2 driver](https://raw.githubusercontent.com/waveshareteam/e-Paper/master/RaspberryPi_JetsonNano/c/lib/e-Paper/EPD_7in5_V2_old.c)
7. [Waveshare ESP32 e-paper tutorial](https://docs.waveshare.com/ESP32-Peripheral-Tutorials/Display/E-Paper),
   written for a 3.97" panel
8. [GxEPD2](https://github.com/ZinggJM/GxEPD2), version 1.6.8 as installed by
   PlatformIO: `GxEPD2_750_GDEY075T7`, `GxEPD2_750_T7`, `GxEPD2_BW.h`
9. [Fixing Waveshare e-paper display partial updates](https://thoughts.gohu.org/posts/2025/epaper-partial-updates/)
10. [ESPHome waveshare_epaper](https://esphome.io/components/display/waveshare_epaper)
11. [ESPHome driver source](https://raw.githubusercontent.com/esphome/esphome/dev/esphome/components/waveshare_epaper/waveshare_epaper.cpp)
12. [ESPHome Weatherman dashboard, issue 31](https://github.com/Madelena/esphome-weatherman-dashboard/issues/31)
13. [UC8179 datasheet, revision 0.6](https://www.buydisplay.com/download/ic/UC8179.pdf):
    temperature-dependent waveforms, `0xE5`, deep sleep
