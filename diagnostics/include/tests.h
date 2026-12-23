/* Test declarations for ClimaInk Hardware Diagnostics.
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

#pragma once

enum class Result
{
  PASS,  // verified by the program
  CHECK, // completed, but the outcome must be verified by a person
  SKIP,  // not run: peripheral or configuration missing, or cancelled
  FAIL
};

// interactive == true  : started from the menu, may ask questions
// interactive == false : started by the automatic run, must never wait for input
typedef Result (*TestFunction)(bool interactive);

// tests_system.cpp
Result testCpu(bool interactive);
Result testFlash(bool interactive);
Result testPsram(bool interactive);
Result testHeap(bool interactive);
Result testRgbLed(bool interactive);

// tests_network.cpp
Result testWifiScan(bool interactive);
Result testWifiConnect(bool interactive);
Result testNtp(bool interactive);

// tests_i2c.cpp
Result testI2cScan(bool interactive);
Result testBme280(bool interactive);

// tests_display.cpp
Result testDisplayFull(bool interactive);
Result testDisplayPartial(bool interactive);
