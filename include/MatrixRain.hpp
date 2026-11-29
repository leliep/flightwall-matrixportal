#pragma once
#include <stdint.h>

// Fixed storage, no framebuffer or heap allocations. Independent 3x5 glyph streams.
namespace MatrixRain {
class Animation {
 public:
  void reset() { active_ = false; }
  template<class Pixel>
  void draw(uint32_t now, int width, int height, Pixel pixel) {
    if (!active_ || uint32_t(now - last_) > 250) {
      for (unsigned i = 0; i < 26; ++i) {
        columns_[i] = {uint16_t(random() % (height + 30)),
                       uint16_t(80 + random() % 121), 0,
                       uint8_t(3 + random() % (height == 64 ? 6 : 3)),
                       uint8_t(random())};
      }
      active_ = true;
      last_ = now;
    }
    const uint32_t elapsed = now - last_;
    last_ = now;
    static const uint16_t glyphs[] = {
        0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,
        0x7bef,0x7bcf,0x2bed,0x6bae,0x7927,0x6b6e,0x79e7,0x79e4};
    for (int col = 0; col * 5 + 3 <= width && col < 26; ++col) {
      Column &c = columns_[col];
      c.remainder += elapsed;
      while (c.remainder >= c.period) {
        c.remainder -= c.period;
        if (++c.head >= height + c.length * 6) {
          c.head = 0; c.seed = uint8_t(random());
        }
      }
      for (int age = 0; age < c.length; ++age) {
        const int y = int(c.head) - age * 6;
        const uint16_t glyph = glyphs[(c.seed + (c.head / 6) - age) & 15];
        const uint16_t color = age == 0 ? 0xaff5 :
            age < c.length / 2 ? 0x07e0 : age < c.length - 1 ? 0x0380 : 0x0120;
        for (int row = 0; row < 5; ++row)
          for (int x = 0; x < 3; ++x)
            if (y + row >= 0 && y + row < height &&
                (glyph & (1U << (14 - row * 3 - x))))
              pixel(col * 5 + x, y + row, color);
      }
    }
  }
 private:
  struct Column { uint16_t head, period, remainder; uint8_t length, seed; };
  Column columns_[26]{};
  uint32_t last_ = 0, random_ = 0x6d617472;
  bool active_ = false;
  uint32_t random() {
    random_ ^= random_ << 13; random_ ^= random_ >> 17; random_ ^= random_ << 5;
    return random_;
  }
};
} // namespace MatrixRain
