#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstring>

namespace IdleRadarLabels {
constexpr uint8_t Footer = 0, Sidebar = 1;
inline const char* layoutName(uint8_t value) { return value == Sidebar ? "sidebar" : "footer"; }
inline bool parseLayout(const char* text, uint8_t& value) {
  if (!text) return false;
  if (!std::strcmp(text, "footer")) value = Footer;
  else if (!std::strcmp(text, "sidebar")) value = Sidebar;
  else return false;
  return true;
}
constexpr size_t NameCapacity = 11;
constexpr uint32_t HoldMs = 3000;
inline void copyName(char *out, const char *source) {
  size_t used = 0;
  if (source) for (; *source && used + 1 < NameCapacity; ++source) {
    char c = *source;
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') out[used++] = c;
  }
  while (used < NameCapacity) out[used++] = 0;
}
inline int textWidth(const char *text) {
  size_t n = 0;
  while (n + 1 < NameCapacity && text[n]) ++n;
  return n ? int(n * 6 - 1) : 0;
}
constexpr int SidebarWidth = 49;
constexpr uint8_t SidebarRows = 4;
// 8 classic-font characters fit in 47 pixels; mark longer labels explicitly.
inline void sidebarName(char (&out)[9], const char* name) {
  size_t n=0;while(n+1<NameCapacity && name[n])++n;
  const size_t copied=n>8?7:n;
  for(size_t i=0;i<copied;++i)out[i]=name[i];
  if(n>8){out[7]='.';out[8]=0;}else out[copied]=0;
}
// Keep the focus on an identity across reordered or refreshed radar snapshots.
class Rotation {
 public:
  void reset() { active_ = false; }
  template<class Identity>
  uint8_t select(uint32_t now, uint8_t count, Identity identity) {
    if (!count) { reset(); return 0; }
    uint8_t focus = 0;
    bool found = false;
    if (active_ && uint32_t(now - last_) <= 750) {
      for (uint8_t i = 0; i < count; ++i)
        if (identity(i) == identity_) { focus = i; found = true; break; }
      if (!found) {
        for (uint8_t i = 0; i < count; ++i)
          if (identity(i) > identity_) { focus = i; break; }
      }
      if (found && uint32_t(now - since_) >= HoldMs) {
        focus = uint8_t((focus + 1) % count); found = false;
      }
    }
    if (!found) since_ = now;
    last_ = now; identity_ = identity(focus); active_ = true;
    return focus;
  }
 private:
  uint64_t identity_ = 0;
  uint32_t since_ = 0, last_ = 0;
  bool active_ = false;
};
struct Page { uint8_t first, end; };
template<class Measure>
Page pageFor(uint8_t count, uint8_t focus, int width, Measure measure) {
  for (uint8_t first = 0; first < count;) {
    uint8_t end = first;
    int used = 2;
    while (end < count) {
      const int next = used + (end > first ? 5 : 0) + measure(end);
      if (end > first && next > width) break;
      used = next; ++end;
    }
    if (focus < end) return {first, end};
    first = end;
  }
  return {0, 0};
}
} // namespace IdleRadarLabels
