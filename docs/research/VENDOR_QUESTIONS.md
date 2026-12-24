# Questions for the display manufacturers

Prepared on 2026-12-24, **not sent**. Send them after reading the panel label, if
possible, and add the exact model. The reasons are in [EPAPER.md](EPAPER.md).

## Waveshare

> Subject: 7.5inch e-Paper HAT V2 (800x480, black/white): partial refresh limits
>
> Hello,
>
> I am developing an open-source weather station with an ESP32-S3 and your 7.5inch
> e-Paper V2 (black/white, 800x480). The screen is updated at most once every 5 minutes,
> using partial refresh: about 100 to 300 refreshes per day. Sometimes the user presses a
> button to change screen. The panel is powered off after each refresh.
>
> 1. Which panel and controller are used in the V2 units sold today? How can I
>    recognize them from the label?
> 2. The manual recommends at least 180 seconds between refreshes, except for products
>    that support partial refresh. Does this exception apply to the current V2? What is
>    the minimum interval for partial refresh, for example when the user changes screen?
> 3. Do partial refreshes count toward the 1,000,000 refresh lifetime in the same way as
>    full refreshes?
> 4. After how many partial refreshes is a full refresh required? I plan one full refresh
>    after 5 partial ones, at 20 to 25 °C.
> 5. Can the fast refresh (1.5 s) be used for this purpose, or is the normal full refresh
>    (4 s) required?
> 6. Is one refresh every 24 hours sufficient when nobody is in the room?
> 7. Is there a newer datasheet than the one dated 2019-06-28?
>
> Thank you.

## Good Display

> Subject: GDEY075T7: partial refresh limits and waveforms
>
> Hello,
>
> I am developing an open-source weather station with an ESP32-S3 and a 7.5" 800x480
> black/white panel that I believe is your GDEY075T7. The screen is updated at most once
> every 5 minutes, using partial refresh: about 100 to 300 refreshes per day. Sometimes the
> user presses a button to change screen. The panel is powered off after each refresh.
>
> 1. Does the 1,000,000 refresh lifetime include partial and fast refreshes? Do they wear
>    the panel as much as a full refresh?
> 2. Does the 180 second minimum interval also apply to partial refresh, or can the user
>    change screen a few seconds after the previous refresh?
> 3. You recommend a full refresh after 5 partial or fast refreshes. Is this a limit to
>    prevent damage or only to remove ghosting?
> 4. With the UC8179, is the complete waveform selected by leaving the temperature to the
>    internal sensor, and are the fast and partial waveforms selected by command 0xE5
>    with 0x5A and 0x6E?
> 5. Which production batches do not have the partial refresh waveform in OTP? How can
>    the software recognize them?
> 6. If the panel sleeps between two partial refreshes, is it correct to send the previous
>    image again with command 0x10?
> 7. Is there a newer datasheet than revision 1.0 of 2021-03-10?
>
> Thank you.
