#!/usr/bin/env python3
"""Exercise the real allocation-free Christmas renderer and export pixel previews."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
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
#include <set>
#include <fstream>
#include <string>
#include <cstdint>
int main(int argc,char**argv){
 static_assert(sizeof(ChristmasIdle::Animation)<=32,"Tiny fixed state; no extra canvas");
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
    assert(next.x-previous.x>=-1&&next.x-previous.x<=1);
    if(next.y!=previous.y)signature|=uint64_t(1)<<(step-1);
    previous=next;
   }
   schedules.insert(signature);
  }
  assert(schedules.size()>=24);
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
   const int top=height==64?16:8;
   const int treeX=(width*618+500)/1000;assert(treeX==(width==128?79:77));
   assert(frame[(top-2)*128+((width*618+500)/1000)]); // Star stays visible.
   assert(frame[(height-1)*128]); // Snow-covered ground spans the panel.
   for(int y=0;y<height;++y)for(int x=width;x<128;++x)assert(frame[y*128+x]==0);
   for(int x=0;x<width;++x)sky+=frame[(height==64?6:2)*128+x]==0xf800;
   if(argc>1&&width==128&&n==100){
    std::ofstream out(std::string(argv[1])+"/christmas-"+std::to_string(height)+".ppm",std::ios::binary);
    out<<"P6\n"<<width*6<<" "<<height*6<<"\n255\n";
    for(int y=0;y<height;++y)for(int dy=0;dy<6;++dy)for(int x=0;x<width;++x){uint16_t c=frame[y*128+x];const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};for(int dx=0;dx<6;++dx)out.write(rgb,3);}
   }
  }
  assert(changes>500&&colors.count(0xf800)&&colors.count(0x0460)&&colors.count(0xffe0)&&sky>0);
  a.reset();render();assert(frame==initial); // Predictable restart after aircraft/quiet-hours interruption.
  now+=2000;render();assert(frame==initial); // No catch-up flood after a pause.
 }
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-christmas-') as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 args=[str(p/'test')]
 if len(sys.argv)>1:Path(sys.argv[1]).mkdir(parents=True,exist_ok=True);args.append(sys.argv[1])
 subprocess.run(args,check=True)
print('Christmas: 32/64 rows, 125/128 columns, snow, twinkling tree, sleigh, bounds, rollover, interruption reset and small fixed state passed')
