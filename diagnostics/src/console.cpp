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

#include "console.h"

static const uint32_t ANSWER_TIMEOUT = 60000; // ms
static const size_t MAX_LINE = 32;

void flushInput()
{
  delay(20); // let a trailing LF arrive
  while (Serial.available())
  {
    Serial.read();
  }
}

bool readLine(String &line, uint32_t timeoutMs)
{
  line = "";
  const uint32_t start = millis();
  while (timeoutMs == 0 || millis() - start < timeoutMs)
  {
    if (!Serial.available())
    {
      delay(10);
      continue;
    }
    const char c = Serial.read();
    if (c == '\r' || c == '\n')
    {
      Serial.println();
      flushInput();
      line.trim();
      return true;
    }
    if (c == '\b' || c == 0x7F)
    {
      if (!line.isEmpty())
      {
        line.remove(line.length() - 1);
        Serial.print("\b \b");
      }
    }
    else if (isPrintable(c) && line.length() < MAX_LINE)
    {
      line += c;
      Serial.print(c);
    }
  }
  Serial.println();
  return false;
}

bool askYesNo(const char *question)
{
  String answer;
  Serial.printf("%s [y/N]: ", question);
  return readLine(answer, ANSWER_TIMEOUT) && answer.equalsIgnoreCase("y");
}

bool askWord(const char *question, const char *word)
{
  String answer;
  Serial.printf("%s\nType %s to continue, anything else to cancel: ",
                question, word);
  return readLine(answer, ANSWER_TIMEOUT) && answer == word;
}
