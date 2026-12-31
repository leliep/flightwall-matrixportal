#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace AdsbPacing {
constexpr uint32_t SlotMs=2000, WindowMs=400, PeerTtlMs=15000, SettleMs=3000;
constexpr uint32_t MaxPauseMs=86400000;
constexpr unsigned MaxPeers=8;
inline uint32_t left(uint32_t now,uint32_t until){return int32_t(until-now)>0?until-now:0;}
inline uint32_t retryAfter(const char*text,uint64_t epochSeconds){
 if(!text)return 0;while(*text==' '||*text=='\t')++text;
 uint64_t seconds=0;const char*p=text;
 while(*p>='0'&&*p<='9'){seconds=std::min<uint64_t>(86400,seconds*10+unsigned(*p++-'0'));}
 if(p!=text){while(*p==' '||*p=='\t')++p;return *p?0:uint32_t(seconds);}
 char weekday[5]={},month[4]={},zone[4]={};int day=0,year=0,hour=0,minute=0,second=0,used=0;
 if(std::sscanf(text,"%4s %d %3s %d %d:%d:%d %3s%n",weekday,&day,month,&year,&hour,&minute,&second,zone,&used)!=8)return 0;
 const char*tail=text+used;while(*tail==' '||*tail=='\t')++tail;
 if(*tail||std::strlen(weekday)!=4||weekday[3]!=','||std::strcmp(zone,"GMT")||year<1970||year>2200||hour<0||hour>23||minute<0||minute>59||second<0||second>59)return 0;
 const char*months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
 unsigned m=0;while(m<12&&std::strcmp(month,months[m]))++m;if(m==12||day<1)return 0;
 auto leap=[](int y){return y%4==0&&(y%100!=0||y%400==0);};
 const unsigned lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(unsigned(day)>lengths[m]+unsigned(m==1&&leap(year)))return 0;
 uint64_t days=0;for(int y=1970;y<year;++y)days+=365+unsigned(leap(y));
 for(unsigned i=0;i<m;++i)days+=lengths[i]+unsigned(i==1&&leap(year));
 days+=day-1;uint64_t then=days*86400+hour*3600+minute*60+second;
 if(epochSeconds<1577836800ULL||then<=epochSeconds)return 0;
 return uint32_t(std::min<uint64_t>(86400,then-epochSeconds));
}
struct Beacon {
 uint32_t magic=0x46574150,version=1;
 uint64_t id=0;
 uint32_t boot=1,group=0,event=0,pauseMs=0,level=0;
};
constexpr size_t BeaconBytes=offsetof(Beacon,level)+sizeof(uint32_t);
static_assert(BeaconBytes==36,"fixed UDP beacon without struct padding");
enum class Wait:uint8_t{Ready,Offline,Clock,Settling,Slot,RateLimit,Capacity};
struct Snapshot{
 Wait wait=Wait::Offline;uint32_t waitMs=1000,intervalMs=5000,pauseMs=0,level=0,group=0;
 unsigned peers=1,slot=0;uint32_t grants=0,limited=0,sharedPauses=0;
};
class State {
 struct Peer{uint64_t id=0;uint32_t seen=0,boot=0,group=0,event=0;};
 Peer peers_[MaxPeers-1];uint64_t id_;uint32_t boot_=1;uint32_t changed_=0,group_=0,until_=0,event_=0,ownUntil_=0;
 uint64_t claimed_=UINT64_MAX;uint32_t lastGrant_=0;bool hasGrant_=false;uint32_t grants_=0,limited_=0,shared_=0,level_=0;
 bool online_=false,overflow_=false,paused_=false,ownPaused_=false;uint32_t overflowAt_=0;
 uint32_t remaining(uint32_t now){if(paused_&&!left(now,until_))paused_=false;return paused_?left(now,until_):0;}
 uint32_t ownRemaining(uint32_t now){if(ownPaused_&&!left(now,ownUntil_))ownPaused_=false;return ownPaused_?left(now,ownUntil_):0;}
 uint32_t groupHash(uint32_t now)const{
  uint64_t ids[MaxPeers]={id_};unsigned n=1;
  for(const auto&p:peers_)if(p.id && now-p.seen<PeerTtlMs)ids[n++]=p.id;
  std::sort(ids,ids+n);uint32_t h=2166136261U;
  for(unsigned i=0;i<n;++i)for(unsigned b=0;b<8;++b){h^=uint8_t(ids[i]>>(b*8));h*=16777619U;}
  return h;
 }
 void regroup(uint32_t now){
  for(auto&p:peers_)if(p.id&&now-p.seen>=PeerTtlMs)p={};
  if(overflow_&&now-overflowAt_>=PeerTtlMs)overflow_=false;
  uint32_t h=groupHash(now);if(h!=group_){group_=h;changed_=now;claimed_=UINT64_MAX;}}
 public:
 explicit State(uint64_t id,uint32_t boot=1):id_(id?id:1),boot_(boot?boot:1){}
 void online(bool value,uint32_t now){
  if(value==online_)return;online_=value;for(auto&p:peers_)p={};
  changed_=now;group_=groupHash(now);claimed_=UINT64_MAX;
 }
 void receive(const Beacon&b,uint32_t now){
  if(!online_||b.magic!=0x46574150||b.version!=1||!b.id||!b.boot||b.id==id_||b.pauseMs>MaxPauseMs||b.level>5)return;
  Peer*slot=nullptr;
  for(auto&p:peers_)if(p.id==b.id){slot=&p;break;}
  if(!slot)for(auto&p:peers_)if(!p.id||now-p.seen>=PeerTtlMs){p={};slot=&p;break;}
  if(!slot){overflow_=true;overflowAt_=now;return;}
  const bool fresh=slot->id!=b.id || slot->boot!=b.boot || now-slot->seen>=PeerTtlMs;
  if(fresh)*slot={};
  if(b.event && (fresh||int32_t(b.event-slot->event)>0)){
   if(b.pauseMs){if(remaining(now)<b.pauseMs){until_=now+b.pauseMs;paused_=true;}level_=std::max(level_,b.level);++shared_;}
   slot->event=b.event;
  }
  slot->id=b.id;slot->boot=b.boot;slot->seen=now;slot->group=b.group;regroup(now);
 }
 Beacon beacon(uint32_t now){regroup(now);Beacon b;b.id=id_;b.boot=boot_;b.group=group_;b.event=event_;b.pauseMs=ownRemaining(now);b.level=level_;return b;}
 void limited(uint32_t now,uint32_t requestedSeconds){
  level_=std::min<uint32_t>(level_+1,5);uint32_t pause=std::min<uint32_t>(300000,30000U<<(level_-1));
  pause=std::max(pause,std::min<uint32_t>(requestedSeconds,86400)*1000);
  ownUntil_=now+pause;ownPaused_=true;if(remaining(now)<pause){until_=ownUntil_;paused_=true;}
  if(!++event_)++event_;++limited_;
 }
 void success(uint32_t now){if(!remaining(now))level_=0;}
 Snapshot snapshot(uint32_t now,uint64_t epochMs){
  regroup(now);Snapshot s;s.group=group_;s.level=level_;s.grants=grants_;s.limited=limited_;s.sharedPauses=shared_;
  bool agreed=true;
  for(const auto&p:peers_)if(p.id&&now-p.seen<PeerTtlMs){++s.peers;if(p.id<id_)++s.slot;agreed&=p.group==group_;}
  s.intervalMs=std::max<uint32_t>(5000,s.peers*SlotMs);s.pauseMs=remaining(now);
  if(!online_){s.wait=Wait::Offline;return s;}
  if(s.pauseMs){s.wait=Wait::RateLimit;s.waitMs=s.pauseMs;return s;}
  if(epochMs<1577836800000ULL){s.wait=Wait::Clock;return s;}
  if(overflow_&&now-overflowAt_<PeerTtlMs){s.wait=Wait::Capacity;return s;}
  if(!agreed||now-changed_<SettleMs){s.wait=Wait::Settling;s.waitMs=100;return s;}
  // Shared UTC frame; the solo phase is spread by identity if no LAN peer is visible.
  const uint32_t phase=uint32_t(epochMs%s.intervalMs);
  const uint32_t offset=s.peers==1?uint32_t(id_%s.intervalMs):s.slot*SlotMs;
  const uint32_t relative=(phase+s.intervalMs-offset)%s.intervalMs;
  const uint64_t cycle=(epochMs+s.intervalMs-offset)/s.intervalMs;
  if(relative<WindowMs && claimed_!=cycle && (!hasGrant_||uint32_t(now-lastGrant_)>=5000)){s.wait=Wait::Ready;s.waitMs=0;return s;}
  s.wait=Wait::Slot;s.waitMs=s.intervalMs-relative;return s;
 }
 bool acquire(uint32_t now,uint64_t epochMs){
  Snapshot s=snapshot(now,epochMs);if(s.wait!=Wait::Ready)return false;
  const uint32_t offset=s.peers==1?uint32_t(id_%s.intervalMs):s.slot*SlotMs;
  claimed_=(epochMs+s.intervalMs-offset)/s.intervalMs;lastGrant_=now;hasGrant_=true;++grants_;return true;
 }
};
} // namespace AdsbPacing
