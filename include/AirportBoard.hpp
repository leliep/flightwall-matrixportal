#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <ctime>

namespace AirportBoard {
constexpr uint32_t Enabled = 1u << 31;
constexpr uint32_t DefaultCode = ('D' << 16) | ('U' << 8) | 'S';

inline uint32_t packCode(const char *text, size_t length) {
  if (!text || length < 3 || length > 4) return 0;
  uint32_t code = 0;
  for (size_t i = 0; i < length; ++i) {
    char c = text[i];
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if (!(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9')) return 0;
    code = (code << 8) | static_cast<uint8_t>(c);
  }
  return code;
}

inline uint32_t packCode(const char *text) {
  return text ? packCode(text, std::strlen(text)) : 0;
}

inline void unpackCode(uint32_t code, char (&text)[5]) {
  code &= ~Enabled;
  const int length = code >> 24 ? 4 : 3;
  text[length] = '\0';
  for (int i = length - 1; i >= 0; --i) {
    text[i] = static_cast<char>(code & 0xff);
    code >>= 8;
  }
}

// A leaf turns around the horizontal hinge. The other half stays readable.
constexpr uint32_t HalfFlipMs = 260;
constexpr uint32_t RowDelayMs = 75;
constexpr uint32_t CellDelayMs = 12;
constexpr uint32_t FlipMs = 2 * HalfFlipMs + 2 * RowDelayMs + 8 * CellDelayMs;

struct LeafPixel {
  int sourceY;
  bool incoming;
};

inline LeafPixel leafPixel(int y, int height, int32_t elapsed) {
  if (elapsed < 0) return {y, false};
  if (elapsed >= 2 * HalfFlipMs) return {y, true};
  const int hinge = height / 2;
  const bool incoming = elapsed >= HalfFlipMs;
  if ((!incoming && y >= hinge) || (incoming && y < hinge)) return {y, incoming};
  const int span = incoming ? height - hinge : hinge;
  const int phase = incoming ? elapsed - HalfFlipMs : HalfFlipMs - elapsed;
  const int visible = span * phase / HalfFlipMs;
  const int distance = incoming ? y - hinge : hinge - y - 1;
  if (distance >= visible) return {-1, incoming};
  const int sourceDistance = distance * span / visible;
  return {incoming ? hinge + sourceDistance : hinge - sourceDistance - 1, incoming};
}

struct Row {
  time_t seen;
  char callsign[9]{};
  char remote[5]{};
  bool arrival;
};

struct Rows {
  static constexpr size_t Capacity = 6;
  Row entries[Capacity]{};
  size_t count = 0;

  void insert(time_t seen, const char *flight, uint32_t remote, bool arrival) {
    size_t index = 0;
    while (index < count && entries[index].seen >= seen) ++index;
    if (index == Capacity) return;
    if (count < Capacity) ++count;
    for (size_t i = count - 1; i > index; --i) entries[i] = entries[i - 1];
    Row &row = entries[index];
    row.seen = seen;
    std::snprintf(row.callsign, sizeof(row.callsign), "%.8s", flight);
    unpackCode(remote, row.remote);
    row.arrival = arrival;
  }

  void observe(uint32_t airport, time_t seen, const char *flight, const char *route) {
    if (!*flight) return;
    uint32_t previous = 0;
    while (*route) {
      const char *end = std::strchr(route, '-');
      const uint32_t current = packCode(route, end ? end - route : std::strlen(route));
      if (previous && current && previous != current) {
        if (previous == airport) insert(seen, flight, current, false);
        if (current == airport) insert(seen, flight, previous, true);
      }
      if (!end) break;
      previous = current;
      route = end + 1;
    }
  }
};
}
