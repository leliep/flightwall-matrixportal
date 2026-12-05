#pragma once
#include <stdint.h>

// Draw directly into the existing matrix canvas. No heap, particles or extra frame.
namespace ChristmasIdle {
struct SnowPosition { int x, y; uint16_t fraction; };
// Independent subpixel fall/drift phases. Snow is not tied to the sleigh's loop.
inline SnowPosition snowPosition(uint64_t ms, int width, int height, unsigned index) {
  const uint32_t seed = (index + 1U) * 2654435761U;
  const unsigned speed = 2400U + seed % 4001U; // 2.4 .. 6.4 pixels per second.
  const uint64_t y = ((seed >> 8) % unsigned(height * 1000) + ms * speed / 1000U)
      % unsigned(height * 1000);
  const unsigned period = 3800U + seed % 6101U;
  const unsigned phase = unsigned((ms + (seed >> 4)) % period);
  const int triangle = phase < period / 2U ? int(phase) : int(period - phase);
  const int drift = (triangle * 4000 / int(period / 2U) - 2000);
  const int xMilli = int((seed >> 8) % unsigned(width)) * 1000 + drift;
  const int x = (xMilli + 2500) / 1000 - 2;
  return {x, int(y / 1000U), uint16_t(y % 1000U)};
}
inline uint16_t snowColor(uint16_t color, unsigned weight) {
  return uint16_t(((((color >> 11) & 31U) * weight / 1000U) << 11) |
      ((((color >> 5) & 63U) * weight / 1000U) << 5) |
      ((color & 31U) * weight / 1000U));
}
// Separately drawn side views: rising fin, curved nose, swept wing and engine.
// Pixel clipping is shared with the rest of the scene; no additional framebuffer.
template<class Pixel>
void drawAirplane(uint32_t elapsed, int width, int height, Pixel pixel) {
  static const char small[][ 28 ] = {
      "   B                       ",
      "   BB                      ",
      "   BBB                     ",
      "   BBBBWWWWWWWWWSWWWWWWW   ",
      " WWWWWWWWCWWCWWCWWCWWWCCWWG",
      "    GGGGGGGGWWWWWWGGGGGGG  ",
      "          GGGGG  EEE       ",
      "        RGGG               ",
  };
  static const char large[][ 42 ] = {
      "     B                                   ",
      "     BB                                  ",
      "     BBB                                 ",
      "     BBBB                                ",
      "     BBBBB                               ",
      "     BBBBBBWWWWWWWWWWWWWWSWWWWWWWWW      ",
      "     WWWWWWWCWWCWWCWWCWWCWWCWWCWWWCCCW   ",
      " WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWCCCWWG",
      "     GGGGGGGGGGGGGGGGWWWWWWWGGGGGGGGGGG  ",
      "                  WWWWWWW GGGG           ",
      "               GGGGGGG   EEEEEE          ",
      "             GGGGGG       GGGG           ",
      "           RGGGG                         ",
  };
  const bool detailed = height >= 64;
  const int spriteWidth = detailed ? 41 : 27;
  const int spriteHeight = detailed ? 13 : 8;
  const int sx = int(elapsed * uint32_t(width + 2 * spriteWidth) / 9000U) - spriteWidth;
  const bool lightsOn = (elapsed / 400U) % 2U == 0;
  for (int y = 0; y < spriteHeight; ++y) {
    for (int x = 0; x < spriteWidth; ++x) {
      const char cell = detailed ? large[y][x] : small[y][x];
      uint16_t color;
      switch (cell) {
        case 'W': color = 0xdedb; break;
        case 'G': color = 0x94b2; break;
        case 'B': color = 0x041f; break;
        case 'C': color = 0x0210; break;
        case 'E': color = 0x632c; break;
        case 'R': color = lightsOn ? 0xf800 : 0x8000; break;
        case 'S': color = elapsed % 1200U < 100U ? 0xffff : 0xdedb; break;
        default: continue;
      }
      pixel(sx + x, y, color);
    }
  }
}
// Reviewed short-body pterosaur: split beak, backward crest and two articulated wings.
template<class Pixel>
void drawPterosaur(uint32_t elapsed, int width, int height, Pixel pixel) {
  static const char smallBody[8][26] = {
      "              O          ",
      "               OOEG      ",
      "                 GGGKKKKK",
      "                GGGOOOO  ",
      "              GGG        ",
      "         GGGGGGG         ",
      "    DDDDDDDDDD           ",
      "          O  O           ",
  };
  static const char smallWings[3][8][26] = {
    {
      "   P        V            ",
      "    P       V            ",
      "    PPP    VV            ",
      "    PPPPP  VVV           ",
      "    PPPPPPPVVV           ",
      "            P V          ",
      "                         ",
      "                         ",
    },
    {
      "                         ",
      "                         ",
      "                         ",
      "                         ",
      " P                V      ",
      "   PPPPPPPPPP VVVV       ",
      "     P          V        ",
      "                         ",
    },
    {
      "                         ",
      "                         ",
      "                         ",
      "                         ",
      "                         ",
      "            P V          ",
      "      PP     VVV         ",
      "   P             V       ",
    },
  };
  static const char largeBody[13][38] = {
      "                  O                  ",
      "                    O                ",
      "                      OO             ",
      "                       OOOEIGKKKKKK  ",
      "                        GGGGKKIIIIIKK",
      "                      GGDDDDOOOOOO   ",
      "                    GGGG             ",
      "             GGGGGGGGG               ",
      "        DDDDDDDDDDDDD                ",
      "      DDDD   DDDDDD                  ",
      "                O  O                 ",
      "               OO  OO                ",
      "                                     ",
  };
  static const char largeWings[3][13][38] = {
    {
      "     P              V                ",
      "      P            VV                ",
      "      PPP         VVV                ",
      "      PPPPP      VVVV                ",
      "      PPPPPPP   VVVVV                ",
      "       PPPPPPPPVVVVVV                ",
      "      P  P  PPPPPVVVV                ",
      "                  P V                ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
    },
    {
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      " P                        V          ",
      "   PPPPPPPPPPPPPPPP VVVVV            ",
      "     PPPPPPPP          V             ",
      "       P                             ",
      "                                     ",
      "                                     ",
      "                                     ",
    },
    {
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                                     ",
      "                  P V                ",
      "              PP   VV                ",
      "         PPPP     VVVV               ",
      "        PPP      VVVVV               ",
      "       P            VVV              ",
      "     P                 V             ",
    },
  };
  const bool detailed = height >= 64;
  const int spriteWidth = detailed ? 37 : 25;
  const int spriteHeight = detailed ? 13 : 8;
  const int sx = int(elapsed * uint32_t(width + 2 * spriteWidth) / 9000U) - spriteWidth;
  const unsigned step = (elapsed / 300U) % 4U;
  const unsigned pose = step == 3 ? 1 : step;
  for (int y = 0; y < spriteHeight; ++y) {
    for (int x = 0; x < spriteWidth; ++x) {
      char cell = detailed ? largeBody[y][x] : smallBody[y][x];
      if (cell == ' ') cell = detailed ? largeWings[pose][y][x] : smallWings[pose][y][x];
      uint16_t color;
      switch (cell) {
        case 'G': color = 0x45e0; break;
        case 'D': color = 0x2360; break;
        case 'P': color = 0xb01f; break;
        case 'V': color = 0x6018; break;
        case 'O': color = 0xfc00; break;
        case 'K': color = 0xff20; break;
        case 'E': color = 0xffff; break;
        case 'I': color = 0; break;
        default: continue;
      }
      pixel(sx + x, y, color);
    }
  }
}
class Animation {
 public:
  void reset() { active_ = false; }
  template<class Pixel>
  void draw(uint32_t now, int width, int height, Pixel pixel, bool pterosaur = false) {
    if (width < 32 || height < 16) return;
    if (!active_ || uint32_t(now - last_) > 500 || pterosaur != pterosaur_) {
      phase_ = 0;
      snowMs_ = 0;
    } else {
      const uint32_t elapsed = now - last_;
      phase_ = (phase_ + elapsed) % (pterosaur ? 45000U : 30000U);
      snowMs_ += elapsed;
    }
    last_ = now;
    active_ = true;
    pterosaur_ = pterosaur;
    const uint32_t tick = phase_ / 100U;
    auto dot = [&](int x, int y, uint16_t color) {
      if (x >= 0 && x < width && y >= 0 && y < height) pixel(x, y, color);
    };
    // Two vertically blended pixels soften each independently timed step.
    const int flakes = height >= 64 ? 32 : 18;
    for (int i = 0; i < flakes; ++i) {
      const SnowPosition flake = snowPosition(snowMs_, width, height, unsigned(i));
      const uint16_t color = i % 4 ? 0x8410 : 0xc618;
      dot(flake.x, flake.y, snowColor(color, 1000U - flake.fraction));
      dot(flake.x, (flake.y + 1) % height, snowColor(color, flake.fraction));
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
    // Optional third visitor; without it the original two-visitor cycle stays intact.
    if (pterosaur && phase_ >= 30000U && phase_ < 39000U)
      drawPterosaur(phase_ - 30000U, width, height, dot);
    // Alternate sky visitors, fifteen seconds apart, without restarting snow.
    if (phase_ >= 15000U && phase_ < 24000U)
      drawAirplane(phase_ - 15000U, width, height, dot);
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
  uint64_t snowMs_ = 0;
  uint32_t last_ = 0, phase_ = 0;
  bool active_ = false, pterosaur_ = false;
};
} // namespace ChristmasIdle
