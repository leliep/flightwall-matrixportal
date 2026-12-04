#pragma once
#include <stdint.h>

// Draw directly into the existing matrix canvas. No heap, particles or extra frame.
namespace ChristmasIdle {
class Animation {
 public:
  void reset() { active_ = false; }
  template<class Pixel>
  void draw(uint32_t now, int width, int height, Pixel pixel) {
    if (width < 32 || height < 16) return;
    if (!active_ || uint32_t(now - last_) > 500) phase_ = 0;
    else phase_ = (phase_ + uint32_t(now - last_)) % 30000U;
    last_ = now;
    active_ = true;
    const uint32_t tick = phase_ / 100U;
    auto dot = [&](int x, int y, uint16_t color) {
      if (x >= 0 && x < width && y >= 0 && y < height) pixel(x, y, color);
    };
    // Sparse gently drifting snow; deterministic positions need no stored array.
    const int flakes = height >= 64 ? 32 : 18;
    for (int i = 0; i < flakes; ++i) {
      const uint32_t seed = uint32_t(i + 1) * 2654435761U;
      const int drift = int((tick / 12U + i) % 3U) - 1;
      const int x = int((seed >> 8) % uint32_t(width)) + drift;
      const int y = int(((seed >> 17) + tick / (1U + unsigned(i % 3))) % uint32_t(height));
      dot(x, y, i % 4 ? 0x528a : 0xad75);
    }
    const int ground = height - 2;
    for (int x = 0; x < width; ++x) {
      dot(x, ground, 0x632c);
      dot(x, ground + 1, 0x94b2);
    }
    // Golden-section placement, rounded to the nearest pixel (128 -> 79, 125 -> 77).
    const int cx = (width * 618 + 500) / 1000;
    const int top = height >= 64 ? 16 : 8;
    const int treeHeight = height >= 64 ? 40 : 19;
    const int base = top + treeHeight;
    for (int y = base - 2; y < ground; ++y)
      for (int x = cx - 1; x <= cx + 1; ++x) dot(x, y, 0x8a20);
    // Overlapping triangular tiers give the tree its stepped branch outline.
    for (int tier = 0; tier < 3; ++tier) {
      const int y0 = top + tier * treeHeight / 4;
      const int rows = treeHeight / 2;
      for (int y = 0; y <= rows; ++y) {
        const int half = 1 + tier * (height >= 64 ? 4 : 2) + y / 2;
        for (int x = -half; x <= half; ++x)
          dot(cx + x, y0 + y, x == -half || x == half ? 0x02c0 : 0x0460);
      }
    }
    // Garlands and bulbs stay on the tree; alternate colored bulbs every 600 ms.
    const uint16_t colors[] = {0xf800, 0xffe0, 0x05ff, 0xf81f};
    for (int i = 0; i < (height >= 64 ? 24 : 12); ++i) {
      const int y = 3 + (i * 7) % (treeHeight - 4);
      const int half = 1 + y / 3;
      const int x = int((unsigned(i) * 13U) % unsigned(2 * half + 1)) - half;
      dot(cx + x, top + y, ((tick / 6U + i) % 4U) ? colors[i % 4] : 0x4200);
    }
    const uint16_t star = (tick / 8U) % 2U ? 0xffe0 : 0xffb0;
    dot(cx, top - 3, star);
    dot(cx, top - 2, star);
    dot(cx - 1, top - 2, star);
    dot(cx + 1, top - 2, star);
    dot(cx, top - 1, star);
    // Santa and a reindeer cross the sky for nine seconds every thirty seconds.
    if (phase_ < 9000U) {
      const int sx = int(phase_ * uint32_t(width + 56) / 9000U) - 36;
      const int sy = height >= 64 ? 4 : 0;
      const uint8_t sleigh[] = {0x00,0x04,0x0e,0x0c,0x7e,0x7e,0x42,0x7e};
      for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
          if (sleigh[y] & (1U << (7 - x)))
            dot(sx + x, sy + y, y >= 6 ? 0xffe0 : y == 3 ? 0xffb0 : 0xf800);
      dot(sx + 5, sy + 1, 0xffff);
      const int rx = sx + 18;
      const uint8_t deer[] = {0x05,0x06,0x04,0x7c,0x78,0x48};
      for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 8; ++x)
          if (deer[y] & (1U << (7 - x))) dot(rx + x, sy + y, 0xc300);
      dot(rx + 7, sy + 2, 0xf800); // Rudolph's nose.
      for (int x = sx + 8; x < rx; ++x) dot(x, sy + 5, 0x5280);
    }
  }
 private:
  uint32_t last_ = 0, phase_ = 0;
  bool active_ = false;
};
} // namespace ChristmasIdle
