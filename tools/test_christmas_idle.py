#!/usr/bin/env python3
"""Exercise the real allocation-free Christmas renderer and export pixel previews."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
assert 'christmasUnicornEnabled.load(std::memory_order_relaxed));' in s
assert 'preferences.getBool("xmasIdle", false)' in s
assert 'putBool("xmasIdle", "christmas_idle_enabled")' in s
assert 'preferences.putBool("xmasIdle", christmasIdleEnabled.load' in s
start=s.index('void drawDisplay() {');display=s[start:s.index('\n}\n',start)]
for p in ['otaInProgress','wifiSetupAccessPointActive','serviceDisplayTest()','quietHoursAreActive()','!displayEnabled','bootScreenVisible','aircraftIsInsideDisplayRadius()']:
 assert display.index(p)<display.index('drawIdleDisplay()')
assert 'christmasIdleAnimation.reset()' in display
code=r'''
#include "ChristmasIdle.hpp"
#include <cassert>
#include <array>
#include <tuple>
#include <algorithm>
#include <set>
#include <fstream>
#include <string>
#include <cstdint>
int main(int argc,char**argv){
 static_assert(sizeof(ChristmasIdle::Animation)<=208,"Bounded snow columns and two packages; no extra canvas");
 // Native truck silhouettes and two bright roof beacons: 120ms on, 100ms off,
 // 120ms on, 660ms off. Verify actual rendered roof pixels, not just timing.
 for(unsigned t:{0U,119U,220U,339U,1000U})assert(ChristmasIdle::snowplowBeaconsOn(t));
 for(unsigned t:{120U,219U,340U,999U})assert(!ChristmasIdle::snowplowBeaconsOn(t));
 for(int height:{32,64})for(int width:{125,128}){
  const int h=height==64?20:13,top=height-2-h;
  for(unsigned t:{3000U,3119U,3120U,3219U,3220U,3339U,3340U,3999U}){
   int lamps=0,wheels=0,glass=0,body=0;
   ChristmasIdle::drawSnowplow(t,width,height,[&](int x,int y,uint16_t c){
    assert(x>=0&&x<width&&y>=0&&y<height);
    lamps+=y==top+1&&c==0xffe0;
    wheels+=c==0x528a;glass+=c==0x05ff;body+=c==0xfc00;
   });
   assert(lamps==(ChristmasIdle::snowplowBeaconsOn(t)?6:0));
   assert(wheels>=8&&glass>2&&body>10);
  }
  for(unsigned t:{0U,6000U}){
   int pixels=0;ChristmasIdle::drawSnowplow(t,width,height,[&](int,int,uint16_t){++pixels;});
   assert(pixels==0);
  }
 }
 // Mirror the entire run, including blade, mound and cleared columns. The
 // hardware entropy is sampled only when a new run starts, never mid-run.
 for(int height:{32,64})for(int width:{125,128}){
  ChristmasIdle::GroundSnow left,right;
  for(int x=0;x<width;++x){left.land(x,height);right.land(x,height);}
  left.advance(180000,9000,width,height,0);right.advance(180000,9000,width,height,1);
  for(unsigned ms:{1000U,2000U,3000U}){
   left.advance(1000,9000+ms,width,height,1);right.advance(1000,9000+ms,width,height,0);
   std::array<uint16_t,128*64> a{},b{};
   left.draw(width,height,[&](int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height);a[y*128+x]=c;});
   right.draw(width,height,[&](int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height);b[y*128+x]=c;});
   for(int x=0;x<width;++x){
    assert(left.depth(x)==right.depth(width-1-x));
    for(int y=0;y<height;++y)assert(a[y*128+x]==b[y*128+width-1-x]);
   }
  }
  assert(left.depth(0)==0&&left.depth(width-1)==1);
  assert(right.depth(0)==1&&right.depth(width-1)==0);
  left.advance(0,12000,width,height,1);right.advance(0,12000,width,height,0); // Pause keeps direction.
  left.advance(3000,15000,width,height,1);right.advance(3000,15000,width,height,0);
  for(int x=0;x<width;++x)assert(left.depth(x)==0&&right.depth(x)==0);
  // New entropy is honored at the next run: the two instances swap sides.
  for(int x=0;x<width;++x){left.land(x,height);right.land(x,height);}
  left.advance(180000,9000,width,height,1);right.advance(180000,9000,width,height,0);
  left.advance(3000,12000,width,height,0);right.advance(3000,12000,width,height,1);
  assert(left.depth(0)==1&&left.depth(width-1)==0);
  assert(right.depth(0)==0&&right.depth(width-1)==1);
 }
 // Real deposition, bounded column heights, timed clearing and no cross-column writes.
 for(int height:{32,64})for(int width:{125,128}){
  ChristmasIdle::GroundSnow snow;
  for(int n=0;n<20;++n){snow.land(-1,height);snow.land(128,height);snow.land(10,height);}
  assert(snow.depth(10)==(height==64?8:4));assert(snow.depth(9)==0&&snow.depth(11)==0);
  snow.advance(180000,8000,width,height);assert(snow.depth(10)>0);
  snow.advance(0,9000,width,height);assert(snow.restartPhase()==9000);
  snow.advance(3000,12000,width,height);assert(snow.depth(10)==0);
  int orange=0,blue=0;
  snow.draw(width,height,[&](int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height);orange+=c==0xfc00;blue+=c==0x041f;});
  assert(orange>5&&blue>0);
  snow.advance(3000,15000,width,height);assert(snow.restartPhase()==0);
  for(int x=0;x<128;++x)assert(snow.depth(x)==0);
  snow.land(25,height);assert(snow.depth(25)==1);
  ChristmasIdle::Animation a;std::array<uint16_t,128*64> frame{};
  int deposits=0,plow=0;
  for(unsigned ms=0;ms<=196000;ms+=50){
   frame.fill(0);a.draw(ms,width,height,[&](int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height);frame[y*128+x]=c;plow+=ms==192000&&c==0xfc00;});
   if(argc>1&&width==128&&(ms==170000||ms==192000)){
    std::ofstream out(std::string(argv[1])+"/snow-"+std::to_string(height)+"-"+std::to_string(ms)+".ppm",std::ios::binary);
    out<<"P6\n768 "<<height*6<<"\n255\n";
    for(int y=0;y<height;++y)for(int dy=0;dy<6;++dy)for(int x=0;x<128;++x){uint16_t c=frame[y*128+x];const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};for(int dx=0;dx<6;++dx)out.write(rgb,3);}
   }
   if(ms==170000)for(int x=0;x<width;++x)deposits+=(frame[(height-3)*128+x]==0xffff||frame[(height-3)*128+x]==0xc618);
  }
  assert(deposits>20&&plow>5);
  int remaining=0;for(int x=0;x<width;++x)remaining+=(frame[(height-3)*128+x]==0xffff||frame[(height-3)*128+x]==0xc618);
  assert(remaining<deposits/2);
 }
 // Independent movement schedules and continuity across the 30-second sleigh loop.
 for(int height:{32,64}) {
  std::set<uint64_t> schedules;
  for(unsigned i=0;i<32;++i){
   uint64_t signature=0;
   auto previous=ChristmasIdle::snowPosition(28000,128,height,i);
   for(unsigned step=1;step<=64;++step){
    auto next=ChristmasIdle::snowPosition(28000+step*50,128,height,i);
    assert(next.fraction<1000);
    assert((next.y-previous.y+height)%height<=1);
    if(next.y>=previous.y)assert(next.x-previous.x>=-1&&next.x-previous.x<=1);
    if(next.y!=previous.y)signature|=uint64_t(1)<<(step-1);
    previous=next;
   }
   schedules.insert(signature);
  }
  assert(schedules.size()>=24);
 }
 // New origins on successive falls; smooth drift within each fall and broad,
 // irregular landing coverage even with only 18 flakes on the small panel.
 for(int height:{32,64})for(int width:{125,128}){
  std::array<int,128> landings{};
  for(unsigned i=0;i<unsigned(height==64?32:18);++i){
   std::set<int> origins;
   auto previous=ChristmasIdle::snowPosition(0,width,height,i);
   for(unsigned ms=50;ms<=180000;ms+=50){
    const auto next=ChristmasIdle::snowPosition(ms,width,height,i);
    assert(next.x>=0&&next.x<width&&next.y>=0&&next.y<height);
    if(next.y<previous.y)origins.insert(next.x);
    else assert(next.x-previous.x>=-1&&next.x-previous.x<=1);
    if(previous.y<height-2&&next.y>=height-2)++landings[next.x];
    previous=next;
   }
   assert(origins.size()>=4);
  }
  int occupied=0;std::set<int> gaps;int last=-1;
  for(int x=0;x<width;++x)if(landings[x]){++occupied;if(last>=0)gaps.insert(x-last);last=x;}
  assert(occupied>width*8/10); // No sparse, repeated lattice of landing columns.
  assert(gaps.size()>1); // Actual gaps are not a single regular spacing.
 }
 // The random wait respects both endpoints and waits for an unoccupied window.
 {
  ChristmasIdle::TimedVisitor flight;
  constexpr auto idle = ChristmasIdle::TimedVisitor::Inactive;
  assert(flight.advance(true,false,true,0,180000)==idle);
  assert(flight.advance(true,true,true,299999,0)==idle);
  assert(flight.advance(true,true,false,1,0)==idle);
  assert(flight.advance(true,true,true,0,0)==0);
  assert(flight.advance(true,true,false,4999,0)==4999);
  assert(flight.advance(true,true,true,1,0)==idle);
  assert(flight.advance(true,true,true,119999,0)==idle);
  assert(flight.advance(true,true,true,1,0)==0);
  assert(flight.advance(false,true,true,10,0)==idle);
 }
 for(int width:{125,128})for(int height:{32,64}){
  std::set<uint16_t> colors;
  ChristmasIdle::drawUnicorn(2500,width,height,[&](int x,int y,uint16_t c){
   if(x>=0&&x<width&&y>=0&&y<height)colors.insert(c);
  });
  assert(colors.count(0xffff)&&colors.count(0xffe0)&&colors.count(0xf81f)&&colors.size()>10);
  ChristmasIdle::Animation animation;
  bool seen=false;
  for(uint32_t now=0;now<140000;now+=100){
   animation.draw(now,width,height,[&](int x,int y,uint16_t c){
    assert(x>=0&&x<width&&y>=0&&y<height);
    if(c==0xf81f&&y<(height==64?14:7)){assert(now>=120000);seen=true;}
   },true,0,true);
  }
  assert(seen);
 }
 // Santa has separate face/beard/sack/runners and moves continuously in both sizes.
 for(int height:{32,64})for(int width:{125,128}){
  int previous=-1000;
  for(unsigned t:{2500U,4500U}){
   std::set<uint16_t> palette;int left=width,top=height,bottom=-1;
   ChristmasIdle::drawSanta(t,width,height,[&](int x,int y,uint16_t c){
    assert(x>=0&&x<width&&y>=0&&y<height);
    palette.insert(c);left=std::min(left,x);top=std::min(top,y);bottom=std::max(bottom,y);
   });
   for(uint16_t c:{0xf800,0xffff,0xfdb0,0x05a0,0xffe0,0xa300,0x5280})assert(palette.count(c));
   assert(left>previous);previous=left;
   assert(bottom-top+1==(height==64?22:13));
  }
 }
 // A pass holds its sampled direction, even as the incoming entropy changes.
 for(int height:{32,64})for(int width:{125,128}){
  ChristmasIdle::Animation left,right;
  std::array<uint16_t,128*64> a{},b{};
  for(uint32_t t=0;t<=4600;t+=100){
   a.fill(0);b.fill(0);
   left.draw(t,width,height,[&](int x,int y,uint16_t c){a[y*128+x]=c;},false,t?2:0);
   right.draw(t,width,height,[&](int x,int y,uint16_t c){b[y*128+x]=c;},false,t?0:2);
  }
  for(int y=0;y<height;++y)for(int x=0;x<width;++x)
   assert((a[y*128+x]==0xa300)==(b[y*128+width-1-x]==0xa300));

  std::set<int> first,second;
  for(unsigned t:{3000U,3155U}){
   const int deer=height==64?26:19, scale=height==64?2:1, span=deer+17*scale;
   const int start=int(t*unsigned(width+2*span)/9000U)-span;
   ChristmasIdle::drawSanta(t,width,height,[&](int x,int y,uint16_t c){
    if(c==0x4208 && y>=(height==64?17:10)) (t==3000U?first:second).insert((y*128)+(x-start));
   });
  }
  assert(!first.empty()&&!second.empty()&&first!=second);

  ChristmasIdle::Animation scene;
  unsigned seen=0;
  for(uint32_t t=0;t<1000000;t+=100){
   unsigned guests=0;
   scene.draw(t,width,height,[&](int x,int y,uint16_t c){
    assert(x>=0&&x<width&&y>=0&&y<height);
    if(c==0x4255)guests|=1;
    if(c==0x6a9c)guests|=2;
    if(c==0xff40)guests|=4;
    if(c==0x9a66)guests|=8;
    if(c==0x24bf)guests|=16;
    if(c==0xff25)guests|=32;
   },true,0,true);
   if(guests)assert(t>=120000);
   assert((guests&(guests-1))==0);
   seen|=guests;
  }
  assert(seen==63);

 }
 // The star moves away from its sparks, and the owl holds its perch while blinking.
 for(int width:{125,128})for(int height:{32,64}){
  const int scale=height==64?2:1, perchX=width*3/5, perchY=height==64?37:18;
  std::set<uint16_t> sparks;
  int starX=width, nearestSpark=0;
  ChristmasIdle::drawStarRider(2300,width,height,[&](int x,int,uint16_t c){
   if(c==0xff40)starX=std::min(starX,x);
   if(x<ChristmasIdle::starRiderLeft(2300,width,scale)){sparks.insert(c);nearestSpark=std::max(nearestSpark,x);}
  });
  assert(starX<width&&nearestSpark<starX&&sparks.size()>2);
  for(bool reverse:{false,true}){
   auto eye=[&](uint32_t t){
    std::set<int> xs;
    ChristmasIdle::drawChristmasOwl(t,width,height,perchX,perchY,reverse,
     [&](int x,int,uint16_t c){if(c==0xfec0)xs.insert(x);});
    return xs;
   };
   const auto open=eye(1800);
   assert(open.size()==size_t(2*scale)&&eye(2400).empty()&&eye(2900)==open);
   assert(reverse? *eye(900).begin()>*open.begin() : *eye(900).begin()<*open.begin());
   assert(reverse? *eye(4100).begin()<*open.begin() : *eye(4100).begin()>*open.begin());
  }
 }
 // Walking feet alternate yet touch the snow, and the large elephant pauses.
 for(int height:{32,64}){
  const int ground=height-4, scale=height==64?2:1;
  auto feet=[&](uint32_t t){
   std::set<int> planted;
   int left=128;
   ChristmasIdle::drawBlueElephant(t,128,height,[&](int x,int y,uint16_t c){
    assert(y<ground);
    if(c==0x24bf)left=std::min(left,x);
    if(c==0x19b7&&y==ground-1)planted.insert(x);
   },[&](int){return ground;});
   return std::make_pair(left,planted);
  };
  auto a=feet(1800),b=feet(1980);
  assert(a.first<b.first&&a.second.size()==size_t(2*scale)&&b.second.size()==size_t(2*scale));
  std::set<int> poseA,poseB;
  for(int x:a.second)poseA.insert(x-a.first);
  for(int x:b.second)poseB.insert(x-b.first);
  assert(poseA!=poseB);
  if(height==64){
   auto stopped=feet(2300);
   assert(stopped==feet(2700)&&stopped.second.size()==size_t(4*scale));
   assert(feet(3400).first>stopped.first);
  }
 }
 // The upright penguin swaps supporting feet and exposes its belly and beak.
 for(int height:{32,64})for(int width:{125,128}){
  const int scale=height==64?2:1, ground=height-4;
  auto frame=[&](uint32_t t){
   const int left=int(t*unsigned(width+28*scale)/ChristmasIdle::UnicornDurationMs)-14*scale;
   std::set<int> feet;bool belly=false,beak=false,wing=false;
   ChristmasIdle::drawPenguin(t,width,height,[&](int x,int y,uint16_t c){
    assert(y<ground);
    if(c==0xfd20&&y==ground-1)feet.insert(x-left);
    if(c==0xfd20&&y<ground-8*scale)beak=true;
    belly|=c==0xffff;wing|=c==0x631a;
   },[&](int){return ground;});
   assert(belly&&beak&&wing==(scale==2));
   return feet;
  };
  const auto left=frame(1900),right=frame(2090);
  assert(left.size()==size_t(3*scale)&&right.size()==size_t(3*scale)&&left!=right);
 }
 // The pause keeps both feet fixed while the wing rises twice.
 for(int height:{32,64})for(int width:{125,128}){
  const int ground=height-4, scale=height==64?2:1;
  auto waveFrame=[&](uint32_t t){
   std::set<int> feet;int wingTop=height;
   ChristmasIdle::drawPenguin(t,width,height,[&](int x,int y,uint16_t c){
    if(c==0xfd20&&y==ground-1)feet.insert(x);
    if(c==0x631a)wingTop=std::min(wingTop,y);
   },[&](int){return ground;});
   return std::make_pair(feet,wingTop);
  };
  const auto up=waveFrame(2500),down=waveFrame(2725);
  assert(up.first.size()==size_t(6*scale)&&up.first==down.first&&up.second<down.second);
  assert(waveFrame(2950)==up&&waveFrame(3175)==down);
  assert(*waveFrame(4000).first.begin()>*up.first.begin());
  assert(ChristmasIdle::figureDuration(ChristmasIdle::Figure::Penguin)==5900);
 }
 // The giraffe turns toward the viewer during its pause and keeps all four feet planted.
 for(int height:{32,64})for(int width:{125,128}){
  const int scale=height==64?2:1, ground=height-4;
  auto frame=[&](uint32_t t){
   std::set<int> feet,eyes;std::set<int> ears;int neckSpots=0,bodySpots=0;
   ChristmasIdle::drawGiraffe(t,width,height,[&](int x,int y,uint16_t c){
    assert(y<ground);
    if(c==0x4208&&y==ground-1)feet.insert(x);
    if(c==0x2108)eyes.insert(x);
    if(c==0xff25&&y==ground-22*scale)ears.insert(x);
    if(c==0x8a40 && y>=ground-18*scale && y<ground-9*scale)++neckSpots;
    if(c==0x8a40 && y>=ground-9*scale && y<ground-5*scale)++bodySpots;
   },[&](int){return ground;});
   assert(neckSpots>=4*scale*scale && bodySpots>=8*scale*scale);
   return std::make_tuple(feet,eyes,ears);
  };
  const auto stride=frame(2000),still=frame(2500),earsDown=frame(2670),resumed=frame(4000);
  assert(std::get<1>(stride).size()==size_t(scale)&&std::get<1>(still).size()==size_t(2*scale));
  assert(std::get<0>(still).size()==size_t(4*scale)&&std::get<0>(still)==std::get<0>(earsDown));
  assert(std::get<2>(still)!=std::get<2>(earsDown));
  assert(*std::get<0>(resumed).begin()>*std::get<0>(still).begin());
 }
 // The preview bypasses the scheduler and plays only the requested figure.
 for(int height:{32,64})for(int width:{125,128})for(bool mirrored:{false,true}){
  constexpr uint16_t markers[]={0xa300,0xdedb,0xb01f,0xf81f,0x4255,0x6a9c,0xff40,0x9a66,0x24bf,0xff25,0xfe00,0xfb00,0xb341,0xffc2};
  for(unsigned id=1;id<unsigned(ChristmasIdle::Figure::Count);++id){
   ChristmasIdle::Animation preview;
   const auto figure=static_cast<ChristmasIdle::Figure>(id);
   bool seen=false;
   for(uint32_t t=0;t<ChristmasIdle::figureDuration(figure);t+=100){
    bool package=false;
    preview.draw(t,width,height,[&](int x,int y,uint16_t c){
     assert(x>=0&&x<width&&y>=0&&y<height);
     if(c==markers[id-1] && (id!=4 || y<height/4))seen=true;
     if(c==0xe820)package=true;
     if(id!=7)assert(c!=0xff40);
     if(id!=9)assert(c!=0x24bf);
    },false,0,false,figure,t,mirrored);
    if(figure==ChristmasIdle::Figure::Helicopter)
     assert(package==(t>=ChristmasIdle::HelicopterDeliveryMs));
   }
   assert(seen);
  }
 }
 // At the large-panel hover, the halo centers over the tree in either direction.
 for(int width:{125,128})for(bool mirrored:{false,true}){
  int haloX=0, haloPixels=0, sparks=0;
  ChristmasIdle::drawAngel(ChristmasIdle::AngelHoverAtMs+450,width,64,mirrored,
   [&](int x,int y,uint16_t c){
    if(c==0xffc2 && y==1){haloX+=mirrored?width-1-x:x;++haloPixels;}
    if(c==0xffc2 && y>12)++sparks;
   });
  assert(haloPixels==5 && haloX==5*((width*618+500)/1000));
  assert(sparks>=2);
 }
 // The gift inherits Santa's direction, bounces twice and is moved only by blade contact.
 for(int width:{125,128})for(int height:{32,64})for(bool reverse:{false,true}){
  constexpr uint16_t redGift=0xe820;
  using Gift=ChristmasIdle::ChristmasGift;
  ChristmasIdle::GroundSnow snow;
  Gift gift, delivered;
  delivered.place(width/3);
  delivered.place(width/2);
  assert(delivered.present() && delivered.center()==width/3 && delivered.lift(20,1)==0);
  gift.drop(3500,width,height,reverse);
  const int release=gift.center(),scale=height==64?2:1;
  assert(gift.lift(20,scale)==20);
  gift.advance(Gift::FallMs,width,height,snow);assert(gift.lift(20,scale)==0);
  gift.advance(Gift::FirstBounceMs/2,width,height,snow);assert(gift.lift(20,scale)==5*scale);
  gift.advance(Gift::FirstBounceMs/2,width,height,snow);assert(gift.lift(20,scale)==0);
  gift.advance(Gift::SecondBounceMs/2,width,height,snow);assert(gift.lift(20,scale)==2*scale);
  gift.advance(Gift::SecondBounceMs/2,width,height,snow);assert(gift.lift(20,scale)==0);
  const int landed=gift.center();
  assert(landed-release==(reverse?-14:14));
  gift.drop(4500,width,height,!reverse);
  assert(gift.center()==landed);
  snow.land(landed,height);
  auto drawnCenter=[&]{
   int lo=width+100,hi=-100;
   gift.draw(width,height,snow,[&](int x,int,uint16_t c){if(c==redGift){lo=std::min(lo,x);hi=std::max(hi,x);}});
   return (lo+hi)/2;
  };
  gift.advance(180000,width,height,snow);assert(gift.present()&&drawnCenter()==landed);
  delivered.advance(180000,width,height,snow);assert(delivered.present() && delivered.center()==width/3);
  snow.advance(180000,9000,width,height,reverse?1:0);
  bool pushed=false;
  for(uint32_t t=0;t<6000;t+=50){
   if(t) snow.advance(50,9000+t,width,height);
   gift.advance(t?50:0,width,height,snow);
   delivered.advance(t?50:0,width,height,snow);
   const int blade=snow.bladeX(width,height),direction=reverse?-1:1;
   if((blade-landed)*direction < -2*scale) assert(gift.present()&&drawnCenter()==landed);
   else if(blade>=0&&blade<width){
    assert(gift.present()&&drawnCenter()==blade+direction*(2*scale+1));
    pushed=true;
   }
  }
  assert(pushed&&!gift.present()&&!delivered.present());
 }
 // The real scene rolls once at entry, and keeps the landed gift across a pause.
 for(int height:{32,64}){
  ChristmasIdle::Animation scene;
  int gifts=0;
  auto frame=[&](uint32_t t,uint32_t entropy){
   gifts=0;scene.draw(t,128,height,[&](int x,int y,uint16_t c){
    assert(x>=0&&x<128&&y>=0&&y<height);gifts+=c==0xe820;
   },false,entropy);
  };
  for(uint32_t t=0;t<=10000;t+=100){
   frame(t,t?0:4);
   if(t<2800)assert(!gifts);
  }
  assert(gifts>0);
  scene.reset();frame(20000,0);assert(gifts>0);
 }
 // Own pterosaur drawings: recognizable beak/body and distinct wing poses.
 for(int height:{32,64})for(int width:{125,128}){
  double center[4]={};int wingCount[4]={};
  for(int pose=0;pose<4;++pose){
   int beak=0,body=0;double sum=0;
   ChristmasIdle::drawPterosaur(2400+pose*300,width,height,[&](int x,int y,uint16_t c){
    assert(x>=0&&x<width&&y>=0&&y<(height==64?13:8));
    if((c==0xb01f||c==0x6018)){++wingCount[pose];sum+=y;}
    beak+=c==0xff20;body+=c==0x45e0;
   });
   assert(wingCount[pose]>=3&&beak>=5&&body>10);center[pose]=sum/wingCount[pose];
  }
  assert(center[0]<center[1]&&center[1]<center[2]);
  assert(center[1]==center[3]&&wingCount[1]==wingCount[3]);
  ChristmasIdle::Animation a;uint32_t now=0xffffff00U;
  for(int n=0;n<1900;++n,now+=50){
   int ptero=0;
   a.draw(now,width,height,[&](int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height);ptero+=(c==0xb01f||c==0x6018);},true);
   if(n%900==660)assert(ptero>0);
   if(n%900==100||n%900==400||n%900==820)assert(ptero==0);
  }
  // Turning the checkbox off safely returns to the unchanged two-visitor cycle.
  std::array<uint16_t,128*64> switched{},original{};
  a.draw(now,width,height,[&](int x,int y,uint16_t c){switched[y*128+x]=c;},false);
  ChristmasIdle::Animation legacy;
  legacy.draw(0,width,height,[&](int x,int y,uint16_t c){original[y*128+x]=c;});
  switched.fill(0);original.fill(0);
  a.draw(now,width,height,[&](int x,int y,uint16_t c){switched[y*128+x]=c;},false);
  a.draw(now,width,height,[&](int x,int y,uint16_t c){original[y*128+x]=c;},false);
  assert(switched==original);
 }
 // Verify both independently drawn side views, motion, details and lights.
 for(int height:{32,64})for(int width:{125,128}){
  const int spriteWidth=height==64?41:27,spriteHeight=height==64?13:8;
  int previousMin=-1;
  for(uint32_t elapsed:{2500U,4500U}){
   int minX=width,maxX=-1,minY=height,maxY=-1,body=0,red=0,tail=0,windows=0,engine=0;
   ChristmasIdle::drawAirplane(elapsed,width,height,[&](int x,int y,uint16_t c){
    if(x<0||x>=width||y<0||y>=height)return;
    minX=std::min(minX,x);maxX=std::max(maxX,x);minY=std::min(minY,y);maxY=std::max(maxY,y);
    body+=c==0xdedb;red+=c==0xf800||c==0x8000;tail+=c==0x041f;windows+=c==0x0210;engine+=c==0x632c;
   });
   assert(maxX-minX+1==spriteWidth-1&&maxY-minY+1==spriteHeight);
   assert(body>20&&red==1&&tail>=10&&windows>=6&&engine>=3);
   assert(previousMin<minX);previousMin=minX;
  }
  int strobeOn=0,strobeOff=0;
  ChristmasIdle::drawAirplane(2400,width,height,[&](int,int,uint16_t c){strobeOn+=c==0xffff;});
  ChristmasIdle::drawAirplane(2500,width,height,[&](int,int,uint16_t c){strobeOff+=c==0xffff;});
  assert(strobeOn==1&&strobeOff==0);
 }
 for(int height:{32,64})for(int width:{125,128}){
  ChristmasIdle::Animation a;
  std::array<uint16_t,128*64> frame{},previous{},initial{};
  std::set<uint16_t>colors;int changes=0,sky=0;
  uint32_t now=0xfffff000U;
  auto render=[&]{frame.fill(0);a.draw(now,width,height,[&](int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height);frame[y*128+x]=c;colors.insert(c);});};
  for(int n=0;n<1400;++n,now+=50){
   render();if(n==0)initial=frame;
   changes+=frame!=previous;previous=frame;
   int planePixels=0;for(uint16_t c:frame)planePixels+=c==0xdedb;
   if(n%600==360)assert(planePixels>0); // Plane halfway through the second pass.
   if(n%600==100||n%600==240||n%600==520)assert(planePixels==0); // Sleigh or quiet sky.

   const int top=height==64?16:8;
   const int treeX=(width*618+500)/1000;assert(treeX==(width==128?79:77));
   assert(frame[(top-2)*128+((width*618+500)/1000)]); // Star stays visible.
   assert(frame[(height-1)*128]); // Snow-covered ground spans the panel.
   for(int y=0;y<height;++y)for(int x=width;x<128;++x)assert(frame[y*128+x]==0);
   for(int x=0;x<width;++x)sky+=frame[(height==64?9:4)*128+x]==0xf800;
   if(argc>1&&width==128&&(n==100||n==400)){
    std::ofstream out(std::string(argv[1])+(n==400?"/airplane-":"/christmas-")+std::to_string(height)+".ppm",std::ios::binary);
    out<<"P6\n"<<width*6<<" "<<height*6<<"\n255\n";
    for(int y=0;y<height;++y)for(int dy=0;dy<6;++dy)for(int x=0;x<width;++x){uint16_t c=frame[y*128+x];const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};for(int dx=0;dx<6;++dx)out.write(rgb,3);}
   }
  }
  assert(changes>500&&colors.count(0xf800)&&colors.count(0x0460)&&colors.count(0xffe0)&&sky>0);
  a.reset();render();initial=frame; // Visitor restarts; accumulated snow and flake phases persist.
  now+=2000;render();assert(frame==initial); // Paused time causes no snowfall or plow advance.
 }
 if(argc>1)for(int height:{32,64}){
  ChristmasIdle::Animation a;std::array<uint16_t,128*64>frame{};
  for(int n=0;n<=712;++n){
   frame.fill(0);a.draw(n*50,128,height,[&](int x,int y,uint16_t c){frame[y*128+x]=c;},true);
   if(n==700||n==706||n==712){
    std::ofstream out(std::string(argv[1])+"/ptero-"+std::to_string(height)+"-"+std::to_string((n-700)/6)+".ppm",std::ios::binary);
    out<<"P6\n768 "<<height*6<<"\n255\n";
    for(int y=0;y<height;++y)for(int dy=0;dy<6;++dy)for(int x=0;x<128;++x){uint16_t c=frame[y*128+x];const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};for(int dx=0;dx<6;++dx)out.write(rgb,3);}
   }
  }
 }

}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-christmas-') as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 args=[str(p/'test')]
 if len(sys.argv)>1:Path(sys.argv[1]).mkdir(parents=True,exist_ok=True);args.append(sys.argv[1])
 subprocess.run(args,check=True)
print('Christmas: 32/64 rows, 125/128 columns, snow, twinkling tree, optional pterosaur/three wing poses/45s cycle, legacy sleigh/plane cycle, separate side-view silhouettes/fin/windows/engine/lights/motion, bounds, rollover, interruption reset and bounded snow state, native snowplow and roof double-flash timing passed')
