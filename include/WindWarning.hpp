#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace WindWarning {
constexpr uint16_t DefaultThreshold=60;
constexpr uint32_t HoldMs=600000, CycleMs=20000, PageMs=4000;
inline bool validThreshold(unsigned value){return value>=1 && value<=300;}
inline uint16_t pack(bool enabled,uint16_t threshold){return threshold|(enabled?0x8000:0);}
// Direction is the current weather observation, never the direction of peak gust.
inline float freshDirection(float degrees,uint32_t updated,uint32_t now,uint32_t maximumAge){
 if(!updated || uint32_t(now-updated)>maximumAge || !std::isfinite(degrees) || degrees<0 || degrees>=360)return NAN;
 return degrees;
}
inline bool topicRequired(bool weatherEnabled,unsigned index){return weatherEnabled || index==0 || index==2;}
struct Snapshot {
 bool enabled=false,active=false;
 uint16_t threshold=DefaultThreshold;
 uint32_t remainingSeconds=0,startedMs=0;
 float gust=NAN,peak=NAN,direction=NAN;
};
class State {
 bool enabled_=false,triggered_=false;
 uint16_t threshold_=DefaultThreshold;
 uint32_t lastHigh_=0,started_=0;
 float gust_=NAN,peak_=NAN;
 public:
 void reset(){triggered_=false;gust_=peak_=NAN;}
 void configure(bool enabled,uint16_t threshold){
  if(enabled_!=enabled || threshold_!=threshold)reset();
  enabled_=enabled;threshold_=threshold;
 }
 bool active(uint32_t now)const{return enabled_ && triggered_ && uint32_t(now-lastHigh_)<HoldMs;}
 bool receive(float value,uint32_t received,uint32_t now){
  if(!std::isfinite(value)||value<0||value>500||uint32_t(now-received)>15000U)return false;
  if(triggered_ && uint32_t(now-lastHigh_)>=HoldMs)triggered_=false;
  gust_=value;
  if(!enabled_ || value<threshold_)return false;
  if(!active(now)){started_=now;peak_=value;}
  else peak_=std::max(peak_,value);
  lastHigh_=now;triggered_=true;return true;
 }
 Snapshot snapshot(uint32_t now){
  if(triggered_ && uint32_t(now-lastHigh_)>=HoldMs)triggered_=false;
  Snapshot s;s.enabled=enabled_;s.threshold=threshold_;s.active=active(now);s.gust=gust_;
  if(s.active){s.peak=peak_;s.startedMs=started_;s.remainingSeconds=(HoldMs-uint32_t(now-lastHigh_)+999)/1000;}
  return s;
 }
};
inline bool pageVisible(const Snapshot&s,uint32_t now){return s.active && uint32_t(now-s.startedMs)%CycleMs<PageMs;}
}
