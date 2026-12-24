// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics.h"

namespace climaink
{

Graphics::Graphics(Adafruit_GFX &surface, std::vector<Box> *record)
    : surface(surface), record(record)
{
  surface.setTextWrap(false);
  surface.setTextSize(1);
}

void Graphics::mark(int x, int y, int w, int h, const String &name)
{
  if (record && w > 0 && h > 0) record->push_back({x, y, w, h, name});
}

int Graphics::width(const String &text, const GFXfont &font)
{
  int16_t x, y;
  uint16_t w, h;
  surface.setFont(&font);
  surface.getTextBounds(text, 0, 0, &x, &y, &w, &h);
  return x + w;
}

int Graphics::text(int x, int y, const String &text, const GFXfont &font, Align align,
                   uint16_t color)
{
  const int w = width(text, font);
  if (align == Align::Right) x -= w;
  if (align == Align::Center) x -= w / 2;
  int16_t bx, by;
  uint16_t bw, bh;
  surface.getTextBounds(text, x, y, &bx, &by, &bw, &bh);
  mark(bx, by, bw, bh, text);
  surface.setTextColor(color);
  surface.setCursor(x, y);
  surface.print(text);
  return x + w;
}

int Graphics::textFit(int x, int y, int maxWidth, const String &content,
                      std::initializer_list<const GFXfont *> fonts, Align align,
                      uint16_t color)
{
  const GFXfont *smallest = nullptr;
  for (const GFXfont *font : fonts)
  {
    smallest = font;
    if (width(content, *font) <= maxWidth) return text(x, y, content, *font, align, color);
  }
  truncated = true;
  String shorter = content;
  while (shorter.length() && width(shorter + "...", *smallest) > maxWidth)
    shorter.remove(shorter.length() - 1);
  return text(x, y, shorter + "...", *smallest, align, color);
}

int Graphics::tag(int x, int y, const String &content, const GFXfont &font, Align align)
{
  constexpr int MARGIN = 4;
  const int w = width(content, font) + 2 * MARGIN;
  if (align == Align::Right) x -= w;
  if (align == Align::Center) x -= w / 2;
  int16_t bx, by;
  uint16_t bw, bh;
  surface.getTextBounds("Hg", 0, y, &bx, &by, &bw, &bh);
  surface.fillRect(x, by - 2, w, bh + 3, BLACK);
  mark(x, by - 2, w, bh + 3, content);
  std::vector<Box> *const saved = record;
  record = nullptr; // the text is inside the label already recorded
  text(x + MARGIN, y, content, font, Align::Left, WHITE);
  record = saved;
  return x + w;
}

static bool inked(const uint8_t *bitmap, int size, int x, int y)
{
  return !(pgm_read_byte(&bitmap[y * ((size + 7) / 8) + x / 8]) & (0x80 >> (x % 8)));
}

void Graphics::icon(int x, int y, const uint8_t *bitmap, int size, const char *name,
                    uint16_t color, bool clear)
{
  // The icons have wide margins: use the area really drawn.
  int x0 = size, y0 = size, x1 = -1, y1 = -1;
  for (int j = 0; j < size; ++j)
  {
    for (int i = 0; i < size; ++i)
    {
      if (!inked(bitmap, size, i, j)) continue;
      x0 = std::min(x0, i);
      y0 = std::min(y0, j);
      x1 = std::max(x1, i);
      y1 = std::max(y1, j);
    }
  }
  if (x1 < 0) return;
  if (clear) surface.fillRect(x + x0 - 1, y + y0 - 1, x1 - x0 + 3, y1 - y0 + 3, WHITE);
  mark(x + x0, y + y0, x1 - x0 + 1, y1 - y0 + 1, name);
  for (int j = y0; j <= y1; ++j)
    for (int i = x0; i <= x1; ++i)
      if (inked(bitmap, size, i, j)) surface.drawPixel(x + i, y + j, color);
}

void Graphics::scaledIcon(int x, int y, const uint8_t *bitmap, int size, int newSize,
                          const char *name)
{
  constexpr int SAMPLES = 4; // for each side of a new pixel
  int x0 = newSize, y0 = newSize, x1 = -1, y1 = -1;
  for (int j = 0; j < newSize; ++j)
  {
    for (int i = 0; i < newSize; ++i)
    {
      int count = 0;
      for (int k = 0; k < SAMPLES * SAMPLES; ++k)
        count += inked(bitmap, size, (2 * (i * SAMPLES + k % SAMPLES) + 1) * size /
                                         (2 * SAMPLES * newSize),
                       (2 * (j * SAMPLES + k / SAMPLES) + 1) * size /
                           (2 * SAMPLES * newSize));
      if (2 * count < SAMPLES * SAMPLES) continue;
      surface.drawPixel(x + i, y + j, BLACK);
      x0 = std::min(x0, i);
      y0 = std::min(y0, j);
      x1 = std::max(x1, i);
      y1 = std::max(y1, j);
    }
  }
  mark(x + x0, y + y0, x1 - x0 + 1, y1 - y0 + 1, name);
}

}
