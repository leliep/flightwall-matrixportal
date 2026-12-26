#pragma once
#include "AircraftProcessor.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace RoutePrefetch {
constexpr float HorizonSeconds=180.0f;
constexpr size_t Capacity=4;
// Time to the first radius crossing, not time to CPA (which may be much later).
inline float entrySeconds(const Aircraft &a,const ProcessingConfig &c) {
  const float radius=c.radiusKm*(a.specialTypes.empty()?1.0f:2.0f);
  if (!a.hasPosition || a.onGround || a.emergency || a.flight.isEmpty() ||
      a.flight.startsWith("TEST") || (c.hideSportAircraft && a.sportAircraft && a.specialTypes.empty()) ||
      (c.maximumAltitudeFt>0 && a.hasAltitude && a.altitudeFt>c.maximumAltitudeFt) ||
      !a.hasSpeed || !a.hasTrack || !a.hasCpa || !a.hasCpaMinutes ||
      !std::isfinite(a.latitude) || !std::isfinite(a.longitude) ||
      std::fabs(a.latitude)>90 || std::fabs(a.longitude)>180 ||
      !std::isfinite(radius) || radius<=0 || !std::isfinite(a.distanceKm) ||
      a.distanceKm<=radius || !std::isfinite(a.speedKn) || a.speedKn<=0 ||
      !std::isfinite(a.track) || a.track<0 || a.track>360 ||
      !std::isfinite(a.cpaKm) || a.cpaKm<0 || a.cpaKm>radius ||
      !std::isfinite(a.cpaMinutes) || a.cpaMinutes<=0) return -1;
  const double halfChord=std::sqrt(std::max(0.0,double(radius)*radius-double(a.cpaKm)*a.cpaKm));
  const double seconds=double(a.cpaMinutes)*60-halfChord/(double(a.speedKn)*1.852)*3600;
  if (!std::isfinite(seconds) || seconds>HorizonSeconds+0.01) return -1;
  return static_cast<float>(std::min(double(HorizonSeconds),std::max(0.0,seconds)));
}
struct Target {
  char callsign[16]{};
  char hex[16]{};
  double latitude=0,longitude=0;
  float altitudeFt=0,track=0,entrySeconds=0;
  int verticalRateFpm=0;
  bool hasAltitude=false,hasTrack=false,hasVerticalRate=false;
};
// Fixed POD storage: no extra aircraft strings/vectors or distant radar/journal entries.
struct Targets {
  Target entries[Capacity];
  size_t count=0;
  void consider(const Aircraft &a,const ProcessingConfig &c) {
    const float eta=RoutePrefetch::entrySeconds(a,c);
    if (eta<0 || a.flight.length()>=sizeof(Target::callsign) || a.hex.length()>=sizeof(Target::hex) ||
        std::strlen(a.flight.c_str())!=a.flight.length()) return;
    for(size_t i=0;i<count;++i)if(!std::strcmp(entries[i].callsign,a.flight.c_str())){
      if(entries[i].entrySeconds<=eta)return;
      for(size_t j=i+1;j<count;++j)entries[j-1]=entries[j];
      --count;break;
    }
    size_t at=0;while(at<count && entries[at].entrySeconds<=eta)++at;
    if(at>=Capacity)return;
    if(count<Capacity)++count;
    for(size_t i=count-1;i>at;--i)entries[i]=entries[i-1];
    Target &t=entries[at];t={};
    std::memcpy(t.callsign,a.flight.c_str(),a.flight.length()+1);
    std::memcpy(t.hex,a.hex.c_str(),a.hex.length()+1);
    t.latitude=a.latitude;t.longitude=a.longitude;t.entrySeconds=eta;
    t.altitudeFt=a.altitudeFt;t.hasAltitude=a.hasAltitude;t.track=a.track;t.hasTrack=a.hasTrack;
    t.verticalRateFpm=a.verticalRateFpm;t.hasVerticalRate=a.hasVerticalRate;
  }
};
}
