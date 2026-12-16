#!/usr/bin/env python3
"""Exercise actual idle-label selection/rendering, PSRAM snapshots and geometry."""
from pathlib import Path
import subprocess,tempfile,sys,re
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
def function(signature):
 a=s.index(signature+' {');b=s.index('{',a);depth=1;c=b+1
 while depth:depth+=(s[c]=='{')-(s[c]=='}');c+=1
 return s[a:c]
a=s.index('struct RadarPoint {');point=s[a:s.index('\n};',a)+3]
# PlatformIO may suffix the directory with @version when a transitive GFX
# dependency was installed first. Select the pinned library by its metadata.
pinned=re.search(r'adafruit/Adafruit GFX Library\s*@\s*([^\s]+)',(root/'platformio.ini').read_text()).group(1)
fonts=[]
for properties in (root/'.pio/libdeps/adafruit_matrixportal_esp32s3').glob('*/library.properties'):
 metadata=dict(line.split('=',1) for line in properties.read_text().splitlines() if '=' in line)
 font_file=properties.parent/'glcdfont.c'
 if metadata.get('name')=='Adafruit GFX Library' and metadata.get('version')==pinned and font_file.is_file():
  fonts.append(font_file)
if len(fonts)!=1:
 raise SystemExit(f'Expected one installed Adafruit GFX {pinned} font; run pio run -e adafruit_matrixportal_esp32s3 first (found {len(fonts)})')
