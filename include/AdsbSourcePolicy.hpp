#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace AdsbSourcePolicy {
// Evidence is collected before sport/altitude/ground/selection filters. An
// empty response cannot establish the geographic coverage of a local feed.
struct Coverage {
  uint32_t freshPositions = 0;
  uint32_t positionsInRange = 0;
  float nearestKm = NAN;
  void observe(float distance, float radius) {
    if (!std::isfinite(distance) || distance < 0 || !std::isfinite(radius) || radius <= 0) return;
    ++freshPositions;
    if (!std::isfinite(nearestKm) || distance < nearestKm) nearestKm = distance;
    if (distance <= radius) ++positionsInRange;
  }
};
inline bool usable(bool preferred, bool geographicallyScoped, const Coverage &coverage) {
  return preferred || coverage.positionsInRange > 0 ||
      (geographicallyScoped && coverage.freshPositions == 0);
}
struct Record {
  uint32_t attempts = 0, successes = 0, failures = 0;
  uint32_t lastAttemptMs = 0, lastSuccessMs = 0, lastErrorMs = 0, durationMs = 0;
  int httpStatus = 0, errorHttpStatus = 0;
  bool accepted = false, geographicRejection = false, errorGeographic = false;
  double latitude = 0, longitude = 0, errorLatitude = 0, errorLongitude = 0;
  float radiusKm = 0;
  Coverage coverage;
  char lastError[256] = {};
  void finish(uint32_t now, uint32_t duration, int http, bool ok, bool rejected,
              const char *error, const Coverage &observed, double lat, double lon, float radius) {
    ++attempts; lastAttemptMs = now; durationMs = duration; httpStatus = http;
    accepted = ok; geographicRejection = rejected; coverage = observed;
    latitude = lat; longitude = lon; radiusKm = radius;
    if (ok) { ++successes; lastSuccessMs = now; return; }
    ++failures; lastErrorMs = now; errorHttpStatus = http; errorGeographic = rejected;
    errorLatitude = lat; errorLongitude = lon;
    const char *text = error && *error ? error : "ADS-B error";
    std::snprintf(lastError, sizeof(lastError), "%s", text);
    if (std::strlen(text) >= sizeof(lastError))
      std::memcpy(lastError + sizeof(lastError) - 4, "...", 4);
  }
};
} // namespace AdsbSourcePolicy
