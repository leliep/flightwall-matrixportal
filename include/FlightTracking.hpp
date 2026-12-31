#pragma once
#include "RouteCallsign.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace FlightTracking {
constexpr uint32_t FreshMs=45000,HistoryGapMs=90000,EventMs=20000;
enum class Phase:uint8_t{Unknown,Standing,Taxiing,Takeoff,Departed,Airborne,Climb,Cruise,Descent,Approach,Landing,Landed};
inline const char*code(Phase p){static const char*names[]={"unknown","standing","taxiing","takeoff_probable","departed","airborne","climb","cruise","descent","approach_probable","landing_probable","landed"};return names[unsigned(p)];}
inline const char*text(Phase p,bool en){
 static const char*de[]={"Phase unbekannt","Steht am Boden","Rollt","Startet vermutlich","Ist gestartet","In der Luft","Steigt","Reiseflug","Sinkt","Landeanflug vermutl.","Landet vermutlich","Ist gelandet"};
 static const char*english[]={"Phase unknown","Standing on ground","Taxiing","Likely taking off","Has taken off","Airborne","Climbing","Cruise","Descending","Likely on approach","Likely landing","Has landed"};
 return en?english[unsigned(p)]:de[unsigned(p)];
}
inline bool normalize(const char*input,char*out,size_t size){
 if(!input||size<2)return false;size_t n=0;while(*input==' '||*input=='\t')++input;
 while(*input && *input!=' '&&*input!='\t'){
  char c=*input++;if(c>='a'&&c<='z')c-=32;
  if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9'))||n+1>=size)return false;
  out[n++]=c;
 }
 while(*input==' '||*input=='\t')++input;out[n]=0;return !*input&&n>=3&&n<=12;
}
struct Sample{
 double latitude=0,longitude=0;
 float altitudeFt=NAN,speedKn=NAN,verticalFpm=NAN;
 float airportKm=NAN,airportElevationFt=NAN;char airport[8]={};
 bool groundKnown=false,onGround=false;
 uint32_t positionEpoch=0,positionAgeMs=0;
};
class Tracker{
 bool active_=false,seen_=false,groundEstablished_=false,confirmedGround_=false;
 char callsign_[13]={},hex_[17]={};uint32_t started_=0,duration_=0,seenAt_=0,eventAt_=0;
 uint32_t lastEpoch_=0;Sample last_;
 Phase phase_=Phase::Unknown,pending_=Phase::Unknown,event_=Phase::Unknown;
 unsigned votes_=0,groundVotes_=0,airVotes_=0;uint32_t samples_=0;
 void resetHistory(){phase_=pending_=event_=Phase::Unknown;votes_=groundVotes_=airVotes_=0;groundEstablished_=false;}
 public:
 bool start(const char*call,uint32_t now,uint32_t minutes){
  char normalized[13];if(minutes>1440||!normalize(call,normalized,sizeof(normalized)))return false;
  *this=Tracker{};std::memcpy(callsign_,normalized,std::strlen(normalized)+1);active_=true;started_=now;duration_=minutes*60000;return true;
 }
 void stop(){active_=false;}
 bool expire(uint32_t now){if(active_&&duration_&&now-started_>=duration_){stop();return true;}return false;}
 bool active(uint32_t now)const{return active_&&(!duration_||now-started_<duration_);}
 uint32_t remainingMs(uint32_t now)const{return !active(now)||!duration_?0:duration_-(now-started_);}
 const char*callsign()const{return callsign_;}const char*hex()const{return hex_;}
 bool seen()const{return seen_;}uint32_t seenAt()const{return seenAt_-last_.positionAgeMs;}
 uint32_t age(uint32_t now)const{return seen_?now-seenAt_+last_.positionAgeMs:UINT32_MAX;}
 bool fresh(uint32_t now)const{return active(now)&&seen_&&age(now)<=FreshMs;}
 const char*state(uint32_t now)const{return !active(now)?"off":!seen_?"waiting":fresh(now)?"tracking":"lost";}
 uint32_t samples()const{return samples_;}
 Phase phase(uint32_t now)const{return event_!=Phase::Unknown&&now-eventAt_<EventMs?event_:phase_;}
 Phase basePhase()const{return phase_;}Phase event()const{return event_;}uint32_t eventAt()const{return eventAt_;}
 bool matches(const char*call,const char*hex)const{
  if(!routeCallsignMatches(callsign_,call))return false;
  return !hex_[0]||(hex&&*hex&&std::strcmp(hex_,hex)==0);
 }
 bool observe(const char*call,const char*hex,const Sample&s,uint32_t now){
  if(!active(now)||s.positionAgeMs>FreshMs||!matches(call,hex)||!std::isfinite(s.latitude)||!std::isfinite(s.longitude)||std::abs(s.latitude)>90||std::abs(s.longitude)>180)return false;
  if(seen_ && s.positionEpoch && lastEpoch_ && s.positionEpoch<=lastEpoch_)return false;
  if(seen_ && now-seenAt_<2000)return false;
  bool continuity=seen_&&now-seenAt_<=HistoryGapMs;
  if(continuity){
   const double dy=s.latitude-last_.latitude;double dx=s.longitude-last_.longitude;while(dx>180)dx-=360;while(dx< -180)dx+=360;
   const double km=111.2*std::hypot(dy,dx*std::cos((s.latitude+last_.latitude)*.00872664626));
   if(km>std::max(25.0,(now-seenAt_)*.0004+5.0))continuity=false;
  }
  if(!continuity)resetHistory();
  if(!hex_[0]&&hex&&*hex)std::snprintf(hex_,sizeof(hex_),"%s",hex);
  float vertical=s.verticalFpm;
  if(!std::isfinite(vertical)&&continuity&&std::isfinite(s.altitudeFt)&&std::isfinite(last_.altitudeFt))vertical=(s.altitudeFt-last_.altitudeFt)*60000/(now-seenAt_);
  const float agl=std::isfinite(s.airportElevationFt)&&std::isfinite(s.altitudeFt)?s.altitudeFt-s.airportElevationFt:NAN;
  Phase next=Phase::Unknown;
  if(s.groundKnown){
   if(s.onGround){++groundVotes_;airVotes_=0;next=std::isfinite(s.speedKn)?(s.speedKn>1.62f?Phase::Taxiing:Phase::Standing):Phase::Unknown;
    const bool acceleration=continuity&&std::isfinite(last_.speedKn)&&std::isfinite(s.speedKn)&&(s.speedKn-last_.speedKn)*1000/(now-seenAt_)>.2f;
    if(s.airportKm<=5&&s.speedKn>=60&&acceleration)next=Phase::Takeoff;
    if(groundVotes_>=2){if(groundEstablished_&&!confirmedGround_&&continuity){event_=Phase::Landed;eventAt_=now;}groundEstablished_=true;confirmedGround_=true;}
   }else{
    ++airVotes_;groundVotes_=0;next=Phase::Airborne;
    if(std::isfinite(vertical))next=vertical>250?Phase::Climb:vertical< -250?Phase::Descent:(s.altitudeFt>=10000?Phase::Cruise:Phase::Airborne);
    const bool closing=continuity&&s.airport[0]&&!std::strcmp(s.airport,last_.airport)&&std::isfinite(last_.airportKm)&&s.airportKm<last_.airportKm;
    if(closing&&s.airportKm<=30&&agl>=-200&&agl<4500&&vertical< -150&&s.speedKn<260)next=Phase::Approach;
    if(closing&&s.airportKm<=4&&agl>=-200&&agl<700&&vertical< -100&&s.speedKn<180)next=Phase::Landing;
    if(airVotes_>=2){if(groundEstablished_&&confirmedGround_&&continuity&&(agl>80||vertical>150)){event_=Phase::Departed;eventAt_=now;}groundEstablished_=true;confirmedGround_=false;}
   }
  }
  if(next==pending_)++votes_;else{pending_=next;votes_=1;}
  if(votes_>=2)phase_=next;
  else if(phase_==Phase::Unknown && s.groundKnown)phase_=s.onGround?(std::isfinite(s.speedKn)?(s.speedKn>1.62f?Phase::Taxiing:Phase::Standing):Phase::Unknown):Phase::Airborne;
  seen_=true;seenAt_=now;lastEpoch_=s.positionEpoch;last_=s;++samples_;return true;
 }
};
}
