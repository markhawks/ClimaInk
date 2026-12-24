// SPDX-License-Identifier: GPL-3.0-or-later
// Simulated UC8179 display controller, as driven by GxEPD2_750_GDEY075T7.
//
// It receives the same bytes the real controller would receive and implements
// only the commands used by that driver. It does not simulate ghosting.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

class Uc8179
{
public:
  static constexpr int WIDTH = 800;
  static constexpr int HEIGHT = 480;
  static constexpr int STRIDE = WIDTH / 8;
  using Image = std::array<uint8_t, STRIDE * HEIGHT>; // 1 = white

  enum class Refresh { Complete, Fast, Partial };

  struct Event
  {
    Refresh type;
    uint32_t atMs;
    int changedPixels;
    int x0, y0, x1, y1; // changed area, valid if changedPixels > 0
  };

  Uc8179();
  void command(uint8_t value);
  void data(uint8_t value);
  void reset();
  bool busy() const;

  const Image &panel() const { return glass; }
  const std::vector<Event> &events() const { return refreshes; }
  const std::vector<std::string> &problems() const { return issues; }
  bool powered() const { return power; }
  static const char *name(Refresh type);

private:
  void refresh();
  void problem(const std::string &text);

  Image previous, current, glass;
  std::vector<Event> refreshes;
  std::vector<std::string> issues;
  std::array<uint8_t, 9> window{};
  uint8_t active = 0;
  uint32_t count = 0;
  uint32_t busyUntil = 0;
  uint8_t forcedTemperature = 0;
  bool fixedTemperature = false;
  bool registerLut = false;
  bool copyNewToOld = false;
  bool windowed = false;
  bool power = false;
  bool asleep = false;
};

extern Uc8179 controller;
