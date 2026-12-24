// SPDX-License-Identifier: GPL-3.0-or-later
// Drawing helpers for the ClimaInk screens.
//
// The surface is a parameter, so the same code can draw on the panel or in memory. Every
// text and icon can be recorded, to check automatically that nothing overlaps.
#pragma once
#include <Adafruit_GFX.h>
#include <initializer_list>
#include <vector>

namespace climaink
{

constexpr uint16_t BLACK = 0x0000; // same values as GxEPD2
constexpr uint16_t WHITE = 0xFFFF;

enum class Align { Left, Center, Right };

struct Box
{
  int x, y, w, h;
  String name;
};

class Graphics
{
public:
  explicit Graphics(Adafruit_GFX &surface, std::vector<Box> *record = nullptr);

  int width(const String &text, const GFXfont &font);

  // y is the baseline. Returns the first free x on the right.
  int text(int x, int y, const String &text, const GFXfont &font,
           Align align = Align::Left, uint16_t color = BLACK);

  // Uses the first font, from the largest, that fits. If none does, it ends the text with
  // "..." and sets truncated.
  int textFit(int x, int y, int maxWidth, const String &text,
              std::initializer_list<const GFXfont *> fonts, Align align = Align::Left,
              uint16_t color = BLACK);

  // White text on a black label. y is the baseline.
  int tag(int x, int y, const String &text, const GFXfont &font,
          Align align = Align::Left);

  // Project icons: a pixel is drawn where the bit is 0.
  void icon(int x, int y, const uint8_t *bitmap, int size, const char *name,
            uint16_t color = BLACK, bool clear = false);

  // Smaller copy of an icon: a pixel is drawn if at least half of its area is.
  void scaledIcon(int x, int y, const uint8_t *bitmap, int size, int newSize,
                  const char *name);

  // Records an element drawn directly on the surface.
  void mark(int x, int y, int w, int h, const String &name);

  Adafruit_GFX &surface;
  bool truncated = false;

private:
  std::vector<Box> *record;
};

}
