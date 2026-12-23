/* Interactive menu for ClimaInk Hardware Diagnostics.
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
#include <WiFi.h>

#include "console.h"
#include "tests.h"

struct TestEntry
{
  const char  *name;
  TestFunction run;
  bool         automatic; // included in the automatic run
};

static const TestEntry TESTS[] = {
  {"CPU information",                         testCpu,            true},
  {"Flash size and partition table",          testFlash,          true},
  {"PSRAM initialization and memory test",    testPsram,          true},
  {"Heap monitor",                            testHeap,           true},
  {"RGB LED",                                 testRgbLed,         true},
  {"Wi-Fi scan",                              testWifiScan,       true},
  {"Wi-Fi connection",                        testWifiConnect,    true},
  {"NTP synchronization",                     testNtp,            true},
  {"I2C bus scan",                            testI2cScan,        true},
  {"BME280 identification and reading",       testBme280,         true},
  {"E-paper full refresh",                    testDisplayFull,    true},
  {"E-paper partial refresh (confirmation)",  testDisplayPartial, false},
};
static const int TEST_COUNT = sizeof(TESTS) / sizeof(TESTS[0]);

static const char *resultName(Result r)
{
  switch (r)
  {
    case Result::PASS:  return "PASS";
    case Result::CHECK: return "CHECK";
    case Result::SKIP:  return "SKIP";
    default:            return "FAIL";
  }
}

static Result runTest(const TestEntry &test, bool interactive)
{
  Serial.printf("\n--- %s ---\n", test.name);
  const uint32_t start = millis();
  const Result result = test.run(interactive);
  Serial.printf("[%s] %s (%.1f s)\n", resultName(result), test.name,
                (millis() - start) / 1000.0f);
  return result;
}

static void runAutomatic()
{
  Result results[TEST_COUNT] = {};
  for (int i = 0; i < TEST_COUNT; ++i)
  {
    if (TESTS[i].automatic)
    {
      results[i] = runTest(TESTS[i], false);
    }
  }

  Serial.println("\n=== Summary ===");
  for (int i = 0; i < TEST_COUNT; ++i)
  {
    Serial.printf("%-6s %s\n",
                  TESTS[i].automatic ? resultName(results[i]) : "-",
                  TESTS[i].name);
  }
  Serial.println("CHECK: verify the outcome yourself. SKIP: peripheral or "
                 "configuration missing.\n-: not part of the automatic run.");
}

static void printMenu()
{
  Serial.println("\n=== ClimaInk Hardware Diagnostics ===");
  for (int i = 0; i < TEST_COUNT; ++i)
  {
    Serial.printf("%3d  %s\n", i + 1, TESTS[i].name);
  }
  Serial.println("  a  Run all non-destructive tests\n"
                 "  r  Restart the board");
}

void setup()
{
  Serial.begin(115200);
  // Keep Wi-Fi credentials in RAM only, never in flash.
  WiFi.persistent(false);
  neopixelWrite(RGB_BUILTIN, 0, 0, 0);
  delay(500);
}

void loop()
{
  String choice;
  printMenu();
  Serial.print("Choice: ");
  readLine(choice);

  if (choice.equalsIgnoreCase("a"))
  {
    runAutomatic();
    return;
  }
  if (choice.equalsIgnoreCase("r"))
  {
    Serial.println("Restarting...");
    Serial.flush();
    ESP.restart();
  }
  const int number = choice.toInt(); // 0 when not a number
  if (number >= 1 && number <= TEST_COUNT)
  {
    runTest(TESTS[number - 1], true);
  }
  else if (!choice.isEmpty())
  {
    Serial.println("Unknown option.");
  }
}
