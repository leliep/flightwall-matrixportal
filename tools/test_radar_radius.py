#!/usr/bin/env python3
"""Compile actual radius renderer; verify geometry, precision and emergency priority."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
a=s.index('void drawRadarRadius(');b=s.index('\n}\n',a)+3
code=r'''
#include "RadarRadius.hpp"
#include <cassert>
#include <atomic>
#include <cstring>
#include <limits>
#include <algorithm>
struct Canvas {
 int width=128,height=64,writes=0;uint16_t pixels[64][128]={};
 void drawPixel(int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height);pixels[y][x]=c;++writes;}
 void fillRect(int x,int y,int w,int h,uint16_t c){for(int dy=0;dy<h;++dy)for(int dx=0;dx<w;++dx)drawPixel(x+dx,y+dy,c);}
}matrix;
std::atomic<bool>radarShowRadius{true};bool radarFullHeight=false;int radarDrawOffsetY=0;
float displayRadiusKm=10;int16_t matrixLayoutWidth(){return matrix.width;}
struct RadarPoint {float distanceKm,bearing;uint8_t flags;};RadarPoint radarPoints[64];size_t radarPointCount=0;
constexpr size_t RADAR_POINT_LIMIT=64;
constexpr uint8_t RADAR_POINT_EMERGENCY=4,RADAR_POINT_GROUND=8,RADAR_POINT_SELECTED=1;
bool radarGroundVisible(bool g){return !g;}
bool radarPointCoordinates(float d,float b,int16_t&x,int16_t&y,int16_t,bool){x=int(d);y=int(b);return true;}
int16_t radarDisplayX(int16_t x){return x;}int16_t radarDisplayY(int16_t y){return y;}
'''+s[a:b]+r'''
int main(){
 for(int width:{125,128})for(int bottom:{32,56,64})for(float radius:{1.f,1.5f,10.f,10.5f,99.5f,100.f}) {
  matrix.width=width;matrix.height=bottom;auto l=RadarRadius::label(radius,width,bottom);
  assert(l.x>49&&l.x+l.width==width-1&&l.y==bottom-6);
  assert(l.intersects(l.x,l.y)&&!l.intersects(l.x-1,l.y));
  RadarRadius::draw(matrix,l,0x7bef);
  assert(matrix.pixels[bottom-1][width-1]==0);
 }
 assert(!strcmp(RadarRadius::label(10,128,32).text,"10 km"));
 assert(!strcmp(RadarRadius::label(10.5,128,32).text,"10.5 km"));
 assert(!strcmp(RadarRadius::label(100,128,64).text,"100 km"));
 assert(!RadarRadius::label(std::numeric_limits<float>::quiet_NaN(),128,32).width);
 matrix.width=128;matrix.height=64;
#if FLIGHTWALL_HAS_MATRIX
 radarShowRadius=false;int old=matrix.writes;drawRadarRadius();assert(matrix.writes==old);
 radarShowRadius=true;drawRadarRadius();assert(matrix.writes>old);
 radarFullHeight=true;drawRadarRadius(true);drawRadarRadius(false);
 radarFullHeight=false;radarDrawOffsetY=32;drawRadarRadius();
 // A red emergency cross touching the label suppresses the entire overlay.
 auto l=RadarRadius::label(displayRadiusKm,128,64);radarPointCount=1;
 radarPoints[0]={float(l.x-1),float(l.y),RADAR_POINT_EMERGENCY|RADAR_POINT_SELECTED};
 old=matrix.writes;drawRadarRadius();assert(matrix.writes==old);
 radarPoints[0].distanceKm=l.x-3;drawRadarRadius();assert(matrix.writes>old);
#else
 int old=matrix.writes;drawRadarRadius();assert(old==matrix.writes);
#endif
}
'''
with tempfile.TemporaryDirectory(prefix='radar-radius-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 for matrix in (0,1):
  subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-fsanitize=address,undefined',f'-DFLIGHTWALL_HAS_MATRIX={matrix}','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
assert s.count('drawRadarRadius(true);')==1
assert 'preferences.getBool("radarRadius", true)' in s
assert 'putBool("radarRadius", "radar_show_radius")' in s
assert 'radarShowRadius' in (root/'src/ConfigUi.cpp').read_text()
print('Radius: 125/128 widths, 32/64 and footer layouts, decimal values, disabled/headless, emergency priority passed')
