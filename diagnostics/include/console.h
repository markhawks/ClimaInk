/* Serial console helpers for ClimaInk Hardware Diagnostics.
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

#include <Arduino.h>

// Reads a line with echo and backspace support.
// timeoutMs == 0 waits forever. Returns false on timeout.
bool readLine(String &line, uint32_t timeoutMs = 0);

// Asks a yes/no question. Timeout or any other answer means no.
bool askYesNo(const char *question);

// Asks the user to type an exact word. Timeout or any other answer means no.
bool askWord(const char *question, const char *word);

// Discards pending input.
void flushInput();
