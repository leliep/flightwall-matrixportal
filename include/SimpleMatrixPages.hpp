#pragma once
#include <cstdint>
#include <cstring>
namespace SimpleMatrixPages {
inline bool parse(const char *text, bool &simple) {
  if (!text) return false;
  if (!std::strcmp(text, "classic")) { simple=false; return true; }
  if (!std::strcmp(text, "simple")) { simple=true; return true; }
  return false;
}
// Display-thread state only. Explicit activation handles millis wrap, including zero.
struct Cycle {
  uint32_t started=0;
  uint8_t page=0;
  bool active=false;
  void reset() { active=false; page=0; }
  bool update(uint32_t now, uint32_t duration, bool newAircraft=false) {
    if (!active || newAircraft) { active=true; page=0; started=now; return true; }
    if (uint32_t(now-started)<duration) return false;
    page=(page+1)%3; started=now; return true;
  }
};
}
