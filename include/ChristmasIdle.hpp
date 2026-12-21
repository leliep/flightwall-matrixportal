#pragma once
#include <stdint.h>
#include <cstddef>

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
inline int santaLeft(uint32_t elapsed, int width, int height) {
  const int spriteWidth = height >= 64 ? 60 : 36;
  return int(elapsed * uint32_t(width + 2 * spriteWidth) / 9000U) - spriteWidth;
}
// Dedicated side views with white beard, red hat, gift sack and curved gold runners.
template<class Pixel>
void drawSanta(uint32_t elapsed, int width, int height, Pixel pixel) {
  static const char small[][35] = {
    "       RRW          ",
    "      RRR W         ",
    "      FFW           ",
    "     WWWW           ",
    "  GGG RRRR          ",
    " GGGGGRRRRFF        ",
    " GGGGGRRRR         B",
    " RRRRRRRRRRRR      B",
    "  RRRRRRRRRRR       ",
    "   RRRRRRRRR        ",
    "    Y   Y           ",
    "  YYYYYYYYYYYY      ",
    " Y            Y     ",
  };
  static const char large[][44] = {
    "           RR       ",
    "          RRRR      ",
    "         RRRRRW     ",
    "         RRRR  W    ",
    "         WWFFW      ",
    "         FFFFW      ",
    "        WWWWWW      ",
    "        WWWWW       ",
    "    GGG  RRRRR      ",
    "   GGGGGRRRRRRR     ",
    "  GGGGGGRRRRRRRFF   ",
    "  GGGGGGRRRRRRRFF   ",
    "  GGGGGGRRRRRRR     ",
    " RRRRRRRRRRRRRRRRR  ",
    " RRRRRRRRRRRRRRRRR  ",
    "  RRRRRRRRRRRRRRR   ",
    "   RRRRRRRRRRRRR    ",
    "     YY      YY     ",
    "     YY      YY     ",
    "  YYYYYYYYYYYYYYYYY ",
    " YY               YY",
    " Y                 Y",
  };
  const bool detailed = height >= 64;
  const int scale = detailed ? 2 : 1;
  const int deer = detailed ? 26 : 19;
  const int sleighWidth = detailed ? 20 : 15;
  const int spriteHeight = detailed ? 22 : 13;
  const int sx = santaLeft(elapsed, width, height);
  const int sy = detailed ? 1 : 0;
  for (int y = 0; y < spriteHeight; ++y) {
    for (int x = 0; x < sleighWidth; ++x) {
      const char cell = detailed ? large[y][x] : small[y][x];
      uint16_t color;
      switch (cell) {
        case 'R': color = 0xf800; break;
        case 'W': color = 0xffff; break;
        case 'F': color = 0xfdb0; break;
        case 'G': color = 0x05a0; break;
        case 'Y': color = 0xffe0; break;
        default: continue;
      }
      pixel(sx + x, sy + y, color);
    }
  }
  const int hand = detailed ? 18 : 13;
  for (int x = hand; x < deer + 2 * scale; ++x)
    pixel(sx + x, sy + (detailed ? 12 : 7), 0x5280);

  static const char *const body[] = {
    "..........A.A....",
    ".........AA.AA...",
    "..........A.A....",
    "..........BBBB...",
    ".........BBKBBFR.",
    "..B.....BBBBBB...",
    ".BBBBBBBBBBB.....",
    "..BBBBBBBBB......",
  };
  static const char *const legs[][3] = {
    {"..BB....BB.......", "...BB..BB........", "....K..K........."},
    {"..BB...B.B.......", ".B.B...B..B......", "KK.....K...K....."},
  };
  const auto paint = [&](const char *row, int y) {
    for (int x = 0; row[x]; ++x) {
      uint16_t color;
      switch (row[x]) {
        case 'A': color = 0xc52c; break;
        case 'B': color = 0xa300; break;
        case 'F': color = 0xfdb0; break;
        case 'K': color = 0x4208; break;
        case 'R': color = detailed && (elapsed / 240U) % 2U ? 0xf980 : 0xf800; break;
        default: continue;
      }
      for (int dy = 0; dy < scale; ++dy)
        for (int dx = 0; dx < scale; ++dx)
          pixel(sx + deer + x * scale + dx, sy + (detailed ? 0 : 2) + y * scale + dy, color);
    }
  };
  for (int y = 0; y < 8; ++y) paint(body[y], y);
  const auto &pose = legs[(elapsed / 155U) % 2U];
  for (int y = 0; y < 3; ++y) paint(pose[y], y + 8);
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
  bool plowing() const { return plow_ != Idle; }
  int plowDirection() const { return fromRight_ ? -1 : 1; }
  int bladeX(int width, int height) const {
    const int front = snowplowFront(plow_, width, height);
    return fromRight_ ? width - 1 - front : front;
  }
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
constexpr uint32_t PenguinWaveAtMs = 2500U;
constexpr uint32_t PenguinWaveMs = 900U;
constexpr uint32_t PenguinDurationMs = UnicornDurationMs + PenguinWaveMs;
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

class TimedVisitor {
 public:
  static constexpr uint32_t Inactive = UINT32_MAX;
  bool active() const { return flight_ != Inactive; }
  uint32_t advance(bool enabled, bool continuous, bool freeSky, uint32_t elapsed, uint32_t entropy,
                   uint32_t duration = UnicornDurationMs) {
    if (!enabled) {
      armed_ = false;
      flight_ = Inactive;
      return Inactive;
    }
    if (!armed_ || (!continuous && active())) {
      arm(entropy);
      flight_ = Inactive;
      return Inactive;
    }
    if (active()) {
      flight_ += elapsed;
      if (flight_ >= duration) {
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

template<class Pixel, class Surface>
void drawPenguin(uint32_t elapsed, int width, int height, Pixel pixel, Surface surfaceAt) {
  const int scale = height >= 64 ? 2 : 1;
  const bool waving = elapsed >= PenguinWaveAtMs && elapsed < PenguinWaveAtMs + PenguinWaveMs;
  uint32_t walking = elapsed;
  if (elapsed >= PenguinWaveAtMs)
    walking = waving ? PenguinWaveAtMs : elapsed - PenguinWaveMs;
  const int left = int(walking * uint32_t(width + 28 * scale) / UnicornDurationMs) - 14 * scale;
  const int ground = surfaceAt(left + 5 * scale);
  const int top = ground - 13 * scale;
  const bool firstStep = (walking / 190U) % 2U == 0;
  static const char body[][12] = {
    "...DDDD....", "..DDDDDD...", "..DDDWKD...",
    "..DDWWDDOO.", "..DDWWW....", ".DDDDWWD...",
    ".DDDWWWWD..", ".DDFWWWWD..", ".DDFWWWWD..",
    "..DDWWWWD..", "..DDWWWD...", "...DDDD....",
  };
  for (int y = 0; y < 12; ++y) {
    // The upper body rocks over the supporting foot while hips stay centered.
    const int lean = !waving && y < 6 ? (firstStep ? 1 : -1) : 0;
    for (int x = 0; x < 11; ++x) {
      uint16_t color;
      switch (body[y][x]) {
        case 'D': color = 0x4255; break;
        case 'W': color = 0xffff; break;
        case 'K': color = 0x2108; break;
        case 'O': color = 0xfd20; break;
        case 'F': color = scale == 2 ? 0x631a : 0x4255; break;
        default: continue;
      }
      for (int dy = 0; dy < scale; ++dy) for (int dx = 0; dx < scale; ++dx)
        pixel(left + (x + lean) * scale + dx, top + y * scale + dy, color);
    }
  }
  if (waving) {
    // Two up/down strokes, with the wing attached at the shoulder.
    const bool wingRaised = ((elapsed - PenguinWaveAtMs) / (PenguinWaveMs / 4U)) % 2U == 0;
    for (int step = 0; step < 5; ++step) {
      const int x = 3 - step;
      const int y = 6 + (wingRaised ? -step : step / 2);
      for (int dy = 0; dy < scale; ++dy) for (int dx = 0; dx < scale; ++dx)
        pixel(left + x * scale + dx, top + y * scale + dy, 0x631a);
    }
  }
  for (int leg = 0; leg < 2; ++leg) {
    const bool lifted = !waving && leg == (firstStep ? 1 : 0);
    const int foot = left + (leg ? 6 : 3) * scale + (lifted ? scale : 0);
    const int bottom = surfaceAt(foot) - (lifted ? scale : 0);
    for (int y = top + 11 * scale; y < bottom; ++y)
      for (int dx = 0; dx < (y >= bottom - scale ? 3 : 1) * scale; ++dx)
        pixel(foot + dx, y, 0xfd20);
  }
}

template<class Pixel>
void drawSnowman(uint32_t elapsed, int width, int height, Pixel pixel) {
  const int scale = height >= 64 ? 2 : 1;
  const int left = width / 4 - 5 * scale;
  const int ground = height - 2;
  const int rise = elapsed < 750U ? int(elapsed * 12 * scale / 750U) :
      elapsed > 4250U ? int((UnicornDurationMs - elapsed) * 12 * scale / 750U) : 12 * scale;
  const bool hatLifted = elapsed >= 2350U && elapsed < 3050U;
  const bool blink = elapsed >= 1650U && elapsed < 1880U;
  static const char *const sprite[] = {
    "...HHH....", "...HHH....", "..HHHHH...", "...WWWW...",
    "...EWEW...", "...WWWO...", "..RRRRR...", ".WWWBWWW..",
    ".WWWWWWW..", "WWWWBWWWW.", "WWWWWWWWW.", ".WWWWWWW..",
  };
  for (int y = 0; y < 12; ++y) for (int x = 0; x < 10; ++x) {
    const char cell = sprite[y][x];
    if (cell == '.') continue;
    uint16_t color;
    switch (cell) {
      case 'H': color = 0x6a9c; break;
      case 'R': color = 0xf800; break;
      case 'B': color = 0x4208; break;
      case 'O': color = 0xfd20; break;
      case 'E': color = blink ? 0xbdf7 : 0x2108; break;
      default: color = 0xffff; break;
    }
    const int yy = ground - rise + (y - (cell == 'H' && hatLifted ? 2 : 0)) * scale;
    for (int dy = 0; dy < scale && yy + dy < ground; ++dy)
      for (int dx = 0; dx < scale; ++dx)
        pixel(left + x * scale + dx, yy + dy, color);
  }
}

// Keep one package in the scene. The clock advances only while the scene is visible.
class ChristmasGift {
 public:
  static constexpr uint16_t FallMs = 700, FirstBounceMs = 450, SecondBounceMs = 300;
  static constexpr uint16_t SettledMs = FallMs + FirstBounceMs + SecondBounceMs;
  bool present() const { return age_ != Empty; }

  void drop(uint32_t phase, int width, int height, bool fromRight) {
    if (present()) return;
    const int sack = santaLeft(phase, width, height) + (height >= 64 ? 6 : 4);
    origin_ = fromRight ? width - 1 - sack : sack;
    direction_ = fromRight ? -1 : 1;
    age_ = 0;
  }

  void place(int x) {
    if (present()) return;
    origin_ = x;
    direction_ = 0;
    age_ = SettledMs;
  }

  void advance(uint32_t elapsed, int width, int height, const GroundSnow &snow) {
    if (!present()) return;
    if (age_ < SettledMs) {
      const uint32_t next = age_ + elapsed;
      age_ = next < SettledMs ? uint16_t(next) : SettledMs;
    }
    if (!snow.plowing()) {
      if (pushed_) clear();
      return;
    }
    if (age_ < SettledMs) return;

    const int scale = height >= 64 ? 2 : 1;
    const int blade = snow.bladeX(width, height);
    const int direction = snow.plowDirection();
    if ((blade - center()) * direction >= -2 * scale) pushed_ = true;
    if (pushed_ && (direction > 0 ? blade >= width : blade < 0)) clear();
  }

  int center() const { return origin_ + direction_ * (14 * int(age_) / SettledMs); }

  int lift(int fallHeight, int scale) const {
    if (age_ < FallMs)
      return fallHeight - int(uint32_t(fallHeight) * age_ * age_ / (uint32_t(FallMs) * FallMs));
    if (age_ < FallMs + FirstBounceMs)
      return arc(age_ - FallMs, FirstBounceMs, 5 * scale);
    if (age_ < SettledMs)
      return arc(age_ - FallMs - FirstBounceMs, SecondBounceMs, 2 * scale);
    return 0;
  }

  template<class Pixel>
  void draw(int width, int height, const GroundSnow &snow, Pixel pixel) const {
    if (!present()) return;
    const int scale = height >= 64 ? 2 : 1;
    const int x = pushed_ ? snow.bladeX(width, height) + snow.plowDirection() * (2 * scale + 1) : center();
    const int surface = height - 2 - snow.depth(x);
    const int fallHeight = surface - (height >= 64 ? 16 : 9);
    const int bottom = surface - lift(fallHeight > 0 ? fallHeight : 0, scale);
    for (int dy = 0; dy < 3 * scale; ++dy)
      for (int dx = -2 * scale; dx <= 2 * scale; ++dx)
        pixel(x + dx, bottom - 1 - dy, (dx == 0 || dy == 2 * scale) ? 0xffe0 : 0xe820);
    if (scale == 2) {
      pixel(x - 1, bottom - 1 - 3 * scale, 0xffe0);
      pixel(x + 1, bottom - 1 - 3 * scale, 0xffe0);
      pixel(x, bottom - 3 * scale, 0xffe0);
    }
    if ((age_ >= FallMs && age_ < FallMs + 110U) ||
        (age_ >= FallMs + FirstBounceMs && age_ < FallMs + FirstBounceMs + 90U)) {
      pixel(x - 3 * scale, surface - 2, 0xffff);
      pixel(x + 3 * scale, surface - 1, 0xc618);
    }
  }

 private:
  static constexpr uint16_t Empty = 0xffffU;
  static int arc(uint32_t time, uint32_t duration, int peak) {
    return int(4U * uint32_t(peak) * time * (duration - time) / (duration * duration));
  }
  void clear() { age_ = Empty; pushed_ = false; }

  uint16_t age_ = Empty;
  int16_t origin_ = 0;
  int8_t direction_ = 1;
  bool pushed_ = false;
};

inline int starRiderLeft(uint32_t elapsed, int width, int scale) {
  return int(elapsed * uint32_t(width + 56 * scale) / UnicornDurationMs) - 16 * scale;
}

template<class Pixel>
void drawStarRider(uint32_t elapsed, int width, int height, Pixel pixel) {
  const int scale = height >= 64 ? 2 : 1;
  const int left = starRiderLeft(elapsed, width, scale);
  // Sparks stay where they were shed. Their brightness decays with their age.
  const uint32_t lastSpark = elapsed / 90U * 90U;
  for (uint32_t t = lastSpark;; t -= 90U) {
    const uint32_t age = elapsed - t;
    if (age >= 1080U) break;
    const uint32_t seed = snowHash(t / 90U + 1U);
    const int x = starRiderLeft(t, width, scale) - 2 * scale;
    const int y = (8 + int(seed % 5U)) * scale + int(age / 360U);
    const uint16_t color = snowColor(seed & 8U ? 0xfe20 : 0xffc0, (1080U - age) * 1000U / 1080U);
    if (color) {
      pixel(x, y, color);
      if (scale == 2 && age < 270U) pixel(x, y + 1, color);
    }
    if (!t) break;
  }
  // Keep the white beard and dark boots visually separate from the gold star.
  static const char rider[][20] = {
    "          WW       ",
    "         RRR       ",
    "        RRRR       ",
    "       RRRRR       ",
    "      RRRRRR       ",
    "     WWWWWWWW      ",
    "     FFKFFWF       ",
    "     WWFFWWW       ",
    "      WWWWW        ",
    "     GGGGWW        ",
    "    GGGGGGF        ",
    "     KKK KKK       ",
    "        YYY        ",
    "   YYYYYYYYYYYYY   ",
    "     YYYYHYYYY     ",
    "      YYYYYYY      ",
    "     YYY   YYY     ",
    "    YYY     YYY    ",
  };
  for (int y = 0; y < 18; ++y) for (int x = 0; x < 19; ++x) {
    uint16_t color;
    switch (rider[y][x]) {
      case 'W': color = 0xffff; break;
      case 'R': color = 0xf800; break;
      case 'F': color = 0xfdb0; break;
      case 'G': color = 0x05a0; break;
      case 'K': color = 0x4208; break;
      case 'Y': color = 0xff40; break;
      case 'H': color = 0xffff; break;
      default: continue;
    }
    for (int dy = 0; dy < scale; ++dy) for (int dx = 0; dx < scale; ++dx)
      pixel(left + x * scale + dx, scale + y * scale + dy, color);
  }
}

template<class Pixel>
void drawChristmasOwl(uint32_t elapsed, int width, int height, int perchX, int perchY,
                      bool fromRight, Pixel pixel) {
  constexpr uint32_t LandMs = 1550, LeaveMs = 3400;
  const int scale = height >= 64 ? 2 : 1;
  const int start = fromRight ? width + 10 * scale : -10 * scale;
  const int finish = fromRight ? -10 * scale : width + 10 * scale;
  const int flightY = 3 * scale;
  const int restingY = perchY - 8 * scale;
  const bool perched = elapsed >= LandMs && elapsed < LeaveMs;
  int x = perchX, top = restingY;
  if (elapsed < LandMs) {
    x = start + (perchX - start) * int(elapsed) / int(LandMs);
    top = flightY + (restingY - flightY) * int(elapsed) / int(LandMs);
  } else if (elapsed >= LeaveMs) {
    const int departure = int(elapsed - LeaveMs);
    const int duration = int(UnicornDurationMs - LeaveMs);
    x += (finish - perchX) * departure / duration;
    top += (flightY - restingY) * departure / duration;
  }
  static const char *const body[] = {
    "...B...B...", "...BBBBB...", "..BWKWKWB..", "..BWYWYWB..",
    "...BBAAB...", "...BAAAB...", "....BAB....", "....T.T....",
  };
  static const char *const wings[][4] = {
    {"BB.......BB", "BBB.....BBB", ".BBB...BBB.", "..BBB.BBB.."},
    {"..BBB.BBB..", ".BBB...BBB.", "BBB.....BBB", "BB.......BB"},
  };
  const auto paint = [&](int col, int row, uint16_t color) {
    for (int dy = 0; dy < scale; ++dy) for (int dx = 0; dx < scale; ++dx)
      pixel(x + (col - 5) * scale + dx, top + row * scale + dy, color);
  };
  if (!perched) {
    const bool wingsUp = (elapsed / 130U) % 2U == 0;
    for (int row = 0; row < 4; ++row) for (int col = 0; col < 11; ++col)
      if (wings[wingsUp ? 0 : 1][row][col] == 'B')
        paint(col, row + (wingsUp ? 1 : 4), 0x9a66);
  }
  const bool blink = elapsed >= 2320U && elapsed < 2540U;
  for (int row = 0; row < 8; ++row) for (int col = 0; col < 11; ++col) {
    uint16_t color;
    switch (body[row][col]) {
      case 'B': color = 0x9a66; break;
      case 'A': color = 0xcd32; break;
      case 'W': color = 0xffd6; break;
      case 'K': color = blink ? 0x9a66 : 0x2108; break;
      case 'Y': color = blink ? 0x9a66 : 0xfec0; break;
      case 'T': color = 0xfd20; break;
      default: continue;
    }
    paint(col, row, color);
  }
}

template<class Pixel, class Surface>
void drawBlueElephant(uint32_t elapsed, int width, int height, Pixel pixel, Surface surfaceAt) {
  const int scale = height >= 64 ? 2 : 1;
  constexpr uint32_t PauseAt = 2200U, PauseDuration = 650U;
  const bool pause = scale == 2 && elapsed >= PauseAt && elapsed < PauseAt + PauseDuration;
  uint32_t walk = elapsed;
  if (scale == 2 && elapsed >= PauseAt)
    walk = pause ? PauseAt : elapsed - PauseDuration;
  const uint32_t travel = UnicornDurationMs - (scale == 2 ? PauseDuration : 0U);
  const int left = int(walk * uint32_t(width + 40 * scale) / travel) - 20 * scale;
  const bool firstStep = (walk / 180U) % 2U == 0;
  const int top = surfaceAt(left + 8 * scale) - 10 * scale;
  static const char *const body[] = {
    ".........BBB.......",
    "........BBBBB.....B",
    "...BBBBBBBBBBB....B",
    "..BBBBBBBBBWBX...BB",
    ".BBBBBBBBBBBBBBBBB.",
    "VBBBBBBBBBBBBB.....",
    "..BBBBBBBBBBB......",
  };
  static const char *const ears[][4] = {
    {"EEE.", "EEEL", ".EEL", "..L."},
    {"..L.", ".EEL", "EEEL", "EEE."},
  };
  const auto paint = [&](int x, int y, uint16_t color) {
    for (int dy = 0; dy < scale; ++dy) for (int dx = 0; dx < scale; ++dx)
      pixel(left + x * scale + dx, top + y * scale + dy, color);
  };
  const bool wave = pause;
  for (int y = 0; y < 7; ++y) for (int x = 0; body[y][x]; ++x) {
    uint16_t color;
    switch (body[y][x]) {
      case 'B': color = 0x24bf; break;
      case 'W': color = 0xffff; break;
      case 'X': color = 0x2108; break;
      case 'V': color = 0xe9bf; break;
      default: continue;
    }
    const int trunkLift = wave && x > 14 ? (x >= 17 ? 2 : 1) : 0;
    paint(x, y - trunkLift, color);
  }
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
    const char cell = ears[firstStep ? 0 : 1][y][x];
    if (cell != '.') paint(6 + x, y + (firstStep ? 1 : 2), cell == 'E' ? 0x559f : 0x9dff);
  }
  // Both near feet touch the local snow surface. The other pair swings forward.
  static const int feet[][4] = {{2, 6, 9, 12}, {4, 7, 8, 10}};
  const auto &pose = feet[firstStep ? 0 : 1];
  for (int leg = 0; leg < 4; ++leg) {
    const bool lifted = !pause && (leg % 2 == (firstStep ? 1 : 0));
    const int foot = left + pose[leg] * scale;
    const int bottom = surfaceAt(foot) - (lifted ? scale : 0);
    for (int y = top + 6 * scale; y < bottom; ++y)
      for (int dx = 0; dx < scale; ++dx)
        pixel(foot + dx, y, y >= bottom - scale ? 0x19b7 : 0x24bf);
  }

}

constexpr uint32_t GiraffePauseAtMs = 2500U;
constexpr uint32_t GiraffePauseMs = 850U;

template<class Pixel, class Surface>
void drawGiraffe(uint32_t elapsed, int width, int height, Pixel pixel, Surface surfaceAt) {
  const int scale = height >= 64 ? 2 : 1;
  const bool paused = elapsed >= GiraffePauseAtMs && elapsed < GiraffePauseAtMs + GiraffePauseMs;
  uint32_t gait = elapsed;
  if (elapsed >= GiraffePauseAtMs) gait = paused ? GiraffePauseAtMs : elapsed - GiraffePauseMs;
  const int left = int(gait * uint32_t(width + 44 * scale) / UnicornDurationMs) - 22 * scale;
  const int top = surfaceAt(left + 8 * scale) - 22 * scale;
  const bool step = (gait / 240U) % 2U == 0;
  constexpr uint16_t coat = 0xff25, spots = 0x8a40, hoof = 0x4208, eye = 0x2108;
  const auto paint = [&](int x, int y, uint16_t color) {
    for (int dy = 0; dy < scale; ++dy) for (int dx = 0; dx < scale; ++dx)
      pixel(left + x * scale + dx, top + y * scale + dy, color);
  };
  static const char trunk[][18] = {
    "..........YYY....", "..........YYY....", "..........YBB....",
    "..........YBB....", "..........YYY....", ".........YYY.....",
    ".........YYB.....", ".........YYY.....", "........YYYY.....",
    "...YYYYYYYY......", "..YBBYYBBYY......", "..YBBYYYBBY......", "...YYYYYYY.......",
  };
  for (int y = 0; y < 13; ++y) for (int x = 0; x < 17; ++x) {
    if (trunk[y][x] == 'Y') paint(x, y + 4, coat);
    if (trunk[y][x] == 'B') paint(x, y + 4, spots);
  }
  if (scale == 2) {
    // Offset a few edges at native pixel resolution on the larger matrix.
    pixel(left + 8 * scale - 1, top + 14 * scale, spots);
    pixel(left + 5 * scale, top + 15 * scale + 1, spots);
    pixel(left + 11 * scale - 1, top + 7 * scale, spots);
  }
  static const char profile[][8] = {".H.H...", "EYYYY..", ".YYKYYY", "..YYYYY"};
  static const char front[][8] = {".H...H.", "EYYYYYE", ".YKYKY.", "..YYY.."};
  const auto &head = paused ? front : profile;
  const bool earsUp = paused && ((elapsed - GiraffePauseAtMs) / 170U) % 2U == 0;
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 7; ++x) {
    switch (head[y][x]) {
      case 'H': paint(9+x, y, spots); break;
      case 'Y': paint(9+x, y, coat); break;
      case 'K': paint(9+x, y, eye); break;
      case 'E': paint(9+x, y - (earsUp ? 1 : 0), coat); break;
      default: break;
    }
  }
  if (scale == 2) {
    paint(1, step ? 14 : 15, spots);
    paint(0, step ? 15 : 16, hoof);
  }
  static const int hips[] = {3, 5, 8, 10};
  for (int leg = 0; leg < 4; ++leg) {
    const bool lifted = !paused && (leg % 2 == (step ? 1 : 0));
    const int foot = hips[leg] + (lifted ? (leg < 2 ? -1 : 1) : 0);
    const int bottom = surfaceAt(left + foot * scale) - (lifted ? scale : 0);
    const int start = top + 16 * scale;
    for (int y = start; y < bottom; ++y) for (int dx = 0; dx < scale; ++dx) {
      const int x = y < start + scale ? hips[leg] : foot;
      pixel(left + x * scale + dx, y, y >= bottom - scale ? hoof : coat);
    }
  }
}

template<class Pixel>
void visitorPixel(int left, int top, int scale, int x, int y, uint16_t color, Pixel pixel) {
  for (int dy = 0; dy < scale; ++dy)
    for (int dx = 0; dx < scale; ++dx)
      pixel(left + x * scale + dx, top + y * scale + dy, color);
}

template<std::size_t N, class Paint>
void visitorSprite(const char *const (&rows)[N], const char *symbols,
                   const uint16_t *palette, Paint paint) {
  for (std::size_t y = 0; y < N; ++y) {
    for (int x = 0; rows[y][x]; ++x) {
      for (int i = 0; symbols[i]; ++i) {
        if (rows[y][x] == symbols[i]) {
          paint(x, y, palette[i]);
          break;
        }
      }
    }
  }
}

template<class Pixel, class Surface>
void drawExcavator(uint32_t elapsed, int width, int height, Pixel pixel, Surface surfaceAt) {
  const int scale = height >= 64 ? 2 : 1;
  const int left = int(elapsed * (width + 26 * scale) / UnicornDurationMs) - 25 * scale;
  const int top = surfaceAt(left + 7 * scale) - 12 * scale;
  const auto paint = [&](int x, int y, uint16_t c) { visitorPixel(left, top, scale, x, y, c, pixel); };
  static const char *const body[] = {
    ".......YYYY", ".......YCCY", "......YYCCY", "..YYYYYYYYYY",
    ".YYYYYYYYYYY", ".YOOOOOOOOY", "...DDDDDD", "..DDDDDDDDDD",
    ".DDDDDDDDDDDD", "..DDDDDDDDDD"
  };
  static const uint16_t colors[] = {0xfe00, 0x05df, 0xde21, 0x52aa};
  visitorSprite(body, "YCOD", colors, [&](int x, int y, uint16_t c) { paint(x, y + 2, c); });
  const bool raised = (elapsed / 310U) % 2U;
  for (int x = 11; x <= 17; ++x) {
    const int y = 5 - (x - 11) / 2;
    paint(x, y, colors[0]);
    paint(x, y + 1, colors[2]);
  }
  for (int x = 17; x <= 21; ++x) paint(x, 2 + x - 17 - raised, colors[0]);
  for (int x = 21; x <= 24; ++x) paint(x, 8 - raised, colors[0]);
  for (int x = 22; x <= 24; ++x) paint(x, 9 - raised, colors[2]);
  paint(24, 7 - raised, colors[0]);
  for (int x = 2; x < 12; ++x)
    if ((x + elapsed / 90U) % 3U == 0) paint(x, 10, 0xbdf7);
}

constexpr uint32_t HorsePauseAtMs = 2300, HorsePauseMs = 650;
template<class Pixel, class Surface>
void drawHorse(uint32_t elapsed, int width, int height, Pixel pixel, Surface surfaceAt) {
  const int scale = height >= 64 ? 2 : 1;
  const bool paused = scale == 2 && elapsed >= HorsePauseAtMs && elapsed < HorsePauseAtMs + HorsePauseMs;
  uint32_t gait = elapsed;
  if (scale == 2 && elapsed >= HorsePauseAtMs) gait = paused ? HorsePauseAtMs : elapsed - HorsePauseMs;
  const uint32_t travel = UnicornDurationMs - (scale == 2 ? HorsePauseMs : 0U);
  const int left = int(gait * (width + 26 * scale) / travel) - 25 * scale;
  const int top = surfaceAt(left + 10 * scale) - 16 * scale;
  const auto paint = [&](int x, int y, uint16_t c) { visitorPixel(left, top, scale, x, y, c, pixel); };
  // Broad hindquarters, a sloping mane and a narrow, projecting muzzle.
  static const char *const body[] = {
    "...............MM", "..............MBBB", ".............MBBBB",
    "....BBBBBBBBBMBBBB", "...BBBBBBBBBBBBBBB", "..MBBBBBBBBBBBBBB",
    "..MBBBBBBBBBBBBB", ".MM.BBBBBBBBBBB"
  };
  static const char *const head[] = {
    "..M.B", ".MMBB", "MBBEBB", "MBBBBBB", "MBBB.LN", ".BB..LL"
  };
  static const uint16_t colors[] = {0xb341, 0x5941, 0xffff, 0xe528, 0x4208};
  visitorSprite(body, "BME", colors, [&](int x, int y, uint16_t c) { paint(x, y + 4, c); });
  visitorSprite(head, "BMELN", colors, [&](int x, int y, uint16_t c) {
    paint(x + 15, y + (paused ? 0 : 1), c);
  });

  // Diagonal pairs alternate, with the lifted hooves above the snow.
  const bool step = (gait / 160U) % 2U;
  const int legs[] = {5, 8, 12, 15};
  for (int i = 0; i < 4; ++i) {
    const int x = legs[i];
    const bool lifted = !paused && (step == (i == 0 || i == 3));
    const int stride = paused ? 0 : (lifted ? 1 : -1);
    const int hoofY = lifted ? 14 : 15;
    paint(x, 11, colors[0]);
    paint(x, 12, colors[i % 2]);
    for (int y = 13; y < hoofY; ++y) paint(x + stride, y, colors[i % 2]);
    paint(x + stride, hoofY, colors[4]);
    paint(x + stride + 1, hoofY, colors[4]);
  }

  // The tail hangs below the rump and swings close to the hind legs.
  paint(1, 11, colors[1]);
  paint(step ? 0 : 1, 12, colors[1]);
  paint(step ? 0 : 2, 13, colors[1]);
  paint(step ? 0 : 2, 14, colors[1]);
}

constexpr uint32_t HelicopterDurationMs = 5600, HelicopterDeliveryMs = 2700;
inline int helicopterGiftX(int width, int height) {
  return width / 3 + (height >= 64 ? 12 : 6);
}

template<class Pixel, class Surface>
void drawHelicopter(uint32_t elapsed, int width, int height, Pixel pixel, Surface surfaceAt) {
  const int scale = height >= 64 ? 2 : 1;
  const int landing = width / 3;
  constexpr uint32_t ApproachEnd = 1400, Land = 2300, Lift = 3400, ClimbEnd = 4200;
  int center = landing;
  int lift = 0;
  if (elapsed < ApproachEnd) {
    center = -16 * scale + int(elapsed * (landing + 16 * scale) / ApproachEnd);
    lift = 11 * scale;
  } else if (elapsed < Land) {
    lift = int((Land - elapsed) * 11 * scale / (Land - ApproachEnd));
  } else if (elapsed >= ClimbEnd) {
    center += int((elapsed - ClimbEnd) * (width + 16 * scale - landing) / (HelicopterDurationMs - ClimbEnd));
    lift = 11 * scale;
  } else if (elapsed >= Lift) {
    lift = int((elapsed - Lift) * 11 * scale / (ClimbEnd - Lift));
  }
  const int top = surfaceAt(center) - 10 * scale - lift;
  const auto paint = [&](int x, int y, uint16_t c) { visitorPixel(center - 10 * scale, top, scale, x, y, c, pixel); };
  static const char *const body[] = {
    ".........R", "........RRR", "T......RRRCCC", "TRRRRRRRRRCCCR",
    "T......RRRRRRR", "........WWWWW", ".........W.W", "........WWWWW"
  };
  static const uint16_t colors[] = {0xfb00, 0x05ff, 0xe71c, 0xfda0};
  visitorSprite(body, "RCWT", colors, [&](int x, int y, uint16_t c) { paint(x, y + 2, c); });
  const int rotor = (elapsed / 80U) % 2U ? 5 : 8;
  for (int x = 9 - rotor; x <= 9 + rotor; ++x) paint(x, 0, colors[2]);
  paint(9, 1, colors[2]);
}

constexpr uint32_t AngelDurationMs = 5600, AngelHoverAtMs = 2400, AngelHoverMs = 950;

template<class Pixel>
void drawAngel(uint32_t elapsed, int width, int height, bool fromRight, Pixel pixel) {
  const bool large = height >= 64;
  const uint32_t pause = large ? AngelHoverMs : 0;
  const bool hovering = large && elapsed >= AngelHoverAtMs && elapsed < AngelHoverAtMs + pause;
  const uint32_t travel = AngelDurationMs - pause;
  const uint32_t flight = elapsed < AngelHoverAtMs ? elapsed :
      hovering ? AngelHoverAtMs : elapsed - pause;
  const int tree = (width * 618 + 500) / 1000;
  const int perch = fromRight ? width - 1 - tree : tree;
  const int center = flight < AngelHoverAtMs
      ? -14 + int(flight * (perch + 14) / AngelHoverAtMs)
      : perch + int((flight - AngelHoverAtMs) * (width + 14 - perch) / (travel - AngelHoverAtMs));
  const int top = (large ? 1 : 2) + (!hovering && (elapsed / 240U) % 2U);
  const auto paint = [&](int x, int y, uint16_t color) { pixel(center + x, top + y, color); };
  constexpr uint16_t halo = 0xffc2, skin = 0xfd69, robe = 0xffff, shade = 0xb69f;
  constexpr uint16_t feather = 0xe7bf, wingShadow = 0x7d9f;

  // Flapping feathers have two silhouettes and a contrasting lower edge.
  const bool wingUp = (elapsed / 180U) % 2U == 0;
  const int span = large ? 11 : 8;
  constexpr int sides[] = {-1, 1};
  for (int side : sides) {
    for (int x = 2; x <= span; ++x) {
      const int rise = (x - 2) / 2;
      const int y = wingUp ? 6 - rise : 5 + rise;
      paint(side * x, y, feather);
      if (x < span) paint(side * x, y + 1, feather);
      if (x < span - 1) paint(side * x, y + 2, wingShadow);
    }
  }

  for (int x = -2; x <= 2; ++x) paint(x, 0, halo);
  paint(-3, 1, halo);
  paint(3, 1, halo);
  for (int x = -1; x <= 1; ++x) {
    paint(x, 3, skin);
    paint(x, 4, skin);
  }
  for (int y = 5; y <= 10; ++y) {
    const int half = 1 + (y - 5) / 2;
    for (int x = -half; x <= half; ++x)
      paint(x, y, x == -half && y > 6 ? shade : robe);
  }
  paint(2, 6, robe);
  paint(3, hovering ? 5 : 6, robe);
  paint(4, hovering ? 3 + int((elapsed / 180U) % 2U) : 6, skin);
  if (hovering) {
    const int fall = int((elapsed - AngelHoverAtMs) / 150U);
    for (int i = 0; i < 4; ++i) {
      const int y = fall - i;
      if (y >= 0) paint(i * 3 - 4, 12 + y, i % 2 == 0 ? halo : 0xfde0);
    }
  }
}

enum class Figure : uint8_t {
  None, Santa, Airplane, Pterosaur, Unicorn, Penguin, Snowman, StarRider, Owl, Elephant, Giraffe, Excavator, Helicopter, Horse, Angel, Count
};

constexpr Figure SurpriseOrder[] = {
  Figure::Penguin, Figure::Snowman, Figure::StarRider, Figure::Owl,
  Figure::Elephant, Figure::Giraffe, Figure::Excavator, Figure::Horse, Figure::Angel,
  Figure::Penguin, Figure::Snowman, Figure::StarRider, Figure::Owl,
  Figure::Elephant, Figure::Giraffe, Figure::Excavator, Figure::Helicopter, Figure::Horse, Figure::Angel
};
constexpr uint8_t SurpriseCount = sizeof(SurpriseOrder) / sizeof(*SurpriseOrder);

inline uint32_t figureDuration(Figure figure) {
  if (figure == Figure::Angel) return AngelDurationMs;
  if (figure == Figure::Helicopter) return HelicopterDurationMs;
  if (figure == Figure::Giraffe) return UnicornDurationMs + GiraffePauseMs;
  if (figure == Figure::Penguin) return PenguinDurationMs;
  return figure == Figure::Santa || figure == Figure::Airplane || figure == Figure::Pterosaur
      ? 9000U : UnicornDurationMs;
}

class Animation {
 public:
  void reset() { active_ = false; }
  template<class Pixel>
  void draw(uint32_t now, int width, int height, Pixel pixel, bool pterosaur = false, uint32_t entropy = 0, bool unicorn = false,
            Figure preview = Figure::None, uint32_t previewElapsed = 0, bool previewFromRight = false) {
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
    gift_.advance(elapsed, width, height, snow_);
    helicopterGift_.advance(elapsed, width, height, snow_);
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
    if (preview != Figure::None) {
      snow_.draw(width, height, dot);
      if (previewElapsed < figureDuration(preview)) {
        if (preview == Figure::Helicopter && previewElapsed >= HelicopterDeliveryMs) {
          ChristmasGift package;
          const int x = helicopterGiftX(width, height);
          package.place(previewFromRight ? width - 1 - x : x);
          package.draw(width, height, snow_, dot);
        }
        drawFigure(preview, previewElapsed, width, height, previewFromRight, dot);
      }
      return;
    }
    const bool santa = phase_ < 9000U;
    const bool airplane = phase_ >= 15000U && phase_ < 24000U;
    const bool flyingPterosaur = pterosaur && phase_ >= 30000U && phase_ < 39000U;
    const bool unicornWindow = (phase_ >= 9000U && phase_ <= 15000U - UnicornDurationMs) ||
        (phase_ >= 24000U && phase_ <= 30000U - UnicornDurationMs) ||
        (pterosaur && phase_ >= 39000U && phase_ <= 45000U - UnicornDurationMs);
    const uint32_t unicornElapsed = unicorn_.advance(unicorn, continuous,
        unicornWindow && !surprise_.active(), elapsed, entropy);
    // Reserve the first gap for the snowplow, and avoid overlapping sky visitors.
    const uint8_t surpriseSlot = surprise_.active() ? surpriseIndex_ : (surpriseIndex_ + 1) % SurpriseCount;
    const auto surpriseFigure = SurpriseOrder[surpriseSlot];
    const uint32_t surpriseDuration = figureDuration(surpriseFigure);
    const bool surpriseWindow = (phase_ >= 24000U && phase_ <= 30000U - surpriseDuration) ||
        (pterosaur && phase_ >= 39000U && phase_ <= 45000U - surpriseDuration);
    const uint32_t surpriseElapsed = surprise_.advance(true, continuous,
        surpriseWindow && !unicorn_.active(), elapsed, snowHash(entropy), surpriseDuration);
    const Visitor visitor = unicorn_.active() ? Visitor::Unicorn :
        surprise_.active() ? Visitor::Surprise :
        santa ? Visitor::Santa : airplane ? Visitor::Airplane :
        flyingPterosaur ? Visitor::Pterosaur : Visitor::None;
    if (!continuous || visitor != visitor_) {
      fromRight_ = (entropy & 2U) != 0;
      giftDropPhase_ = visitor == Visitor::Santa && !gift_.present() && (entropy & 12U) == 4U
          ? uint16_t(2800U + (entropy >> 4) % 2501U) : NoGiftDrop;
      if (visitor == Visitor::Surprise) {
        surpriseIndex_ = surpriseSlot;
        helicopterDelivered_ = false;
      }
      visitor_ = visitor;
    }
    if (visitor == Visitor::Santa && phase_ >= giftDropPhase_) {
      gift_.drop(phase_, width, height, fromRight_);
      giftDropPhase_ = NoGiftDrop;
    }
    if (visitor == Visitor::Surprise && surpriseFigure == Figure::Helicopter &&
        !helicopterDelivered_ && surpriseElapsed >= HelicopterDeliveryMs) {
      const int x = helicopterGiftX(width, height);
      helicopterGift_.place(fromRight_ ? width - 1 - x : x);
      helicopterDelivered_ = true;
    }
    snow_.draw(width, height, dot);
    helicopterGift_.draw(width, height, snow_, dot);
    gift_.draw(width, height, snow_, dot);
    switch (visitor) {
      case Visitor::Santa: drawFigure(Figure::Santa, phase_, width, height, fromRight_, dot); break;
      case Visitor::Airplane: drawFigure(Figure::Airplane, phase_ - 15000U, width, height, fromRight_, dot); break;
      case Visitor::Pterosaur: drawFigure(Figure::Pterosaur, phase_ - 30000U, width, height, fromRight_, dot); break;
      case Visitor::Unicorn: drawFigure(Figure::Unicorn, unicornElapsed, width, height, fromRight_, dot); break;
      case Visitor::Surprise:
        drawFigure(SurpriseOrder[surpriseIndex_],
                   surpriseElapsed, width, height, fromRight_, dot);
        break;
      case Visitor::None: break;
    }
  }
 private:
  template<class Pixel>
  void drawFigure(Figure figure, uint32_t elapsed, int width, int height, bool fromRight, Pixel dot) {
    const auto movingDot = [&](int x, int y, uint16_t color) {
      dot(fromRight ? width - 1 - x : x, y, color);
    };
    const auto surfaceAt = [&](int x) {
      return height - 2 - snow_.depth(fromRight ? width - 1 - x : x);
    };
    switch (figure) {
      case Figure::Santa: drawSanta(elapsed, width, height, movingDot); break;
      case Figure::Airplane: drawAirplane(elapsed, width, height, movingDot); break;
      case Figure::Pterosaur: drawPterosaur(elapsed, width, height, movingDot); break;
      case Figure::Unicorn: drawUnicorn(elapsed, width, height, movingDot); break;
      case Figure::Penguin: drawPenguin(elapsed, width, height, movingDot, surfaceAt); break;
      case Figure::Snowman: drawSnowman(elapsed, width, height, movingDot); break;
      case Figure::StarRider: drawStarRider(elapsed, width, height, movingDot); break;
      case Figure::Owl: {
        const int branchOffset = height >= 64 ? 10 : 5;
        const int cx = (width * 618 + 500) / 1000;
        const int perchX = cx + (fromRight ? branchOffset : -branchOffset);
        drawChristmasOwl(elapsed, width, height, perchX, height >= 64 ? 37 : 18, fromRight, dot);
        break;
      }
      case Figure::Elephant:
        drawBlueElephant(elapsed, width, height, movingDot, surfaceAt);
        break;
      case Figure::Giraffe: drawGiraffe(elapsed, width, height, movingDot, surfaceAt); break;
      case Figure::Excavator: drawExcavator(elapsed, width, height, movingDot, surfaceAt); break;
      case Figure::Helicopter: drawHelicopter(elapsed, width, height, movingDot, surfaceAt); break;
      case Figure::Horse: drawHorse(elapsed, width, height, movingDot, surfaceAt); break;
      case Figure::Angel: drawAngel(elapsed, width, height, fromRight, movingDot); break;
      case Figure::Count:
      case Figure::None: break;
    }
  }
  static constexpr uint16_t NoGiftDrop = 0xffffU;
  GroundSnow snow_;
  ChristmasGift gift_, helicopterGift_;
  bool helicopterDelivered_ = false;
  uint16_t giftDropPhase_ = NoGiftDrop;
  enum class Visitor : uint8_t { None, Santa, Airplane, Pterosaur, Unicorn, Surprise };
  TimedVisitor unicorn_, surprise_;
  Visitor visitor_ = Visitor::None;
  uint8_t surpriseIndex_ = SurpriseCount - 1;
  bool fromRight_ = false;
  uint64_t snowMs_ = 0;
  uint32_t last_ = 0, phase_ = 0;
  bool active_ = false, pterosaur_ = false;
};
} // namespace ChristmasIdle
