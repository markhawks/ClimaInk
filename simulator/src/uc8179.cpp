// SPDX-License-Identifier: GPL-3.0-or-later
#include "uc8179.h"
#include <Arduino.h>

Uc8179 controller;

namespace
{
// Nominal times in ms. Refresh times are the ones declared by Waveshare.
constexpr uint32_t POWER_ON_MS = 140;
constexpr uint32_t POWER_OFF_MS = 42;
constexpr uint32_t COMPLETE_MS = 4000;
constexpr uint32_t FAST_MS = 1500;
constexpr uint32_t PARTIAL_MS = 400;
// Recognizable pattern: the controller memory is lost in deep sleep.
constexpr uint8_t LOST_MEMORY = 0x55;
}

Uc8179::Uc8179()
{
  previous.fill(LOST_MEMORY);
  current.fill(LOST_MEMORY);
  glass.fill(0xFF);
}

const char *Uc8179::name(Refresh type)
{
  switch (type)
  {
  case Refresh::Complete: return "complete";
  case Refresh::Fast:     return "fast";
  case Refresh::Partial:  return "partial";
  }
  return "";
}

void Uc8179::problem(const std::string &text) { issues.push_back(text); }

bool Uc8179::busy() const { return millis() < busyUntil; }

void Uc8179::reset()
{
  asleep = power = windowed = false;
  fixedTemperature = registerLut = copyNewToOld = false;
  forcedTemperature = 0;
  active = 0;
}

void Uc8179::command(uint8_t value)
{
  if (asleep)
  {
    problem("command sent during deep sleep");
    return;
  }
  if (busy()) problem("command sent while busy");
  active = value;
  count = 0;
  switch (value)
  {
  case 0x02: // power off
    power = false;
    busyUntil = millis() + POWER_OFF_MS;
    break;
  case 0x04: // power on
    power = true;
    busyUntil = millis() + POWER_ON_MS;
    break;
  case 0x12: refresh(); break;
  case 0x91: windowed = true; break;
  case 0x92: windowed = false; break;
  default: break;
  }
}

void Uc8179::data(uint8_t value)
{
  if (asleep) return;
  const uint32_t i = count++;
  switch (active)
  {
  case 0x00: // panel setting: bit 5 selects the waveform from registers
    registerLut = value & 0x20;
    break;
  case 0x07: // deep sleep, only with the check code
    if (value == 0xA5)
    {
      if (power) problem("deep sleep while powered on");
      asleep = true;
      previous.fill(LOST_MEMORY);
      current.fill(LOST_MEMORY);
    }
    break;
  case 0x10:
  case 0x13:
  {
    int x0 = 0, y0 = 0, columns = STRIDE, rows = HEIGHT;
    if (windowed)
    {
      x0 = (window[0] << 8 | window[1]) / 8;
      columns = (window[2] << 8 | window[3]) / 8 - x0 + 1;
      y0 = window[4] << 8 | window[5];
      rows = (window[6] << 8 | window[7]) - y0 + 1;
    }
    const int row = i / columns;
    const int address = (y0 + row) * STRIDE + x0 + int(i % columns);
    if (row >= rows || address >= int(current.size()))
    {
      if (row == rows && i % columns == 0) problem("too much image data");
      break;
    }
    (active == 0x10 ? previous : current)[address] = value;
    break;
  }
  case 0x50: // N2OCP: after a refresh the new image becomes the previous one
    if (i == 0) copyNewToOld = value & 0x08;
    break;
  case 0x90:
    if (i < window.size()) window[i] = value;
    break;
  case 0xE0: fixedTemperature = value & 0x02; break;
  case 0xE5: forcedTemperature = value; break;
  default: break;
  }
}

void Uc8179::refresh()
{
  if (!power) problem("refresh while powered off");

  // The driver selects the waveform by forcing the temperature.
  Refresh type = Refresh::Complete;
  uint32_t duration = COMPLETE_MS;
  if (registerLut || (fixedTemperature && forcedTemperature == 0x6E))
  {
    type = Refresh::Partial;
    duration = PARTIAL_MS;
  }
  else if (fixedTemperature && forcedTemperature == 0x5A)
  {
    type = Refresh::Fast;
    duration = FAST_MS;
  }
  if (windowed) problem("refresh of a window is not simulated");

  Event event{type, uint32_t(millis()), 0, WIDTH, HEIGHT, -1, -1};
  for (int y = 0; y < HEIGHT; ++y)
  {
    for (int x = 0; x < WIDTH; ++x)
    {
      const int i = y * STRIDE + x / 8;
      const uint8_t mask = 0x80 >> (x % 8);
      // A partial refresh moves only the pixels that differ between the two
      // images in memory. A wrong previous image leaves wrong pixels.
      if (type == Refresh::Partial && !((previous[i] ^ current[i]) & mask))
        continue;
      if (!((glass[i] ^ current[i]) & mask)) continue;
      glass[i] ^= mask;
      ++event.changedPixels;
      event.x0 = std::min(event.x0, x);
      event.y0 = std::min(event.y0, y);
      event.x1 = std::max(event.x1, x);
      event.y1 = std::max(event.y1, y);
    }
  }
  if (glass != current)
    problem("the panel does not show the requested image: wrong previous image");
  if (copyNewToOld) previous = current;
  busyUntil = millis() + duration;
  refreshes.push_back(event);
}
