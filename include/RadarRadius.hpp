#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdint.h>

// Dedicated 3x5 glyphs avoid changing GFX font/cursor state or allocating text.
namespace RadarRadius {
struct Label {
  char text[12] = {};
  int16_t x = 0, y = 0, width = 0;
  bool intersects(int16_t px, int16_t py, int16_t margin = 0) const {
    return px + margin >= x && px - margin < x + width &&
           py + margin >= y && py - margin < y + 5;
  }
};
inline Label label(float radius, int16_t width, int16_t bottom) {
  Label out;
  if (!std::isfinite(radius) || radius < 1 || radius > 100) return out;
  const int tenths = int(std::lround(radius * 10));
  if (tenths % 10) std::snprintf(out.text, sizeof(out.text), "%d.%d km", tenths / 10, tenths % 10);
  else std::snprintf(out.text, sizeof(out.text), "%d km", tenths / 10);
  out.width = int16_t(std::strlen(out.text) * 4 - 1);
  out.x = width - out.width - 1;
  out.y = bottom - 6;
  return out;
}
inline uint16_t glyph(char c) {
  // Row-major bits, left to right, five rows of three pixels.
  static const uint16_t digits[] = {
    075557, 026227, 071747, 071717, 055711,
    074717, 074757, 071111, 075757, 075711
  };
  if (c >= '0' && c <= '9') return digits[c - '0'];
  if (c == '.') return 000002;
  if (c == 'k') return 045655;
  if (c == 'm') return 007755;
  return 0;
}
template<class Canvas>
void draw(Canvas &canvas, const Label &label, uint16_t color) {
  if (!label.width) return;
  canvas.fillRect(label.x, label.y, label.width, 5, 0);
  for (int i = 0; label.text[i]; ++i) {
    const uint16_t bits = glyph(label.text[i]);
    for (int row = 0; row < 5; ++row)
      for (int col = 0; col < 3; ++col)
        if (bits & (1u << (14 - row * 3 - col)))
          canvas.drawPixel(label.x + i * 4 + col, label.y + row, color);
  }
}
} // namespace RadarRadius
