#pragma once
#include <stdint.h>

// Draw directly into the existing matrix canvas. No heap, particles or extra frame.
namespace ChristmasIdle {
struct SnowPosition { int x, y; uint16_t fraction; };
// Avalanche mixing avoids the regular column spacing of the original linear seed.
inline uint32_t snowHash(uint32_t value) {
  value ^= value >> 16; value *= 0x7feb352dU;
  value ^= value >> 15; value *= 0x846ca68bU;
  return value ^ (value >> 16);
}
// Each new fall gets its own horizontal origin and drift, with no particle array.
// A flake only changes origin after wrapping from the hidden ground to the sky.
inline SnowPosition snowPosition(uint64_t ms, int width, int height, unsigned index) {
  const uint32_t seed = (index + 1U) * 2654435761U;
  const unsigned speed = 2400U + seed % 4001U; // 2.4 .. 6.4 pixels per second.
  const unsigned span = unsigned(height * 1000);
  const uint64_t travel = (seed >> 8) % span + ms * speed / 1000U;
  const uint64_t fall = travel / span;
  const unsigned y = unsigned(travel % span);
  const uint32_t origin = snowHash(seed ^ snowHash(uint32_t(fall)) ^ snowHash(uint32_t(fall >> 32)));
  const uint32_t driftSeed = snowHash(origin ^ 0xa511e9b3U);
  const unsigned period = 3800U + driftSeed % 6101U;
  const unsigned phase = unsigned((ms + (driftSeed >> 4)) % period);
  const int triangle = phase < period / 2U ? int(phase) : int(period - phase);
  const int amplitude = 1000 + int((driftSeed >> 12) % 2001U);
  const int drift = triangle * 2 * amplitude / int(period / 2U) - amplitude;
  int x = (int(origin % unsigned(width)) * 1000 + drift + 500) / 1000;
  if (x < 0) x = 0;
  if (x >= width) x = width - 1;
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
// Dedicated side views with white beard, red hat, gift sack and curved gold runners.
template<class Pixel>
void drawSanta(uint32_t elapsed, int width, int height, Pixel pixel) {
  static const char small[][35] = {
    "       RRW                        ",
    "      RRR W                       ",
    "      FFW                         ",
    "     WWWW                         ",
    "  GGG RRRR                        ",
    " GGGGGRRRRFF             B B      ",
    " GGGGGRRRR         B     BBB      ",
    " RRRRRRRRRRRR      BBBBBBBBFR     ",
    "  RRRRRRRRRRR       BBBBBBB       ",
    "   RRRRRRRRR         B  B         ",
    "    Y   Y           B    B        ",
    "  YYYYYYYYYYYY                    ",
    " Y            Y                   ",
  };
  static const char large[][44] = {
    "           RR                              ",
    "          RRRR                             ",
    "         RRRRRW                            ",
    "         RRRR  W                           ",
    "         WWFFW                             ",
    "         FFFFW                             ",
    "        WWWWWW                             ",
    "        WWWWW                              ",
    "    GGG  RRRRR                             ",
    "   GGGGGRRRRRRR                            ",
    "  GGGGGGRRRRRRRFF                B B       ",
    "  GGGGGGRRRRRRRFF              B BBB       ",
    "  GGGGGGRRRRRRR                B  BB       ",
    " RRRRRRRRRRRRRRRRR          BBBBBBBBFFR    ",
    " RRRRRRRRRRRRRRRRR         BBBBBBBBBB      ",
    "  RRRRRRRRRRRRRRR           BBBBBBB        ",
    "   RRRRRRRRRRRRR             B   B         ",
    "     YY      YY              B   B         ",
    "     YY      YY             B     B        ",
    "  YYYYYYYYYYYYYYYYY                        ",
    " YY               YY                       ",
    " Y                 Y                       ",
  };
  const bool detailed = height >= 64;
  const int spriteWidth = detailed ? 43 : 34;
  const int spriteHeight = detailed ? 22 : 13;
  const int sx = int(elapsed * uint32_t(width + 2 * spriteWidth) / 9000U) - spriteWidth;
  const int sy = detailed ? 1 : 0;
  for (int y = 0; y < spriteHeight; ++y) {
    for (int x = 0; x < spriteWidth; ++x) {
      const char cell = detailed ? large[y][x] : small[y][x];
      uint16_t color;
      switch (cell) {
        case 'R': color = 0xf800; break;
        case 'W': color = 0xffff; break;
        case 'F': color = 0xfdb0; break;
        case 'G': color = 0x05a0; break;
        case 'Y': color = 0xffe0; break;
        case 'B': color = 0xa300; break;
        default: continue;
      }
      pixel(sx + x, sy + y, color);
    }
  }
  // Reins join Santa's hand to the deer without crossing the face.
  const int hand = detailed ? 18 : 13;
  const int deer = detailed ? 27 : 20;
  for (int x = hand; x < deer; ++x)
    pixel(sx + x, sy + (detailed ? 12 : 7), 0x5280);
}
// Two crisp yellow double flashes per second, fully dark between pulses.
inline bool snowplowBeaconsOn(uint32_t elapsed) {
  const unsigned t = elapsed % 1000U;
  return t < 120U || (t >= 220U && t < 340U);
}
inline int snowplowFront(uint32_t elapsed, int width, int height) {
  return int(elapsed * uint32_t(width + (height >= 64 ? 40 : 26)) / 6000U) - 1;
}
template<class Pixel>
void drawSnowplow(uint32_t elapsed, int width, int height, Pixel pixel, bool fromRight = false) {
  static const char small[][27] = {
    "                          ",
    "          LLL  LLL        ",
    "          KKKKKK          ",
    "         KBBBBBBK         ",
    "  KKK    KBBTCCBBK        ",
    " KSSSK   KBBCCCCBBK    KK ",
    " KSSSKKKKKBBCCCCCBBK  KYYK",
    "KOOOOOOOOOBBBBBBBBBK KYYYK",
    "KOOOOOOOOOBRROOOOOTKKYYYYK",
    "KRRRRRRRRRBOOOOOOOOSSSYYYK",
    "KSSIIISSSSSSSSSIIISSKKYYYK",
    " KKIGIKKKKKKKKKIGIKK KYYYK",
    "   III         III    KKK ",
  };
  static const char large[][41] = {
    "                                        ",
    "                   LLL    LLL           ",
    "                  KLLLKKKKLLL           ",
    "                 KBBBBBBBBBK            ",
    "                 KBBBBBBBBBBK           ",
    "                 KBBTTTTTCBBBK          ",
    "                 KBBCCCCCCCBBK          ",
    "   KKKKK         KBBCCCCCCCCBBK     KK  ",
    "  KSSSSSK        KBBCCCCCCCCCBBK   KYYK ",
    "  KSSSSSKKKKKKKKKKBBBBBBBBBBBBBK   KYYYK",
    " KOOOOOOOOOOOOOOOOBBRRROOOOOOOBK  KYTYYK",
    " KOOOOOOOOOOOOOOOOBBOOOOOOOOTTTK KYYTYYK",
    " KOOOOOOOOOOOOOOOOBBOOOOOOOOOOBKKKKYTYYK",
    " KRRRRRRRRRRRRRRRRBBOOOOOOOOOOSSSSSYTYYK",
    " KRRRRRRRRRRRRRRRRRRKKKKKKKKKKSSSSSYTYYK",
    " KSSSSIIISSSSSSSSSSSSSSSIIISSSSSKKKYTYYK",
    "  KKKIIIIIKKKKKKKKKKKKKIIIIIKKKK  KYTYYK",
    "     IIGII             IIGII      KYYYYK",
    "     IIIII             IIIII       KKKK ",
    "      III               III             ",
  };
  const bool detailed = height >= 64;
  const int w = detailed ? 40 : 26, h = detailed ? 20 : 13;
  const int left = snowplowFront(elapsed, width, height) - w + 1;
  const int top = height - 2 - h;
  for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
    const char cell = detailed ? large[y][x] : small[y][x];
    uint16_t color;
    switch (cell) {
      case 'O': color = 0xfc00; break;
      case 'R': color = 0xb240; break;
      case 'B': color = 0x041f; break;
      case 'C': color = 0x05ff; break;
      case 'T': color = 0xbfff; break;
      case 'S': color = 0x8410; break;
      case 'G': color = 0xad55; break;
      case 'K': color = 0x4208; break;
      case 'I': color = 0x528a; break;
      case 'Y': color = 0xffe0; break;
      case 'L': color = snowplowBeaconsOn(elapsed) ? 0xffe0 : 0; break;
      default: continue;
    }
    const int localX = left + x;
    const int xx = fromRight ? width - 1 - localX : localX, yy = top + y;
    if (xx >= 0 && xx < width && yy >= 0 && yy < height) pixel(xx, yy, color);
  }
}
// One byte per physical column; no heap or additional image buffer.
class GroundSnow {
 public:
  uint32_t restartPhase() const { return plow_ == Idle ? 0 : 9000U + plow_; }
  uint8_t depth(int x) const { return x >= 0 && x < 128 ? depth_[x] : 0; }
  void land(int x, int height) {
    if (x >= 0 && x < 128 && depth_[x] < (height >= 64 ? 8 : 4)) ++depth_[x];
  }
  void advance(uint32_t elapsed, uint32_t visitorPhase, int width, int height, uint32_t entropy = 0) {
    if (plow_ == Idle) {
      if (age_ < 180000U) age_ += elapsed;
      // A separate six-second window after Santa, before the airplane.
      if (age_ >= 180000U && visitorPhase >= 9000U && visitorPhase < 15000U) {
        plow_ = 0;
        fromRight_ = (entropy & 1U) != 0; // Choose once per run; keep it through pauses.
      }
    } else {
      plow_ += elapsed;
      if (plow_ >= 6000U) {
        for (auto &d : depth_) d = 0;
        plow_ = Idle; age_ = 0;
      }
    }
    if (plow_ != Idle) {
      const int front = snowplowFront(plow_, width, height);
      for (int x = 0; x < width && x < 128; ++x)
        if (fromRight_ ? x >= width - 1 - front : x <= front) depth_[x] = 0;
    }
  }
  template<class Pixel>
  void draw(int width, int height, Pixel pixel) const {
    const int ground = height - 2;
    for (int x = 0; x < width; ++x)
      for (int n = 1; n <= depth(x); ++n)
        pixel(x, ground - n, n == depth(x) ? 0xffff : 0xc618);
    if (plow_ == Idle) return;
    const int front = snowplowFront(plow_, width, height);
    const int scale = height >= 64 ? 2 : 1;
    drawSnowplow(plow_, width, height, pixel, fromRight_);
    // Mirror the moving mound with the truck, pushing it off the exit edge.
    for (int x = 0; x < 4 * scale; ++x)
      for (int y = 0; y < (4 * scale - x) / 2; ++y)
        {
          const int xx = fromRight_ ? width - 1 - front - x : front + x;
          if (xx >= 0 && xx < width) pixel(xx, ground - 1 - y, 0xffff);
        }
  }
 private:
  static constexpr uint32_t Idle = 0xffffffffU;
  uint8_t depth_[128]{};
  uint32_t age_ = 0, plow_ = Idle;
  bool fromRight_ = false;
};
constexpr uint32_t UnicornDurationMs = 5000U;
constexpr uint32_t UnicornMinWaitMs = 120000U;
constexpr uint32_t UnicornMaxWaitMs = 300000U;

template<class Pixel>
void drawUnicorn(uint32_t elapsed, int width, int height, Pixel pixel) {
  if (elapsed >= UnicornDurationMs) return;
  const int scale = height >= 64 ? 2 : 1;
  const int left = int(elapsed * uint32_t(width + 56 * scale) / UnicornDurationMs) - 16 * scale;
  const int top = int((elapsed / 240U) % 4U == 1U) * scale;
  const uint16_t rainbow[] = {0xf800, 0xfd20, 0xffe0, 0x07e0, 0x07ff, 0xa41f};
  for (int dx = 1; dx <= 38 * scale; ++dx) {
    const unsigned fade = 1000U * unsigned(39 * scale - dx) / unsigned(39 * scale);
    const int wave = int((elapsed / 130U + unsigned(dx / (3 * scale))) % 6U);
    for (int band = 0; band < 6; ++band) {
      const int y = top + scale * 2 + band - (wave >= 3);
      pixel(left - dx, y, snowColor(rainbow[band], fade));
    }
  }

  // White silhouette, golden horn, magenta mane and tail, dark eye and hooves.
  static const char *const body[] = {
    "..............H.",
    "............WH..",
    "..........MMWW..",
    ".........MMWEWW.",
    ".MMWWWWWWWMWWWW.",
    "MMMWWWWWWWWW....",
    "..MWWWWWWWW.....",
  };
  static const char *const legs[][2] = {
    {"....WW...WW.....", "...KK.....KK...."},
    {"..WW..W.W..WW...", "..K...K.K...K..."},
  };
  const auto paint = [&](const char *row, int y) {
    for (int x = 0; row[x]; ++x) {
      uint16_t color;
      switch (row[x]) {
        case 'W': color = 0xffff; break;
        case 'H': color = 0xffe0; break;
        case 'M': color = 0xf81f; break;
        case 'E': color = 0x2108; break;
        case 'K': color = 0x8410; break;
        default: continue;
      }
      for (int dy = 0; dy < scale; ++dy)
        for (int dx = 0; dx < scale; ++dx)
          pixel(left + x * scale + dx, top + y * scale + dy, color);
    }
  };
  for (int y = 0; y < 7; ++y) paint(body[y], y);
  const auto &pose = legs[(elapsed / 140U) % 2U];
  paint(pose[0], 7);
  paint(pose[1], 8);
}

class UnicornFlight {
 public:
  static constexpr uint32_t Inactive = UnicornDurationMs;
  uint32_t advance(bool enabled, bool continuous, bool freeSky, uint32_t elapsed, uint32_t entropy) {
    if (!enabled) {
      armed_ = false;
      flight_ = Inactive;
      return Inactive;
    }
    if (!armed_ || (!continuous && flight_ < Inactive)) {
      arm(entropy);
      flight_ = Inactive;
      return Inactive;
    }
    if (flight_ < Inactive) {
      flight_ += elapsed;
      if (flight_ >= Inactive) {
        flight_ = Inactive;
        arm(entropy);
      }
      return flight_;
    }
    wait_ = elapsed >= wait_ ? 0 : wait_ - elapsed;
    if (!wait_ && freeSky) flight_ = 0;
    return flight_;
  }
 private:
  void arm(uint32_t entropy) {
    wait_ = UnicornMinWaitMs + entropy % (UnicornMaxWaitMs - UnicornMinWaitMs + 1U);
    armed_ = true;
  }
  uint32_t wait_ = 0, flight_ = Inactive;
  bool armed_ = false;
};

class Animation {
 public:
  void reset() { active_ = false; }
  template<class Pixel>
  void draw(uint32_t now, int width, int height, Pixel pixel, bool pterosaur = false, uint32_t entropy = 0, bool unicorn = false) {
    if (width < 32 || height < 16) return;
    const uint64_t previousSnowMs = snowMs_;
    uint32_t elapsed = 0;
    const bool continuous = active_ && uint32_t(now - last_) <= 500 && pterosaur == pterosaur_;
    if (!continuous) {
      phase_ = snow_.restartPhase();
    } else {
      elapsed = now - last_;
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
      const auto previous = snowPosition(previousSnowMs, width, height, unsigned(i));
      const int surface = height - 2 - snow_.depth(flake.x);
      if (elapsed) {
        if (flake.y < previous.y) {
          // Finish a landing at the OLD origin before the next fall changes x.
          if (previous.y < height - 2 - snow_.depth(previous.x)) snow_.land(previous.x, height);
        } else if (previous.y < surface && flake.y >= surface) {
          snow_.land(flake.x, height);
        }
      }
      if (flake.y < surface) dot(flake.x, flake.y, snowColor(color, 1000U - flake.fraction));
      if (flake.y + 1 < surface) dot(flake.x, flake.y + 1, snowColor(color, flake.fraction));
    }
    snow_.advance(elapsed, phase_, width, height, entropy);
    if (snow_.restartPhase()) phase_ = snow_.restartPhase();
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
    const bool santa = phase_ < 9000U;
    const bool airplane = phase_ >= 15000U && phase_ < 24000U;
    const bool flyingPterosaur = pterosaur && phase_ >= 30000U && phase_ < 39000U;
    const bool unicornWindow = (phase_ >= 9000U && phase_ <= 15000U - UnicornDurationMs) ||
        (phase_ >= 24000U && phase_ <= 30000U - UnicornDurationMs) ||
        (pterosaur && phase_ >= 39000U && phase_ <= 45000U - UnicornDurationMs);
    const uint32_t unicornElapsed = unicorn_.advance(unicorn, continuous, unicornWindow, elapsed, entropy);
    if (unicornElapsed < UnicornDurationMs) drawUnicorn(unicornElapsed, width, height, dot);
    else if (santa) drawSanta(phase_, width, height, dot);
    else if (airplane) drawAirplane(phase_ - 15000U, width, height, dot);
    else if (flyingPterosaur) drawPterosaur(phase_ - 30000U, width, height, dot);
    snow_.draw(width, height, dot);
  }
 private:
  GroundSnow snow_;
  UnicornFlight unicorn_;
  uint64_t snowMs_ = 0;
  uint32_t last_ = 0, phase_ = 0;
  bool active_ = false, pterosaur_ = false;
};
} // namespace ChristmasIdle