font=fonts[0]
code=r'''
#include "RadarIdle.hpp"
#include "IdleRadarLabels.hpp"
#include "RadarTrailStorage.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <algorithm>
#include <vector>
#include <string>
#include <fstream>
using std::isfinite;
constexpr float PI=3.14159265358979323846F;
constexpr int MATRIX_WIDTH=128,RADAR_CENTER_Y=15,RADAR_RADIUS_PIXELS=15;
constexpr uint8_t RADAR_POINT_SELECTED=1,RADAR_POINT_SPECIAL=2,RADAR_POINT_EMERGENCY=4,RADAR_POINT_GROUND=8,RADAR_POINT_OUTSIDE_RADIUS=16;
constexpr size_t RADAR_POINT_LIMIT=64;
uint16_t red=0xf800,yellow=0xffe0,cyan=0x07ff,green=0x07e0,blue=0x001f;
uint32_t clockMs=1000;uint32_t millis(){return clockMs;}
int width=128;int16_t matrixLayoutWidth(){return width;}
float displayRadiusKm=10,viewHeading=0;std::atomic<bool>radarHideGround{true};
int16_t radarDrawOffsetY=0;bool radarFullHeight=false,radarSideLabels=false;
int16_t radarCenterX(){return width/2;}
IdleRadarLabels::Rotation idleRadarRotation;
std::atomic<uint8_t> matrixRadarLabels{IdleRadarLabels::Footer};
constexpr int16_t IDLE_RADAR_LABEL_Y=56;
'''+point+r'''
static_assert(sizeof(RadarPoint)==24,"Live points must not gain internal text buffers");
RadarPoint radarPoints[64];size_t radarPointCount=0;
RadarTrailStorage storage,*radarTrailStorage=&storage;
struct Label{std::string text;int x,y;uint16_t color;};
'''+ '#include "'+str(font)+'"\n'+r'''
struct Display{
 uint16_t pixels[64][128]={};int px=0,py=0;uint16_t color=0;std::vector<Label>labels;
 int height(){return FLIGHTWALL_MATRIX_HEIGHT;}
 void clear(){std::memset(pixels,0,sizeof(pixels));labels.clear();}
 void drawPixel(int x,int y,uint16_t c){assert(x>=0&&x<width&&y>=0&&y<height());pixels[y][x]=c;}
 void fillRect(int x,int y,int w,int h,uint16_t c){for(int dy=0;dy<h;++dy)for(int dx=0;dx<w;++dx)drawPixel(x+dx,y+dy,c);}
 void setFont(void*){}void setTextSize(int n){assert(n==1);}void setTextWrap(bool v){assert(!v);}
 void setTextColor(uint16_t c){color=c;}void setCursor(int x,int y){px=x;py=y;}
 void print(const char*text){labels.push_back({text,px,py,color});
  for(const char*c=text;*c;++c,px+=6)for(int col=0;col<5;++col)for(int row=0;row<7;++row)
   if(font[uint8_t(*c)*5+col]&(1<<row))drawPixel(px+col,py+row,color);
 }
}matrix;
void drawRadarRadius(bool = false){}
int shows=0;void showMatrix(){++shows;}
'''+''.join(function(f) for f in ['bool radarGroundVisible(bool onGround)', 'int16_t radarDisplayX(int16_t x)','int16_t radarDisplayY(int16_t y)','void drawRadarPixel(int16_t x, int16_t y, uint16_t color)', 'bool radarPointCoordinates(float distanceKm, float bearing,\n                           int16_t &x, int16_t &y, int16_t width = MATRIX_WIDTH, bool fullViewport = false)'])+r'''
void drawRadarPage(){
 for(int i=0;i<32;++i){const float a=2*PI*i/32;drawRadarPixel(width/2+int16_t(roundf(cosf(a)*15)),15+int16_t(roundf(sinf(a)*15)),blue);}
 for(size_t i=0;i<radarPointCount&&i<64;++i){
  auto&p=radarPoints[i];if(!radarGroundVisible(p.flags&RADAR_POINT_GROUND))continue;
  if((p.flags&RADAR_POINT_EMERGENCY)&&(millis()/500)%2)continue;
  int16_t x,y;if(radarPointCoordinates(p.distanceKm,p.bearing,x,y,width,radarFullHeight))drawRadarPixel(x,y,p.flags&RADAR_POINT_EMERGENCY?red:cyan);
 }
 drawRadarPixel(width/2,15,green);
}
'''+''.join(function(f) for f in ['bool idleRadarLabelVisible(size_t index)','void drawIdleRadarFocus(uint8_t index)'])+r'''
'''+function('void drawIdleSidebarRadar()')+r'''
#if FLIGHTWALL_MATRIX_HEIGHT == 64
'''+function('void drawIdleFullRadar()')+r'''
#else
'''+function('void drawIdleSmallRadar()')+r'''
#endif

void render(){matrix.clear();
#if FLIGHTWALL_MATRIX_HEIGHT == 64
 drawIdleFullRadar();
#else
 drawIdleSmallRadar();assert(!radarSideLabels);
#endif
 assert(!radarFullHeight);
}
void target(size_t i,uint64_t id,const char*name,float d,float bearing,uint8_t flags=16){
 radarPoints[i].identity=id;radarPoints[i].distanceKm=d;radarPoints[i].bearing=bearing;radarPoints[i].flags=flags;
 IdleRadarLabels::copyName(storage.network[i].callsign,name);
 storage.network[i].trailCount=0;
}
int main(int argc,char**argv){
 static_assert(sizeof(IdleRadarLabels::Rotation)<=24,"Tiny internal rotation state");
 uint8_t layout=99;assert(IdleRadarLabels::parseLayout("footer",layout)&&layout==0);assert(IdleRadarLabels::parseLayout("sidebar",layout)&&layout==1);assert(!IdleRadarLabels::parseLayout("bad",layout));assert(!IdleRadarLabels::parseLayout(nullptr,layout));
 char name[11];IdleRadarLabels::copyName(name," dlh 0123! ");assert(std::strcmp(name,"DLH0123")==0);
 IdleRadarLabels::copyName(name,"0123456789ABC");assert(std::strcmp(name,"0123456789")==0);
 IdleRadarLabels::copyName(name,nullptr);assert(!name[0]);
 #if FLIGHTWALL_MATRIX_HEIGHT == 64
 for(int w:{125,128}){
  width=w;radarPointCount=9;clockMs=1000;idleRadarRotation.reset();
  target(0,10,"DLH123",15,90);target(1,20,"RYR3FP",20,270);target(2,30,"KLM877",15,0);
  target(3,40,"BOTTOM",20,180);target(4,50,"INSIDE",5,90);
  target(5,60,"GROUND",18,45,24);target(6,70,"INVALID",NAN,0);
  target(7,80,"OFFSCREEN",100,90);target(8,90,"",15,45);
  storage.publish(9);storage.publishWeb(9);
  assert(std::strcmp(storage.webConsumer[0].callsign,"DLH123")==0);
  IdleRadarLabels::copyName(storage.network[0].callsign,"CHANGED");
  assert(std::strcmp(storage.consumer[0].callsign,"DLH123")==0); // independent snapshots, even with trails off
  RadarPoint original[64];std::memcpy(original,radarPoints,sizeof(original));
  render();assert(matrix.labels.size()==3&&matrix.labels[0].color==yellow);
  int16_t x,y;assert(radarPointCoordinates(15,90,x,y,width,true));assert(matrix.pixels[y+16][x]==yellow);
  for(int n=0;n<6;++n){clockMs+=500;render();}
  assert(matrix.labels[1].color==yellow);assert(std::memcmp(original,radarPoints,sizeof(original))==0);
  for(auto&label:matrix.labels)assert(label.y==56&&label.x>=0&&label.x+IdleRadarLabels::textWidth(label.text.c_str())<width);
  for(int col=0;col<width;++col)assert(matrix.pixels[63][col]==0); // glyphs use rows 56..62
  // Target disappearance and reordered snapshots retain/advance by identity, not slot.
  radarPoints[1].distanceKm=200;clockMs+=500;render();assert(matrix.labels.size()==2&&matrix.labels[1].text=="KLM877"&&matrix.labels[1].color==yellow);
  // Emergency colors/blink win even when another focus marker is adjacent.
  radarPointCount=2;target(0,10,"NORMAL",15,90);target(1,20,"EMERG",15,90,20);storage.publish(2);idleRadarRotation.reset();clockMs=1000;render();
  assert(matrix.pixels[31][x]==red&&matrix.labels[1].color==red);
  clockMs=1500;render();assert(matrix.pixels[31][x]==cyan); // underlying coincident target, never yellow
  // No PSRAM is a safe ordinary-radar fallback.
  radarTrailStorage=nullptr;render();assert(matrix.labels.empty());radarTrailStorage=&storage;
  // Long lists paginate to the active target; no truncation and no out-of-bounds text.
  radarPointCount=64;idleRadarRotation.reset();clockMs=2000;
  for(size_t i=0;i<64;++i)target(i,i+1,"ABCDEFGHIJ",15,float(i*5));
  storage.publish(64);
  for(int n=0;n<390;++n){clockMs+=500;render();assert(!matrix.labels.empty());bool highlight=false;for(auto&l:matrix.labels){highlight|=l.color==yellow;assert(l.x+59<width);}assert(highlight);}
  if(argc>1&&width==128){
   radarPointCount=3;target(0,10,"DLH123",15,90);target(1,20,"RYR3FP",20,270);target(2,30,"KLM877",15,0);storage.publish(3);idleRadarRotation.reset();render();
   std::ofstream out(std::string(argv[1])+"/idle-radar.ppm",std::ios::binary);out<<"P6\n768 384\n255\n";
   for(int y=0;y<64;++y)for(int dy=0;dy<6;++dy)for(int x=0;x<128;++x){uint16_t c=matrix.pixels[y][x];const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};for(int dx=0;dx<6;++dx)out.write(rgb,3);}
  }
 }
 // Switch to seven-row sidebar and back: full-height geometry, paging and clipping.
 for(int w:{125,128}){
  width=w;matrixRadarLabels=IdleRadarLabels::Sidebar;idleRadarRotation.reset();clockMs=2000;
  radarPointCount=11;
  for(size_t i=0;i<9;++i)target(i,i+1,"ABCDEFGHIJ",15,90);
  target(9,10,"ABOVE",20,0);target(10,11,"BELOW",20,180);
  storage.publish(11);RadarPoint original[64];std::memcpy(original,radarPoints,sizeof(original));
  render();const int cx=(w+49)/2;
  assert(matrix.labels.size()==7&&matrix.pixels[31][cx]==green&&matrix.pixels[31][cx+15]==blue);
  assert(matrix.pixels[1][cx]==cyan&&matrix.pixels[61][cx]==cyan);
  assert(matrix.labels[0].text=="ABCDEFG."&&matrix.labels[0].color==yellow);
  for(auto&label:matrix.labels)assert(label.x==1&&label.y%9==0&&label.y<=54&&label.x+IdleRadarLabels::textWidth(label.text.c_str())<=48);
  // Every pair of seven-pixel glyphs has exactly two fully blank rows.
  for(int row=0;row<6;++row)for(int y=row*9+7;y<row*9+9;++y)
   for(int x=0;x<48;++x)assert(matrix.pixels[y][x]==0);
  for(int n=0;n<42;++n){clockMs+=500;render();}
  assert(matrix.labels.size()==4&&matrix.labels[2].text=="ABOVE"&&matrix.labels[3].text=="BELOW");
  assert(std::memcmp(original,radarPoints,sizeof(original))==0);
  if(argc>1&&width==128){
   std::ofstream out(std::string(argv[1])+"/idle-radar-large-sidebar.ppm",std::ios::binary);out<<"P6\n768 384\n255\n";
   for(int y=0;y<64;++y)for(int dy=0;dy<6;++dy)for(int x=0;x<128;++x){uint16_t c=matrix.pixels[y][x];const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};for(int dx=0;dx<6;++dx)out.write(rgb,3);}
  }
  radarTrailStorage=nullptr;render();assert(matrix.labels.empty()&&!radarFullHeight&&!radarSideLabels);radarTrailStorage=&storage;
  matrixRadarLabels=IdleRadarLabels::Footer;render();assert(matrix.pixels[31][w/2]==green);
  for(auto&label:matrix.labels)assert(label.y==56);
 }
#else
 for(int w:{125,128}){
  width=w;clockMs=1000;radarPointCount=8;idleRadarRotation.reset();
  target(0,10,"DLH01234",15,90);target(1,20,"RYR3FP",20,270);
  target(2,30,"GROUND",15,90,24);target(3,40,"INSIDE",5,90);
  target(4,50,"TOP",20,0);target(5,60,"OFFLEFT",40,270);
  target(6,70,"ABCDEFGHIJ",16,90);target(7,80,"",16,90);
  storage.publish(8);storage.publishWeb(8);
  IdleRadarLabels::copyName(storage.network[0].callsign,"CHANGED");
  assert(std::strcmp(storage.consumer[0].callsign,"DLH01234")==0);
  RadarPoint original[64];std::memcpy(original,radarPoints,sizeof(original));
  render();assert(matrix.labels.size()==3&&matrix.labels[0].text=="DLH01234"&&matrix.labels[0].color==yellow);
  assert(matrix.labels[2].text=="ABCDEFG.");
  const int cx=(width+49)/2;assert(matrix.pixels[15][cx]==green&&matrix.pixels[15][cx+15]==blue);
  for(auto&label:matrix.labels)assert(label.x==1&&label.y%8==0&&label.x+IdleRadarLabels::textWidth(label.text.c_str())<=48);
  for(int n=0;n<6;++n){clockMs+=500;render();}
  assert(matrix.labels[1].color==yellow&&std::memcmp(original,radarPoints,sizeof(original))==0);
  radarPoints[1].distanceKm=200;clockMs+=500;render();assert(matrix.labels.size()==2&&matrix.labels[1].text=="ABCDEFG."&&matrix.labels[1].color==yellow);
  radarPointCount=2;target(0,10,"NORMAL",15,90);target(1,20,"EMERG",15,90,20);storage.publish(2);idleRadarRotation.reset();clockMs=1000;render();
  assert(matrix.pixels[15][cx+23]==red&&matrix.labels[1].color==red);
  clockMs=1500;render();assert(matrix.pixels[15][cx+23]==cyan);
  radarPointCount=64;idleRadarRotation.reset();clockMs=2000;
  for(size_t i=0;i<64;++i)target(i,i+1,"ABCDEFGHIJ",15,90);
  storage.publish(64);
  for(int n=0;n<390;++n){clockMs+=500;render();assert(matrix.labels.size()==4);bool focus=false;for(auto&label:matrix.labels){focus|=label.color==yellow;assert(label.text=="ABCDEFG."&&label.y>=0&&label.y<=24);}assert(focus);}
  radarTrailStorage=nullptr;render();assert(matrix.labels.empty()&&!radarSideLabels);radarTrailStorage=&storage;
  if(argc>1&&width==128){
   radarPointCount=4;target(0,10,"DLH01234",15,90);target(1,20,"RYR3FP",20,270);target(2,30,"KLM877",11,45);target(3,40,"PACK11",15,120);storage.publish(4);idleRadarRotation.reset();render();
   std::ofstream out(std::string(argv[1])+"/idle-radar-small.ppm",std::ios::binary);out<<"P6\n768 192\n255\n";
   for(int y=0;y<32;++y)for(int dy=0;dy<6;++dy)for(int x=0;x<128;++x){uint16_t c=matrix.pixels[y][x];const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};for(int dx=0;dx<6;++dx)out.write(rgb,3);}
  }
 }
#endif
 // Timing across millis rollover and cold re-entry.
 IdleRadarLabels::Rotation rotation;uint32_t now=0xffffff00U;auto id=[](uint8_t i){return uint64_t(i+1);};
 assert(rotation.select(now,3,id)==0);for(int i=0;i<6;++i){now+=500;rotation.select(now,3,id);}assert(rotation.select(now,3,id)==1);
 now+=1000;assert(rotation.select(now,3,id)==0);
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-idle-labels-') as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 for height in (32,64):
  subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined','-DFLIGHTWALL_HAS_MATRIX=1','-DFLIGHTWALL_MATRIX_HEIGHT='+str(height),'-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  args=[str(p/'test')]
  if len(sys.argv)>1:Path(sys.argv[1]).mkdir(parents=True,exist_ok=True);args.append(sys.argv[1])
  subprocess.run(args,check=True)
print('Idle radar labels: PSRAM snapshots, ground/inside/offscreen filters, 3s rotation, stable IDs, paging/full capacity, emergency blink, no-PSRAM, 125/128 bounds and rollover passed')
