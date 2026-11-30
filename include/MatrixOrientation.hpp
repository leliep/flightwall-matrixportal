#pragma once
#include <cstddef>
#include <cstdint>
#include <utility>

namespace MatrixOrientation {
// Reverse only the usable rectangle. Physical excluded columns stay in place.
// Applying twice restores the logical drawing canvas, with no second buffer.
inline void rotate180(uint16_t *pixels, size_t stride, size_t width, size_t height) {
  if (!pixels || !width || width > stride) return;
  for (size_t y = 0; y < height / 2; ++y)
    for (size_t x = 0; x < width; ++x)
      std::swap(pixels[y * stride + x],
                pixels[(height - 1 - y) * stride + width - 1 - x]);
  if (height & 1)
    for (size_t x = 0; x < width / 2; ++x)
      std::swap(pixels[(height / 2) * stride + x],
                pixels[(height / 2) * stride + width - 1 - x]);
}
} // namespace MatrixOrientation
