#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace WeatherTrends {
constexpr uint32_t MinuteMs = 60000;
constexpr uint32_t ClimateWindowMs = 15 * MinuteMs;
constexpr uint32_t PressureWindowMs = 60 * MinuteMs;
enum Direction : uint8_t { Unavailable, Stable, Rising, Falling };
inline const char *name(Direction value) {
  switch (value) {
    case Stable: return "stable";
    case Rising: return "rising";
    case Falling: return "falling";
    default: return "unavailable";
  }
}
struct Result {
  Direction direction = Unavailable;
  float change = NAN;
  float perHour = NAN;
};

class History {
 public:
  static constexpr size_t Capacity = 61;
  Result observe(float value, uint32_t stamp, uint8_t source, uint32_t epoch,
                 uint32_t now, uint32_t window, float threshold, uint32_t ttl) {
    if (!source || !stamp || !std::isfinite(value) || now - stamp > ttl) {
      clear();
      return {};
    }
    if (source != source_ || epoch != epoch_) {
      clear();
      source_ = source;
      epoch_ = epoch;
    }
    if (stamp != lastStamp_) {
      if (lastStamp_ && stamp - lastStamp_ > ttl) {
        clear();
        source_ = source;
        epoch_ = epoch;
      }
      const uint32_t elapsed = stamp - lastStamp_;
      const float tau = window == PressureWindowMs ? 300000.0f : 120000.0f;
      filtered_ = lastStamp_ ? filtered_ + (value - filtered_) *
          (1.0f - std::exp(-float(elapsed) / tau)) : value;
      lastStamp_ = stamp;
      if (!count_ || stamp - points_[newest()].stamp >= MinuteMs) {
        points_[next_] = {filtered_, stamp};
        next_ = (next_ + 1) % Capacity;
        if (count_ < Capacity) ++count_;
      }
    }
    if (count_ < 2) return {};
    const Point &latest = points_[newest()];
    const Point *reference = nullptr;
    uint32_t referenceAge = UINT32_MAX;
    for (size_t i = 0; i < count_; ++i) {
      const uint32_t age = latest.stamp - points_[i].stamp;
      if (age >= window && age < referenceAge) {
        reference = &points_[i];
        referenceAge = age;
      }
    }
    if (!reference) return {};
    Result result;
    result.change = (latest.value - reference->value) * float(window) / referenceAge;
    result.perHour = (latest.value - reference->value) * 3600000.0f / referenceAge;
    // A smaller release threshold prevents jitter around the stable boundary.
    const float limit = (direction_ == Rising && result.change > 0) ||
                        (direction_ == Falling && result.change < 0)
        ? threshold * 0.65f : threshold;
    result.direction = result.change >= limit ? Rising :
        result.change <= -limit ? Falling : Stable;
    direction_ = result.direction;
    return result;
  }

  void clear() {
    count_ = next_ = 0;
    source_ = 0;
    lastStamp_ = epoch_ = 0;
    filtered_ = NAN;
    direction_ = Unavailable;
  }

 private:
  struct Point { float value; uint32_t stamp; };
  size_t newest() const { return (next_ + Capacity - 1) % Capacity; }
  Point points_[Capacity]{};
  size_t count_ = 0, next_ = 0;
  uint32_t lastStamp_ = 0, epoch_ = 0;
  float filtered_ = NAN;
  uint8_t source_ = 0;
  Direction direction_ = Unavailable;
};
}
