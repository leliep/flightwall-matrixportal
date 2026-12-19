#!/usr/bin/env python3
"""Exercise the actual idle display decision and mode/geometry validation."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
a=s.index('void drawIdleDisplay() {');f=s[a:s.index('\n}\n',a)+3]
code=r'''
#include <Arduino.h>
#include "RadarIdle.hpp"
#include "AirportBoard.hpp"
#include "MatrixRain.hpp"
#include "ChristmasIdle.hpp"
#include <atomic>
#include <cassert>
#include <cmath>
using std::isfinite;
std::atomic<bool>matrixRainEnabled{false},radarIdleEnabled{true},christmasIdleEnabled{false},christmasPterosaurEnabled{false},christmasUnicornEnabled{false};
std::atomic<uint32_t> airportBoardSetting{AirportBoard::DefaultCode};
int boardDraws=0;
void drawAirportBoard(uint32_t setting){assert(setting & AirportBoard::Enabled);++boardDraws;}
MatrixRain::Animation matrixRainAnimation;
ChristmasIdle::Animation christmasIdleAnimation;
uint32_t millis(){return 100;}
uint32_t esp_random(){return 0;}
int16_t matrixLayoutWidth(){return 125;}
std::atomic<uint8_t>matrixIdleRadar{RadarIdle::Lower};
bool radarFullHeight=false,environmentIdleDisplayEnabled=true,environmentSensorAvailable=true;
float ambientTemperatureC=20,relativeHumidityPercent=50,airPressureHpa=1013;
bool pageEnabled[8]={};int climate=0,radar=0,lower=0,pixel=0,shown=0;
struct Display{int rain=0;int height(){return FLIGHTWALL_MATRIX_HEIGHT;}void drawPixel(int x,int y,uint16_t){assert(x>=0&&x<125&&y>=0&&y<height());++rain;}void fillScreen(int){climate=radar=lower=pixel=shown=0;}}matrix;
bool mqttWeatherAvailable(){return false;}
void drawCompactClimateDisplay(bool,bool){++climate;}
void drawRadarPage(){++radar;
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT==64
 assert(radarFullHeight);
#else
 assert(!radarFullHeight);
#endif
}
void drawPersistentRadar(){
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT==64
 ++lower;
#endif
}
void drawIdleIndicator(){if(!climate&&!radar&&!lower)++pixel;}
void showMatrix(){++shown;}
void drawIdleFullRadar(){radarFullHeight=true;drawRadarPage();radarFullHeight=false;showMatrix();}
void drawIdleSmallRadar(){drawRadarPage();showMatrix();}
'''+f+r'''
int main(){
#if FLIGHTWALL_HAS_MATRIX
 for(int height:{8,16})for(int y=0;y<height;++y){
  const auto hold=AirportBoard::leafPixel(y,height,-1);
  assert(hold.sourceY==y&&!hold.incoming);
  const auto first=AirportBoard::leafPixel(y,height,0);
  assert(first.sourceY==y&&!first.incoming);
  const auto hinge=AirportBoard::leafPixel(y,height,AirportBoard::HalfFlipMs);
  assert(hinge.incoming&&hinge.sourceY==(y<height/2?y:-1));
  const auto done=AirportBoard::leafPixel(y,height,2*AirportBoard::HalfFlipMs);
  assert(done.sourceY==y&&done.incoming);
  for(int phase=0;phase<=2*AirportBoard::HalfFlipMs;++phase){
   auto p=AirportBoard::leafPixel(y,height,phase);
   assert(p.sourceY>=-1&&p.sourceY<height);
   if(p.sourceY>=0)assert((p.sourceY<height/2)==(y<height/2));
  }
 }
 AirportBoard::Rows rows;
 rows.observe(AirportBoard::DefaultCode,10,"DLH123","DUS-MUC");
 rows.observe(AirportBoard::DefaultCode,20,"EW200","PMI-DUS");
 rows.observe(AirportBoard::DefaultCode,30,"EW300","BER-DUS-LHR");
 rows.observe(AirportBoard::DefaultCode,40,"WRONG","XDUS-DUSX");
 assert(rows.count==4&&rows.entries[0].arrival&&!rows.entries[1].arrival);
 assert(!std::strcmp(rows.entries[0].remote,"BER")&&!std::strcmp(rows.entries[1].remote,"LHR"));
 assert(!std::strcmp(rows.entries[2].callsign,"EW200")&&rows.entries[2].arrival);
 assert(!std::strcmp(rows.entries[3].remote,"MUC")&&!rows.entries[3].arrival);
 for(int i=50;i<80;++i)rows.observe(AirportBoard::DefaultCode,i,"EW40","CGN-DUS");
 assert(rows.count==AirportBoard::Rows::Capacity&&rows.entries[0].seen==79&&rows.entries[5].seen==74);
 airportBoardSetting=AirportBoard::Enabled|AirportBoard::DefaultCode;
 christmasIdleEnabled=true;
 matrixRainEnabled=true;
 drawIdleDisplay();assert(boardDraws==1&&shown==1&&!matrix.rain&&!climate&&!radar&&!lower&&!pixel);
 airportBoardSetting=AirportBoard::DefaultCode;
 christmasIdleEnabled=true;
 for(bool weather:{false,true})for(bool rain:{false,true})for(uint8_t m=0;m<3;++m){
  environmentIdleDisplayEnabled=weather;matrixRainEnabled=rain;matrixIdleRadar=m;matrix.rain=0;
  drawIdleDisplay();assert(shown==1&&matrix.rain>0&&!climate&&!radar&&!lower&&!pixel);
 }
 christmasIdleEnabled=false;
 matrixRainEnabled=true;
 for(bool weather:{false,true})for(uint8_t m=0;m<3;++m){
  environmentIdleDisplayEnabled=weather;matrixIdleRadar=m;matrix.rain=0;
  drawIdleDisplay();assert(shown==1&&matrix.rain>0&&!climate&&!radar&&!lower&&!pixel);
 }
 matrixRainEnabled=false;
#endif
 uint8_t mode=RadarIdle::Lower;
 assert(!RadarIdle::parse("bad",mode)&&mode==RadarIdle::Lower);
 assert(!RadarIdle::parse(nullptr,mode));
 for(uint8_t m=0;m<3;++m){assert(RadarIdle::parse(RadarIdle::name(m),mode)&&mode==m);}
 assert(RadarIdle::valid(255)==RadarIdle::Lower);
 for(bool weather:{false,true})for(uint8_t m=0;m<3;++m){
  environmentIdleDisplayEnabled=weather;matrixIdleRadar=m;
  drawIdleDisplay();assert(shown==1&&!radarFullHeight);assert(matrixIdleRadar==m);
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT==64
  const bool full=m!=RadarIdle::Off&&(m==RadarIdle::Full||!weather);
  assert(climate==(weather&&m==RadarIdle::Lower));
  assert(lower==(weather&&m==RadarIdle::Lower));
  assert(radar==full);assert(pixel==(m==RadarIdle::Off));
#elif FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT==32
  assert(climate==weather&&radar==!weather&&!lower&&!pixel);
#else
  assert(climate==weather&&!radar&&!lower&&pixel==!weather);
#endif
 }
 // The existing 32-row radar checkbox retains its previous behavior.
 environmentIdleDisplayEnabled=false;pageEnabled[7]=true;matrixIdleRadar=RadarIdle::Lower;
 drawIdleDisplay();assert(shown==1&&!radarFullHeight);
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT==64
 assert(radar==1&&!lower&&!climate);
#elif FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT==32
 assert(radar==1&&!climate&&!lower);
 // Idle choice is independent of page selection and targets outside the radius.
 for(bool page:{false,true})for(bool idle:{false,true})for(bool weather:{false,true}){
  pageEnabled[7]=page;radarIdleEnabled=idle;environmentIdleDisplayEnabled=weather;
  drawIdleDisplay();assert(radar==(!weather&&idle));assert(climate==weather);
  assert(pixel==(!weather&&!idle));assert(!lower&&shown==1&&pageEnabled[7]==page);
 }
 // An enabled weather page with unavailable values keeps the previous blank fallback.
 ambientTemperatureC=relativeHumidityPercent=airPressureHpa=NAN;
 environmentIdleDisplayEnabled=true;radarIdleEnabled=true;
 drawIdleDisplay();assert(!radar&&!climate&&pixel==1);
#else
 assert(!radar&&!climate&&!lower);
#endif
 assert(RadarIdle::project(15,15,31)==31);
 assert(RadarIdle::project(0,15,31)==16);
 assert(RadarIdle::project(30,15,31)==46);
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-large-idle-') as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 for matrix,height in ((0,32),(1,32),(1,64)):
  subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined',f'-DFLIGHTWALL_HAS_MATRIX={matrix}',f'-DFLIGHTWALL_MATRIX_HEIGHT={height}','-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
print('Matrix idle: independent 32-row page/idle toggles, weather priority and missing data; 64-row off/lower/full, weather on/off priority, explicit off/full, state reset, strict modes and unscaled translated geometry passed')
