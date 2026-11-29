#!/usr/bin/env python3
"""Run the actual fixed-state rain renderer with bounds and rollover sanitizers."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'src/main.cpp').read_text()
assert 'preferences.getBool("matrixRain", false)' in s
assert 'putBool("matrixRain", "matrix_rain_enabled")' in s
assert 'preferences.putBool("matrixRain", matrixRainEnabled.load' in s
# Display priorities stay in the actual dispatcher, ahead of idle animation.
a=s.index('void drawDisplay() {');display=s[a:s.index('\n}\n',a)]
for priority in ['otaInProgress','wifiSetupAccessPointActive','serviceDisplayTest()', 'quietHoursAreActive()', '!displayEnabled','bootScreenVisible']:
 assert display.index(priority)<display.index('drawIdleDisplay()')
assert display.index('aircraftIsInsideDisplayRadius()')<display.index('drawIdleDisplay()')
assert 'matrixRainAnimation.reset()' in display
code=r'''
#include "MatrixRain.hpp"
#include <cassert>
#include <array>
#include <set>
#include <cstdint>
int main(){
 static_assert(sizeof(MatrixRain::Animation)<256,"Small fixed state budget");
 for(int height:{32,64})for(int width:{125,128}) {
  MatrixRain::Animation rain;
  std::array<uint16_t,128*64> prior{},frame{};
  std::set<uint16_t> colors;int changes=0,top=0,bottom=0;
  uint32_t now=0xfffff000U;
  for(int n=0;n<500;++n,now+=50){
   frame.fill(0);rain.draw(now,width,height,[&](int x,int y,uint16_t c){
    assert(x>=0&&x<width&&y>=0&&y<height);
    assert(((c>>5)&63)>0);frame[y*128+x]=c;colors.insert(c);
    top+=y<5;bottom+=y>=height-5;
   });
   changes+=frame!=prior;prior=frame;
  }
  assert(changes>100&&colors.size()==4&&top&&bottom);
  rain.reset();now+=1000;rain.draw(now,width,height,[&](int x,int y,uint16_t){assert(x<width&&y<height);});
 }
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-rain-') as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Matrix rain: 32/64 rows, 125/128 columns, moving glyphs, four colors, bounds, rollover, reset and display priorities passed')
