#pragma once

#include <cstdint>

namespace QuietMatrix {
inline uint16_t limitPixel(uint16_t pixel, uint16_t limit) {
  constexpr uint16_t red = 0xf800, green = 0x07e0, blue = 0x001f;
  const uint16_t r = ((pixel & red) > (limit & red) ? limit : pixel) & red;
  const uint16_t g = ((pixel & green) > (limit & green) ? limit : pixel) & green;
  const uint16_t b = ((pixel & blue) > (limit & blue) ? limit : pixel) & blue;
  return r | g | b;
}
}
