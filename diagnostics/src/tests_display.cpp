/* E-paper tests for ClimaInk Hardware Diagnostics.
 * Copyright (C) 2026  ClimaInk contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <SPI.h>

#include "config.h"
#include "console.h"
#include "tests.h"

#ifndef DISP_BW_V2
  #error These tests support only the DISP_BW_V2 panel selected in config.h.
#endif

// Same panel class as the firmware (DISP_BW_V2 in renderer.cpp)
typedef GxEPD2_750_GDEY075T7 Panel;
static GxEPD2_BW<Panel, Panel::HEIGHT> display(
  Panel(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));

static const uint32_t MIN_REFRESH_INTERVAL = 180000; // ms, from Waveshare
static const uint32_t BUSY_TIMEOUT_MS      = 9500;   // GxEPD2 gives up at 10 s
static const int      PARTIAL_UPDATES      = 5;

static bool     refreshed       = false;
static uint32_t lastRefreshTime = 0;

// BUSY SUPERVISION
// GxEPD2 does not report errors. This callback runs while BUSY is active, so it
// shows whether the panel really answered.
static volatile uint32_t busyTime = 0; // ms

static void onBusy(const void *)
{
  const uint32_t start = millis();
  delay(1);
  busyTime += millis() - start;
}

// Runs a refresh and checks the BUSY signal.
static bool refresh(bool partial)
{
  busyTime = 0;
  const uint32_t start = millis();
  display.display(partial);
  const uint32_t elapsed = millis() - start;
  Serial.printf("  %s refresh: %u ms total, BUSY active %u ms\n",
                partial ? "partial" : "full", elapsed, busyTime);
  refreshed = true;
  lastRefreshTime = millis();
  if (busyTime == 0)
  {
    Serial.println("  BUSY never active: the panel is not answering.");
    return false;
  }
  if (busyTime >= BUSY_TIMEOUT_MS)
  {
    Serial.println("  BUSY timeout: check wiring and panel version.");
    return false;
  }
  return true;
}

// After a reset an idle panel drives BUSY high. A line that follows the internal
// pull resistors is not driven by anything.
static bool detectPanel()
{
  pinMode(PIN_EPD_PWR, OUTPUT);
  digitalWrite(PIN_EPD_PWR, HIGH);
  pinMode(PIN_EPD_RST, OUTPUT);
  digitalWrite(PIN_EPD_RST, HIGH);
  delay(10);
  digitalWrite(PIN_EPD_RST, LOW);
  delay(2); // short pulse, required by the Waveshare HAT
  digitalWrite(PIN_EPD_RST, HIGH);
  delay(200);

  pinMode(PIN_EPD_BUSY, INPUT_PULLDOWN);
  delay(5);
  const bool withPulldown = digitalRead(PIN_EPD_BUSY);
  pinMode(PIN_EPD_BUSY, INPUT_PULLUP);
  delay(5);
  const bool withPullup = digitalRead(PIN_EPD_BUSY);
  pinMode(PIN_EPD_BUSY, INPUT);

  if (withPulldown)
  {
    Serial.println("BUSY is driven high: display detected.");
    return true;
  }
  Serial.println(withPullup
                 ? "BUSY is floating: display not connected."
                 : "BUSY is held low: panel busy, unpowered or miswired.");
  return false;
}

// Checks shared by both tests. Returns false if the test must be skipped.
static bool readyToRefresh(bool interactive)
{
  if (!detectPanel()
   && !(interactive
        && askWord("Detection can be wrong. Continue only if the display is "
                   "wired.", "FORCE")))
  {
    return false;
  }
  const uint32_t sinceLast = millis() - lastRefreshTime;
  if (refreshed && sinceLast < MIN_REFRESH_INTERVAL)
  {
    Serial.printf("Last refresh %u s ago. Waveshare recommends at least 180 s.\n",
                  sinceLast / 1000);
    return interactive && askYesNo("Refresh anyway?");
  }
  return true;
}

// Same sequence as initDisplay() in the firmware.
static void startDisplay()
{
  digitalWrite(PIN_EPD_PWR, HIGH);
  delay(10);
#ifdef DRIVER_WAVESHARE
  display.init(0, true, 2, false);
#else
  display.init(0, true, 10, false);
#endif
  display.epd2.setBusyCallback(onBusy);
  SPI.end();
  SPI.begin(PIN_EPD_SCK, PIN_EPD_MISO, PIN_EPD_MOSI, PIN_EPD_CS);
  display.setRotation(0);
  display.setTextColor(GxEPD_BLACK);
  display.setTextWrap(false);
  display.setFullWindow();
}

static void stopDisplay()
{
  display.hibernate();
  digitalWrite(PIN_EPD_PWR, LOW);
}

static void drawPattern(const char *title)
{
  const int w = display.width();
  const int h = display.height();
  display.fillScreen(GxEPD_WHITE);
  // Frame on the outermost pixels: a missing side means a wrong panel class.
  display.drawRect(0, 0, w, h, GxEPD_BLACK);
  display.setTextSize(4);
  display.setCursor(40, 40);
  display.print(title);
  display.setTextSize(2);
  display.setCursor(40, 90);
  display.print("Top left. Frame, squares and lines must be sharp.");
  display.fillRect(40, 140, 160, 160, GxEPD_BLACK);
  for (int y = 0; y < 160; y += 10)
  {
    for (int x = 0; x < 160; x += 10)
    {
      if (((x + y) / 10) % 2)
      {
        display.fillRect(240 + x, 140 + y, 10, 10, GxEPD_BLACK);
      }
    }
  }
  for (int x = 0; x < 160; x += 4)
  {
    display.drawFastVLine(440 + x, 140, 160, GxEPD_BLACK);
  }
}

Result testDisplayFull(bool interactive)
{
  if (!readyToRefresh(interactive))
  {
    return Result::SKIP;
  }
  startDisplay();
  drawPattern("ClimaInk diagnostics");
  const bool ok = refresh(false);
  stopDisplay();
  if (!ok)
  {
    return Result::FAIL;
  }
  if (!interactive)
  {
    return Result::CHECK;
  }
  return askYesNo("Is the pattern complete, sharp and with good contrast?")
         ? Result::PASS : Result::FAIL;
}

static void drawCounter(int value)
{
  display.fillRect(40, 340, 320, 100, GxEPD_WHITE);
  display.setTextSize(8);
  display.setCursor(56, 360);
  display.printf("12:%02d", value);
}

Result testDisplayPartial(bool interactive)
{
  if (!interactive)
  {
    return Result::SKIP;
  }
  if (!Panel::hasPartialUpdate)
  {
    Serial.println("The selected driver does not support partial refresh.");
    return Result::SKIP;
  }
  Serial.println(
    "WARNING: repeated partial refreshes without full refreshes can damage the\n"
    "panel permanently (Waveshare manual). Before continuing check that:\n"
    " - the full refresh test has passed;\n"
    " - the label or product page says 7.5 inch V2, black and white, 800x480;\n"
    " - its specifications state that partial refresh is supported.");
  Serial.printf("The test runs 1 full refresh, %d partial and 1 final full.\n",
                PARTIAL_UPDATES);
  if (!askYesNo("Have you verified the specifications of this panel?")
   || !askWord("Start the partial refresh test?", "PARTIAL"))
  {
    Serial.println("Cancelled, the display was not touched.");
    return Result::SKIP;
  }
  if (!readyToRefresh(true))
  {
    return Result::SKIP;
  }

  startDisplay();
  drawPattern("Partial refresh test");
  drawCounter(0);
  bool ok = refresh(false);
  for (int i = 1; ok && i <= PARTIAL_UPDATES; ++i)
  {
    delay(1000);
    drawCounter(i);
    ok = refresh(true);
  }
  // Look at the ghosting before the final refresh removes it. The panel is put to
  // sleep first: it must not stay powered while waiting for an answer.
  stopDisplay();
  const bool clean = ok && askYesNo(
    "Did only the counter change, without flashing the whole panel, and is it "
    "readable?");
  if (ok)
  {
    startDisplay();
    ok = refresh(false);
    stopDisplay();
  }
  return ok && clean ? Result::PASS : Result::FAIL;
}
