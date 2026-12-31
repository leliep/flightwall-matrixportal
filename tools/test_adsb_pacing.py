#!/usr/bin/env python3
"""Deterministic tests of real LAN scheduling, shared pauses and Retry-After."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include "AdsbPacing.hpp"
#include <cassert>
#include <iostream>
#include <vector>
using namespace AdsbPacing;
constexpr uint64_t Epoch=1798376400000ULL;
void exchange(State**nodes,unsigned n,uint32_t now){
 Beacon messages[8];for(unsigned i=0;i<n;++i)messages[i]=nodes[i]->beacon(now);
 for(unsigned i=0;i<n;++i)for(unsigned j=n;j-->0;)if(i!=j)nodes[i]->receive(messages[j],now);
}
int main(){
 assert(retryAfter("120",0)==120&&retryAfter(" 300 \t",0)==300&&retryAfter("0",0)==0);
 assert(retryAfter("999999999999999999999999",0)==86400);
 assert(retryAfter("-1",0)==0&&retryAfter("3x",0)==0&&retryAfter("",0)==0);
 // RFC dates are UTC, never affected by the controller's local timezone/DST.
 assert(retryAfter("Sun, 27 Dec 2026 13:01:00 GMT",1798376400)==60);
 assert(retryAfter("Sun, 27 Dec 2026 12:00:00 GMT",1798376400)==0);
 assert(retryAfter("Sun, 31 Feb 2026 13:01:00 GMT",1798376400)==0);
 assert(retryAfter("Sun, 27 Dec 2026 24:00:00 GMT",1798376400)==0);
 assert(retryAfter("Sun, 27 Dec 2026 13:01:00 GMT junk",1798376400)==0);
 assert(retryAfter("Sun, 27 Dec 2026 13:01:00 GMT",0)==0);
 State a(11),b(33),c(22),d(44);State*nodes[]={&a,&b,&c,&d};
 for(auto*n:nodes)n->online(true,0);
 std::vector<uint32_t>times;unsigned perNode[4]={};
 for(uint32_t t=0;t<120000;t+=50){
  if(t%1000==0)exchange(nodes,4,t);
  for(unsigned i=0;i<4;++i)if(nodes[i]->acquire(t,Epoch+t)){times.push_back(t);++perNode[i];}
 }
 for(unsigned i=1;i<times.size();++i)assert(times[i]-times[i-1]>=1600);
 for(auto count:perNode)assert(count>=12&&count<=15);
 for(auto*n:nodes){auto s=n->snapshot(120000,Epoch+120000);assert(s.peers==4&&s.intervalMs==8000);}
 assert(a.snapshot(120000,Epoch+120000).slot==0&&c.snapshot(120000,Epoch+120000).slot==1);
 assert(b.snapshot(120000,Epoch+120000).slot==2&&d.snapshot(120000,Epoch+120000).slot==3);
 // One 429 pauses the whole group; replays of the same event cannot renew it.
 a.limited(120000,0);exchange(nodes,4,120000);
 for(auto*n:nodes)assert(n->snapshot(120001,Epoch+120001).pauseMs==29999);
 auto old=a.beacon(120000);b.receive(old,125000);
 assert(b.snapshot(125000,Epoch+125000).pauseMs==25000);
 b.success(125000);assert(b.snapshot(125000,Epoch+125000).level==1);
 for(auto*n:nodes)assert(!n->acquire(149999,Epoch+149999));
 // Repeated failures escalate to 300 s, and a longer server request wins.
 State x(99);x.online(true,0);uint32_t t=0;uint32_t expected[]={30000,60000,120000,240000,300000,300000};
 for(auto ms:expected){x.limited(t,0);assert(x.snapshot(t,Epoch+t).pauseMs==ms);t+=ms;}
 x.limited(t,600);assert(x.snapshot(t,Epoch+t).pauseMs==600000);t+=600000;x.success(t);
 x.limited(t,0);assert(x.snapshot(t,Epoch+t).pauseMs==30000);
 // UTC jumps cannot cause a second immediate grant; millisecond rollover is safe.
 State solo(5);solo.online(true,0);bool granted=false;uint32_t grantedAt=0;
 for(uint32_t now=4000;now<15000;++now)if(solo.acquire(now,Epoch+now)){granted=true;grantedAt=now;break;}
 assert(granted);assert(!solo.acquire(grantedAt+1,Epoch+grantedAt+5000));
 State wrap(7);wrap.online(true,0xfffff000);wrap.limited(0xfffffff0,0);
 assert(wrap.snapshot(100,Epoch).pauseMs==29884);assert(wrap.snapshot(30000,Epoch).pauseMs==0);
 // No zero-deadline sentinel may become a new pause after 24 days uptime.
 State longRun(9);longRun.online(true,0x90000000);
 assert(longRun.snapshot(0x90001000,Epoch).wait!=Wait::RateLimit);
 longRun.limited(0x90002000,0);assert(longRun.snapshot(0x9000a000,Epoch).pauseMs==0);
 assert(longRun.snapshot(0x10000000,Epoch).pauseMs==0);
 // New boot IDs admit new cooldown events; stale event sequence replays do not.
 State receiver(1);receiver.online(true,0);State sender(2,7);sender.online(true,0);sender.limited(0,0);
 receiver.receive(sender.beacon(0),0);sender.limited(30000,0);auto newer=sender.beacon(30000);
 receiver.receive(newer,30000);auto stale=old;stale.id=2;stale.boot=7;stale.event=1;stale.pauseMs=86400000;
 receiver.receive(stale,30001);assert(receiver.snapshot(30001,Epoch).pauseMs==59999);
 State rebooted(2,8);rebooted.online(true,31000);rebooted.limited(31000,120);receiver.receive(rebooted.beacon(31000),31000);
 assert(receiver.snapshot(31000,Epoch).pauseMs==120000);
 // Membership expiry/rejoin stabilizes before another group schedule is used.
 State one(1),two(2);State*pair[]={&one,&two};one.online(true,0);two.online(true,0);
 for(uint32_t now=0;now<=5000;now+=1000)exchange(pair,2,now);
 assert(one.snapshot(6000,Epoch+6000).peers==2);
 assert(one.snapshot(21000,Epoch+21000).wait==Wait::Settling);
 assert(one.snapshot(25000,Epoch+25000).peers==1);
 one.receive(two.beacon(25000),25000);assert(one.snapshot(25000,Epoch+25000).wait==Wait::Settling);
 // Invalid packets and unsynchronized clocks never grant; peer table is bounded.
 State bounded(100);bounded.online(true,0);Beacon invalid;invalid.id=200;invalid.magic=0;
 bounded.receive(invalid,1);assert(bounded.snapshot(4000,Epoch).peers==1);
 assert(bounded.snapshot(4000,0).wait==Wait::Clock);
 for(unsigned i=1;i<=8;++i){Beacon m;m.id=i;bounded.receive(m,5000);}
 assert(bounded.snapshot(6000,Epoch).wait==Wait::Capacity);
 std::cout<<"ADS-B pacing: 4-node UTC slots and spacing, discovery/expiry/rejoin, invalid/full groups, clock/rollover, global shared 429 pauses, replay/boot IDs, escalating backoff, server date/seconds and success reset passed\n";
}
'''
with tempfile.TemporaryDirectory()as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
