// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui_text.h"
#include <Adafruit_GFX.h>
#include "fonts/FreeSans/FreeSans_8pt8b.h"
#include "fonts/FreeSans/FreeSans_9pt8b.h"

int uiText(const std::string &text, bool small, const std::function<void(int, int)> &point)
{
  const GFXfont &font = small ? FreeSans_8pt8b : FreeSans_9pt8b;
  int x = 0;
  for (const char c : text)
  {
    const uint16_t code = uint8_t(c);
    if (code < font.first || code > font.last) continue;
    const GFXglyph &glyph = font.glyph[code - font.first];
    if (point)
    {
      for (int i = 0; i < glyph.width * glyph.height; ++i)
      {
        if (font.bitmap[glyph.bitmapOffset + i / 8] & (0x80 >> (i % 8)))
          point(x + glyph.xOffset + i % glyph.width, glyph.yOffset + i / glyph.width);
      }
    }
    x += glyph.xAdvance;
  }
  return x;
}

int uiTextWidth(const std::string &text, bool small) { return uiText(text, small, nullptr); }
