#pragma once

#include <cmath>
#include <cstdint>

namespace AircraftFinder {
constexpr uint32_t DurationMs = 8000;
constexpr uint32_t RequestLifetimeMs = 15000;

inline float elevationDegrees(float altitudeFt, float distanceKm, float observerM) {
  if (!std::isfinite(altitudeFt) || !std::isfinite(distanceKm) ||
      !std::isfinite(observerM) || distanceKm < 0) return NAN;
  const float heightM = altitudeFt * 0.3048f - observerM;
  if (distanceKm == 0 && heightM == 0) return NAN;
  return std::atan2(heightM, distanceKm * 1000.0f) * 57.2957795f;
}

inline int directionSector(float angle) {
  if (!std::isfinite(angle)) return -1;
  float normalized = std::fmod(angle, 360.0f);
  if (normalized < 0) normalized += 360.0f;
  return static_cast<int>((normalized + 22.5f) / 45.0f) % 8;
}

// Display-task state. Request and selected snapshot must refer to the same click.
class Overlay {
 public:
  bool update(uint32_t now, uint32_t request, uint32_t selected,
              uint32_t requestedAt, bool enabled, bool permitted, bool fresh) {
    if (request != observed_) {
      observed_ = request;
      started_ = false;
      active_ = false;
    }
    if (!enabled || !permitted || !request) {
      started_ = true;
      active_ = false;
      return false;
    }
    if (!fresh || selected != request) {
      active_ = false;
      return false;
    }
    if (!started_) {
      started_ = true;
      if (now - requestedAt >= RequestLifetimeMs) return false;
      startedAt_ = now;
      active_ = true;
    }
    if (active_ && now - startedAt_ >= DurationMs) active_ = false;
    return active_;
  }
  bool active() const { return active_; }
  uint32_t elapsed(uint32_t now) const { return now - startedAt_; }
 private:
  uint32_t observed_ = 0, startedAt_ = 0;
  bool started_ = false, active_ = false;
};
}
